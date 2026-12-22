"""jotdispatch - start an agent when the user replies to a jot from the phone.

jotnotify applies a phone reply (appends "you: ...", tags the jot replied) and records it in its
state.json under "replies". This daemon takes each new one, claims the jot (replied ->
agent:working) and runs Claude Code on it: on this machine, or through an agentrunner on another
one when the reply names that machine (or a run:<name> tag does), or asks for GPU work and
--gpu-runner is set. The agent writes its result into the jot and tags it notify, which sends it
to the phone, where the user can reply again. If the agent ends without doing that, this does it,
so a reply is never left hanging. An agent that needs another machine tags the jot
handoff:<machine> and keeps it claimed; this then runs an agent there (up to MAX_HANDOFFS times).

Only replies made on the phone page start agents; a replied tag added by hand does not (use
--dispatch for that). One agent at a time, at most --max-hourly per hour, each killed after
--timeout seconds. agentrun.py has the tool limits.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import agentrun  # noqa: E402
import jotnotify as jn  # noqa: E402

WORKING = jn.WORKING_TAG
HANDOFF = "handoff:"
MAX_HANDOFFS = 3        # per reply, so two machines can't pass a jot back and forth for ever
MAX_AGE = 6 * 3600      # a reply older than this is history, not a request (outlasts the hourly cap)
MAX_HANDLED = 200
GPU_RE = re.compile(r"\b(comfy\w*|gpu|cuda|sdxl|stable diffusion|render\w*|upscal\w*|"
                    r"(generate|make|create|draw) (an? |some )?(image|picture|photo)s?)\b", re.I)

PROMPT = """You were started by Loom's reply dispatcher: the user replied from their phone to Loom jot {id}.
loom_get it. What the user wrote ("you:") since the last agent message is the instruction, all of it
if there is more than one; the text above that is the context (often a question an agent asked). This machine is {host}.{extra}

- Do what the reply asks and nothing beyond it. If it is unclear or needs a decision, don't guess: ask.
- Never deploy, delete, or send email or messages unless the reply explicitly asks for it.
- {push}
- Follow the user's Loom rules (loom_search tags=["preferences"] if they are not in your context).
- To finish, loom_get jot {id} again and loom_update it (expect_updated from that read): add a
  blank line and then "agent ({host}): <message>" to the end of its text, and in its tags replace
  {working} (and notify:seen) with notify. That puts the message on the phone; the user can reply.
- The message is under 200 characters: the outcome, any URL, and what the user must do next, or
  "Nothing needed." No steps, logs, ids or hashes; put detail you want kept in a separate jot.
- If you are blocked, finish the same way with your question instead of a result.
- If the work has to happen on another of these machines: {machines}, hand it on rather than
  filing a todo or asking the user to relay it. Finish the same way, but keep {working}, don't add
  notify, and add the tag {handoff}<machine>; end the text with "agent ({host}): passing to
  <machine>: <what it should do there>". The dispatcher then starts an agent there on this jot.
