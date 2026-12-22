"""agentrunner - run jotdispatch's agents on another machine (e.g. the one with the GPU).

A small HTTP service, one agent at a time, bearer token on every call but /health:
  POST /run        {"id": <jot id>, "prompt": "..."}  -> 202 {"run": name} | 409 when busy
                   "push": true lets this one run git push
  GET  /run/<name> -> {"state": "running"|"done", "exit": code or null (timed out), "tail": "..."}
  GET  /health     -> {"ok": true, "busy": bool}

The machine's own notes (--notes-file: where to publish files, how to start local services) are
added to every prompt here, so jotdispatch needs to know nothing about this machine.
Standard library only. Run it as the user whose Claude Code login the agents should use.
"""

import argparse
import hmac
import json
import os
import re
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import agentrun

MAX_BODY = 64 * 1024
NAME_RE = re.compile(r"^\d{1,20}-\d{8}-\d{6}$")
OAUTH_FILE = "claude-oauth.token"


class Runner:
    def __init__(self, args):
        self.args = args
        self.lock = threading.Lock()
        self.runs = {}        # name -> {"state", "exit"}
        self.busy = False

    def notes(self):
        try:
            with open(self.args.notes_file, encoding="utf-8") as f:
                return f.read().strip()
        except (OSError, TypeError):
            return ""

    def env(self):
        """An interactive Claude login expires; `claude setup-token` makes one for unattended runs.
        Kept in claude-oauth.token beside the runner's token, read per run, so no restart needed."""
        path = os.path.join(os.path.dirname(os.path.abspath(self.args.token_file)), OAUTH_FILE)
        try:
            with open(path, encoding="utf-8") as f:
                oauth = f.read().strip()
        except OSError:
            return None
        return dict(os.environ, CLAUDE_CODE_OAUTH_TOKEN=oauth) if oauth else None

    def start(self, jot_id, prompt, push=False):
        with self.lock:
            if self.busy:
                return None
            self.busy = True
            name = agentrun.run_name(jot_id)
            self.runs[name] = {"state": "running", "exit": None}
        notes = self.notes()
        if notes:
            prompt += "\n\nNotes for this machine:\n" + notes
        try:
            cmd = agentrun.command(self.args.claude, self.args.loom_mcp, self.args.model, push)
            proc = agentrun.start(cmd, prompt, os.path.join(self.args.runs_dir, name), self.env())
        except OSError:
            with self.lock:
                self.runs[name] = {"state": "done", "exit": -1}
                self.busy = False
            raise
        threading.Thread(target=self.finish, args=(name, proc), daemon=True).start()
        return name

    def finish(self, name, proc):
        code = agentrun.wait(proc, self.args.timeout)
        with self.lock:
            self.runs[name] = {"state": "done", "exit": code}
            self.busy = False

    def status(self, name):
        with self.lock:
            r = self.runs.get(name)
        if r is None:
            return None
        return dict(r, tail=agentrun.tail(os.path.join(self.args.runs_dir, name)))


def make_handler(runner, token):
    class Handler(BaseHTTPRequestHandler):
        def reply(self, code, obj):
            body = json.dumps(obj).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def authorized(self):
            supplied = self.headers.get("Authorization", "")
            return supplied.startswith("Bearer ") and hmac.compare_digest(supplied[7:], token)

        def do_GET(self):
            if self.path == "/health":
                return self.reply(200, {"ok": True, "busy": runner.busy})
            if not self.authorized():
                return self.reply(401, {"error": "unauthorized"})
            name = self.path[len("/run/"):] if self.path.startswith("/run/") else ""
            r = runner.status(name) if NAME_RE.match(name) else None
            return self.reply(200, r) if r else self.reply(404, {"error": "no such run"})

        def do_POST(self):
            if self.path != "/run":
                return self.reply(404, {"error": "not found"})
            if not self.authorized():
                return self.reply(401, {"error": "unauthorized"})
            n = int(self.headers.get("Content-Length") or 0)
            if n <= 0 or n > MAX_BODY:
                return self.reply(400, {"error": "bad body"})
            try:
                req = json.loads(self.rfile.read(n))
                jot_id, prompt = req["id"], req["prompt"]
            except (ValueError, KeyError, TypeError):
                return self.reply(400, {"error": "bad body"})
            if not (isinstance(jot_id, int) and not isinstance(jot_id, bool) and jot_id > 0
                    and isinstance(prompt, str) and prompt.strip()):
                return self.reply(400, {"error": "bad body"})
            try:
                name = runner.start(jot_id, prompt, req.get("push") is True)
            except OSError as e:
                return self.reply(500, {"error": f"could not start the agent: {e}"})
            return self.reply(202, {"run": name}) if name else self.reply(409, {"error": "busy"})

        def log_message(self, fmt, *a):
            self.server_log(fmt % a)

        def server_log(self, msg):
            if runner.args.log_file:
                with open(runner.args.log_file, "a", encoding="utf-8") as f:
                    f.write(f"{self.log_date_time_string()} {self.client_address[0]} {msg}\n")

    return Handler


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=7712)
    p.add_argument("--token-file", required=True, help="shared with jotdispatch --runner-token-file")
    p.add_argument("--claude", default="claude", help="the Claude Code executable")
    p.add_argument("--model", help="model for the agents (default: Claude Code's)")
    p.add_argument("--loom-mcp", required=True, help="Loom's MCP URL, e.g. http://loom-host:7700/mcp")
    p.add_argument("--runs-dir", required=True, help="one folder per run: prompt.txt, agent.log, its work")
    p.add_argument("--notes-file", help="this machine's notes, added to every prompt")
    p.add_argument("--timeout", type=int, default=45 * 60, help="seconds before an agent is killed")
    p.add_argument("--log-file")
    args = p.parse_args()
    with open(args.token_file, encoding="utf-8") as f:
        token = f.read().strip()
    if len(token) < 32:
        raise SystemExit("the token must be at least 32 characters")
    os.makedirs(args.runs_dir, exist_ok=True)
    ThreadingHTTPServer((args.host, args.port), make_handler(Runner(args), token)).serve_forever()


if __name__ == "__main__":
    main()