"""


PUSH_RULES = {
    None: "git push is blocked for this run. If the work needs a push, commit it and finish by asking, "
          "naming the repo and branch (\"Push Loom master?\"); a yes starts an agent that may.",
    "yes": "The user agreed to the push the last agent message asked about: push that and nothing else.",
    "cpr": "The user said cpr: commit, push and release (not a pull request) the work this jot is about, "
           "and nothing else.",
}
AGENT_LINE = re.compile(r"^agent \([^)\n]*\):", re.M)
PUSH_QUESTION = re.compile(r"\bpush\b[^.!?\n]*\?", re.I)
YES_RE = re.compile(r"\s*(yes|y|yep|yeah|yup|ok|okay|sure|go|do it|approved?|please do|push)\b", re.I)
NO_RE = re.compile(r"\b(no|not|don['\u2019]?t|never|wait|hold|without|nope)\b", re.I)


def log(msg):
    print(msg, flush=True)


def get_jot(loom, jid):
    with urllib.request.urlopen(f"{loom.rstrip('/')}/jots/{jid}", timeout=10) as r:
        return json.load(r)


def last_reply(text):
    i = (text or "").rfind("you:")
    return text[i + 4:].strip() if i >= 0 else ""


def push_approval(text):
    """Whether this run may git push: "cpr" when the reply says so, "yes" when it agrees to an agent's
    question about pushing, else None. Decided here, from the user's words, not by the agent. A reply
    with a "no" or "don't" in it approves nothing: the agent then asks again."""
    since = AGENT_LINE.split(text or "")[-1]
    asked, *replies = re.split(r"^you:", since, flags=re.M)
    if not replies or any(NO_RE.search(r) for r in replies):
        return None
    if any(re.search(r"\bcpr\b", r, re.I) for r in replies):
        return "cpr"
    return "yes" if PUSH_QUESTION.search(asked) and YES_RE.match(replies[-1]) else None


def choose_host(jot, local, runners, gpu_runner=None):
    """run:<name> tag, else a machine named in the reply, else the GPU machine for GPU work."""
    names = [local] + list(runners)
    for t in jot.get("tags", []):
        if t.startswith("run:") and t[4:] in names:
            return t[4:]
    reply = last_reply(jot.get("text", ""))
    for name in names:
        if re.search(rf"\b{re.escape(name)}\b", reply, re.I):
            return name
    if gpu_runner in runners and GPU_RE.search(reply):
        return gpu_runner
    return local


def claim(loom, jid, allow_loom_reply=False):
    """replied -> agent:working; False if somebody already took it (no replied tag)."""
    took = []

    def change(j):
        tags = j.get("tags", [])
        if jn.REPLY_TAG not in tags or ("reply:loom" in tags and not allow_loom_reply):
            return None
        took.append(True)
        return {"tags": [t for t in tags if t not in (jn.REPLY_TAG, "reply:loom")] + [WORKING], "editor": "claude"}
    jn.edit(loom, jid, change)
    return bool(took)


def take_handoff(loom, jid, host, names):
    """The agent on host passed the jot on: still claimed, tagged handoff:<machine>. Returns that
    machine and clears the tag, or None. A handoff tag on an unclaimed jot, to an unknown machine
    or back to host is dropped: only the run that holds the jot can pass it on."""
    to = []

    def change(j):
        tags = j.get("tags", [])
        asked = [t[len(HANDOFF):] for t in tags if t.startswith(HANDOFF)]
        if not asked:
            return None
        if WORKING in tags and asked[0] in names and asked[0] != host:
            to.append(asked[0])
        return {"tags": [t for t in tags if not t.startswith(HANDOFF)], "editor": "claude"}
    jn.edit(loom, jid, change)
    return to[0] if to else None


def finalize(loom, jid, host, why):
    """If the agent left the jot claimed, report the failure on the phone."""
    def change(j):
        tags = j.get("tags", [])
        if WORKING not in tags:
            return None
        text = (j.get("text") or "").rstrip() + f"\n\nagent ({host}): stopped without reporting back ({why})."
        return {"text": text, "editor": "claude",
                "tags": [t for t in tags if t not in (WORKING, jn.NOTE_SEEN, jn.NOTE_TAG)
                         and not t.startswith(HANDOFF)] + [jn.NOTE_TAG]}
    jn.edit(loom, jid, change)


def http_json(method, url, token, body=None, timeout=15):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(url, data=data, method=method,
                                 headers={"Authorization": "Bearer " + token, "Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.load(r)


def report(loom, jid, host, name, kind):
    """Best effort only. A telemetry outage must never trigger a retry on a second machine."""
    body = {"id": jid, "agent": "claude", "device": host, "task": name, "kind": kind}
    try:
        req = urllib.request.Request(loom.rstrip("/") + "/agents", data=json.dumps(body).encode(),
                                     headers={"Content-Type": "application/json"})
        with urllib.request.urlopen(req, timeout=2):
            pass
    except (OSError, ValueError):
        pass


def run_local(args, jid, prompt, push=False):
    if args.notes_file and os.path.exists(args.notes_file):
        with open(args.notes_file, encoding="utf-8") as f:
            prompt += "\n\nNotes for this machine:\n" + f.read().strip()
    name = agentrun.run_name(jid)
    run_dir = os.path.join(args.runs_dir, name)
    proc = agentrun.start(agentrun.command(args.claude, args.loom_mcp, args.model, push), prompt, run_dir)
    deadline = time.monotonic() + args.timeout
    report(args.loom, jid, args.local_name, name, "start")
    while (left := deadline - time.monotonic()) > 20:
        try:
            code = proc.wait(timeout=20)
            break
        except subprocess.TimeoutExpired:
            report(args.loom, jid, args.local_name, name, "pulse")
    else:
        code = agentrun.wait(proc, max(0, left))
    report(args.loom, jid, args.local_name, name, "finish" if code == 0 else "fail")
    return code, run_dir


def run_remote(args, host, jid, prompt, push=False):
    """Start on the runner and wait for it. Raises OSError if the runner can't be reached."""
    url = args.runners[host]
    deadline = time.time() + args.timeout + 120
    while True:
        try:
            name = http_json("POST", f"{url}/run", args.runner_token,
                             {"id": jid, "prompt": prompt, "push": push})["run"]
            break
        except urllib.error.HTTPError as e:
            if e.code != 409 or time.time() > deadline:
                raise
            time.sleep(30)    # busy with another run
    report(args.loom, jid, host, name, "start")
    while time.time() < deadline:
        time.sleep(20)
        try:
            st = http_json("GET", f"{url}/run/{name}", args.runner_token)
        except OSError as e:
            log(f"jotdispatch: polling {name}: {e}")
            continue
        if st.get("state") == "done":
            report(args.loom, jid, host, name, "finish" if st.get("exit") == 0 else "fail")
            return st.get("exit"), name
        report(args.loom, jid, host, name, "pulse")
    report(args.loom, jid, host, name, "fail")
    return None, name


def dispatch(args, jid, allow_loom_reply=False):
    jot = get_jot(args.loom, jid)
    if jn.REPLY_TAG not in jot.get("tags", []):
        log(f"jotdispatch: {jid} is no longer tagged {jn.REPLY_TAG}; someone has it")
        return
    host = choose_host(jot, args.local_name, args.runners, args.gpu_runner)
    try:
        took = claim(args.loom, jid, allow_loom_reply)
    except urllib.error.HTTPError:    # edited meanwhile: once more, on a fresh read
        took = claim(args.loom, jid, allow_loom_reply)
    if not took:
        return
    names = [args.local_name] + list(args.runners)
    push = push_approval(jot.get("text", ""))
    extra, hops = "", 0
    while True:
        log(f"jotdispatch: {jid} -> {host}" + (f" (may push: {push})" if push else ""))
        code, where, host = run_on(args, host, jid, extra, names, push)
        log(f"jotdispatch: {jid} finished on {host}, exit {code}, {where}")
        to = None
        if code == 0:
            try:
                to = take_handoff(args.loom, jid, host, names)
            except urllib.error.HTTPError:    # edited meanwhile: once more, on a fresh read
                to = take_handoff(args.loom, jid, host, names)
        if not to or hops >= MAX_HANDOFFS:
            break
        hops += 1
        extra = (f"\nThe agent on {host} handed this jot to {to}: its last \"agent ({host}):\" line says "
                 f"what to do here.")
        host = to
    why = "timed out" if code is None else f"exit {code}, log {where}"
    if to:
        why = f"handed on {hops} times; not passing it to {to}"
    finalize(args.loom, jid, host, why)


def run_on(args, host, jid, extra, names, push=None):
    """One agent run on host, or here if its runner can't be reached: (exit, run, where it ran)."""
    machines = ", ".join(names)
    if host != args.local_name:
        try:
            code, where = run_remote(args, host, jid, PROMPT.format(
                id=jid, host=host, extra=extra, working=WORKING, machines=machines, handoff=HANDOFF,
                push=PUSH_RULES[push]), bool(push))
            return code, where, host
        except (OSError, ValueError, KeyError) as e:
            log(f"jotdispatch: runner {host} failed ({e}); running here")
            extra += (f"\nIt was meant for {host}, but that machine's runner could not be reached ({e}). "
                      f"Do what can be done from here; if nothing can, say so.")
            host = args.local_name
    code, where = run_local(args, jid, PROMPT.format(
        id=jid, host=host, extra=extra, working=WORKING, machines=machines, handoff=HANDOFF,
        push=PUSH_RULES[push]), bool(push))
    return code, where, host


def tick(args, state, now):
    """Start the oldest new reply, if any and the hourly cap allows; one per tick."""
    replies = jn.read_json(args.replies_from, {}).get("replies", [])
    handled = {tuple(h) for h in state.setdefault("handled", [])}
    state["runs"] = [t for t in state.get("runs", []) if now - t < 3600]
    for r in replies:
        key = (r.get("id"), r.get("at"))
        if key in handled or not all(isinstance(k, int) and not isinstance(k, bool) for k in key):
            continue
        if now - key[1] > MAX_AGE:
            state["handled"] = (state["handled"] + [list(key)])[-MAX_HANDLED:]
            continue
        if len(state["runs"]) >= args.max_hourly:
            return None
        state["handled"] = (state["handled"] + [list(key)])[-MAX_HANDLED:]
        state["runs"].append(now)
        return key[0]
    return None


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--loom", default="http://127.0.0.1:7700")
    p.add_argument("--loom-mcp", help="Loom's MCP URL for the agents (default: --loom + /mcp)")
    p.add_argument("--replies-from", default=os.path.expanduser("~/.local/state/jotnotify/state.json"),
                   help="jotnotify's state.json")
    p.add_argument("--state-dir", default=os.path.expanduser("~/.local/state/jotdispatch"))
    p.add_argument("--runs-dir", default=os.path.expanduser("~/agent-runs"))
    p.add_argument("--claude", default="claude")
    p.add_argument("--model")
    p.add_argument("--local-name", default=os.uname().nodename if hasattr(os, "uname") else "local")
    p.add_argument("--notes-file", help="this machine's notes, added to its agents' prompts")
    p.add_argument("--runner", action="append", default=[], metavar="NAME=URL", help="an agentrunner")
    p.add_argument("--runner-token-file", help="the runners' token")
    p.add_argument("--gpu-runner", metavar="NAME", help="the runner that gets GPU work")
    p.add_argument("--timeout", type=int, default=45 * 60)
    p.add_argument("--max-hourly", type=int, default=6)
    p.add_argument("--interval", type=int, default=15)
    p.add_argument("--dispatch", type=int, metavar="JOT_ID", help="run an agent on this replied jot now, then exit")
    args = p.parse_args()
    args.loom_mcp = args.loom_mcp or args.loom.rstrip("/") + "/mcp"
    args.runners = dict(r.split("=", 1) for r in args.runner)
    args.runner_token = ""
    if args.runners:
        with open(args.runner_token_file, encoding="utf-8") as f:
            args.runner_token = f.read().strip()
    os.makedirs(args.state_dir, exist_ok=True)
    os.makedirs(args.runs_dir, exist_ok=True)

    if args.dispatch:
        dispatch(args, args.dispatch, allow_loom_reply=True)
        return
    state_path = os.path.join(args.state_dir, "state.json")
    log(f"jotdispatch: watching {args.replies_from}; runners: {', '.join(args.runners) or 'none'}")
    while True:
        try:
            state = jn.read_json(state_path, {})
            jid = tick(args, state, int(time.time()))
            jn.write_json_atomic(state_path, state)   # before the run, so a crash never repeats it
            if jid:
                dispatch(args, jid)
        except Exception as e:    # the daemon outlives any one bad reply
            log(f"jotdispatch: {type(e).__name__}: {e}")
        time.sleep(args.interval)


if __name__ == "__main__":
    main()
