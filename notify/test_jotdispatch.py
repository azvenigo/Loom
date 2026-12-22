"""Tests for jotdispatch.py and agentrunner.py: python3 -m unittest test_jotdispatch"""

import json
import os
import stat
import sys
import tempfile
import threading
import time
import types
import unittest
import urllib.error
from http.server import ThreadingHTTPServer
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import agentrunner  # noqa: E402
import jotdispatch as jd  # noqa: E402

FAKE_CLAUDE = """#!/usr/bin/env python3
import sys
prompt = sys.stdin.read()
print("args", len(sys.argv), "prompt", prompt.splitlines()[0])
print("notes" if "Notes for this machine" in prompt else "no notes")
import os
print("may push" if "git push" in sys.argv[sys.argv.index("--allowedTools") + 1] else "no push")
print("oauth", os.environ.get("CLAUDE_CODE_OAUTH_TOKEN"))
sys.exit(3)
"""


def jot(text, tags=()):
    return {"id": 7, "text": text, "tags": list(tags)}


class ChooseHost(unittest.TestCase):
    runners = {"gpubox": "http://g"}

    def host(self, text, tags=(), gpu="gpubox"):
        return jd.choose_host(jot(text, tags), "here", self.runners, gpu)

    def test_plain_reply_runs_here(self):
        self.assertEqual(self.host("q?\n\nyou: yes, merge it"), "here")

    def test_named_machine_wins(self):
        self.assertEqual(self.host("q?\n\nyou: do it on gpubox please"), "gpubox")
        self.assertEqual(self.host("q?\n\nyou: render it, but on here"), "here")

    def test_tag_wins(self):
        self.assertEqual(self.host("you: render it on here", ["run:gpubox"]), "gpubox")
        self.assertEqual(self.host("you: hi", ["run:unknown"]), "here")

    def test_gpu_work_goes_to_the_gpu_runner(self):
        self.assertEqual(self.host("you: generate an image of a fox using comfy"), "gpubox")
        self.assertEqual(self.host("you: make a picture of a fox"), "gpubox")
        self.assertEqual(self.host("you: make a picture of a fox", gpu=None), "here")

    def test_only_the_last_reply_counts(self):
        self.assertEqual(self.host("you: render it\n\nagent (gpubox): done\n\nyou: now merge"), "here")


class PushApproval(unittest.TestCase):
    ASK = "Fix it\n\nyou: go\n\nagent (here): Fixed, tests pass. Push Loom master?\n\nyou: "

    def test_cpr_or_a_yes_to_the_question(self):
        for text, want in ((self.ASK + "yes", "yes"), (self.ASK + "Ok, go", "yes"), (self.ASK + "CPR", "cpr"),
                           ("Fixed.\n\nyou: cpr", "cpr"), ("Fixed.\n\nyou: cpr\n\nyou: and tell me", "cpr")):
            self.assertEqual(jd.push_approval(text), want, text)

    def test_anything_else_is_not_approval(self):
        for text in (self.ASK + "no", self.ASK + "don\u2019t push yet", self.ASK + "rename it first",
                     "Built, not pushed. Rename it?\n\nyou: yes", "Fixed.\n\nyou: yes", "Say cpr to push?", "", None,
                     "Fixed.\n\nyou: don't cpr", self.ASK + "yes\n\nagent (here): Pushed.\n\nyou: yes",
                     "Fixed.\n\nyou: cpr\n\nagent (here): Released.\n\nyou: thanks"):
            self.assertIsNone(jd.push_approval(text), text)

    def test_push_is_denied_unless_approved(self):
        for push in (False, True):
            cmd = jd.agentrun.command("claude", "mcp", push=push)
            allowed, denied = (cmd[cmd.index(o) + 1] for o in ("--allowedTools", "--disallowedTools"))
            self.assertEqual("git push" in allowed, push)
            self.assertEqual("git push" in denied, not push)
            self.assertIn("sudo", denied)
            self.assertNotIn("git -C", allowed)
            self.assertEqual("git -C" in denied, not push)

    def test_the_approval_reaches_the_run(self):
        args = types.SimpleNamespace(local_name="here")
        for push in jd.PUSH_RULES:
            with mock.patch.object(jd, "run_local", return_value=(0, "run")) as run:
                jd.run_on(args, "here", 7, "", ["here"], push)
            self.assertIn(jd.PUSH_RULES[push], run.call_args.args[2])
            self.assertEqual(run.call_args.args[3], bool(push))


class Tick(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.replies = os.path.join(self.dir.name, "state.json")
        self.args = types.SimpleNamespace(replies_from=self.replies, max_hourly=2)

    def tearDown(self):
        self.dir.cleanup()

    def write(self, replies):
        with open(self.replies, "w") as f:
            json.dump({"todos": {}, "replies": replies}, f)

    def test_each_reply_once_oldest_first(self):
        now, state = 10_000, {}
        self.write([{"id": 1, "at": now - 60}, {"id": 2, "at": now - 30}])
        self.assertEqual(jd.tick(self.args, state, now), 1)
        self.assertEqual(jd.tick(self.args, state, now), 2)
        self.assertIsNone(jd.tick(self.args, state, now))

    def test_a_second_reply_to_the_same_jot_runs_again(self):
        now, state = 10_000, {}
        self.write([{"id": 1, "at": now - 60}])
        self.assertEqual(jd.tick(self.args, state, now), 1)
        self.write([{"id": 1, "at": now - 60}, {"id": 1, "at": now - 5}])
        self.assertEqual(jd.tick(self.args, state, now), 1)

    def test_old_replies_are_not_run(self):
        now, state = 10_000, {}
        self.write([{"id": 1, "at": now - jd.MAX_AGE - 1}])
        self.assertIsNone(jd.tick(self.args, state, now))
        self.assertEqual(state["handled"], [[1, now - jd.MAX_AGE - 1]])

    def test_hourly_cap_waits_rather_than_drops(self):
        now, state = 10_000, {}
        self.write([{"id": i, "at": now - 10} for i in (1, 2, 3)])
        self.assertEqual([jd.tick(self.args, state, now) for _ in range(3)], [1, 2, None])
        self.assertEqual(jd.tick(self.args, state, now + 3601), 3)

    def test_junk_is_skipped(self):
        now, state = 10_000, {}
        self.write([{"id": "1", "at": now}, {"id": 1}, {"id": True, "at": now}])
        self.assertIsNone(jd.tick(self.args, state, now))


class FakeLoom:
    """jotnotify.edit, against one jot in memory."""

    def __init__(self, j):
        self.j = j

    def edit(self, loom, jid, change):
        body = change(dict(self.j))
        if body is not None:
            self.j.update(body)


class ClaimAndFinalize(unittest.TestCase):
    def test_claim_takes_a_replied_jot_once(self):
        f = FakeLoom(jot("q\n\nyou: go", ["todo", "notify:seen", "replied"]))
        with mock.patch.object(jd.jn, "edit", f.edit):
            self.assertTrue(jd.claim("x", 7))
            self.assertFalse(jd.claim("x", 7))
        self.assertEqual(f.j["tags"], ["todo", "notify:seen", jd.WORKING])

    def test_finalize_reports_an_agent_that_did_not(self):
        f = FakeLoom(jot("q\n\nyou: go", ["todo", "notify:seen", jd.WORKING]))
        with mock.patch.object(jd.jn, "edit", f.edit):
            jd.finalize("x", 7, "here", "exit 1")
        self.assertEqual(f.j["tags"], ["todo", "notify"])
        self.assertTrue(f.j["text"].endswith("agent (here): stopped without reporting back (exit 1)."))

    def test_stale_phone_work_cannot_claim_a_loom_reply(self):
        f = FakeLoom(jot("a question\n\nyou: wait", ["replied", "reply:loom"]))
        with mock.patch.object(jd.jn, "edit", f.edit):
            self.assertFalse(jd.claim("x", 7))
            self.assertEqual(f.j["tags"], ["replied", "reply:loom"])
            self.assertTrue(jd.claim("x", 7, allow_loom_reply=True))
            self.assertEqual(f.j["tags"], [jd.WORKING])

    def test_finalize_leaves_a_finished_jot_alone(self):
        done = jot("q\n\nyou: go\n\nagent (here): merged", ["todo", "notify"])
        f = FakeLoom(dict(done))
        with mock.patch.object(jd.jn, "edit", f.edit):
            jd.finalize("x", 7, "here", "exit 0")
        self.assertEqual(f.j, done)


class Handoff(unittest.TestCase):
    NAMES = ["here", "lab"]

    def test_only_the_run_holding_the_jot_passes_it_on(self):
        f = FakeLoom(jot("x", ["todo", jd.WORKING, "handoff:lab"]))
        with mock.patch.object(jd.jn, "edit", f.edit):
            self.assertEqual(jd.take_handoff("x", 7, "here", self.NAMES), "lab")
        self.assertEqual(f.j["tags"], ["todo", jd.WORKING])
        for tags in (["notify", "handoff:lab"], [jd.WORKING, "handoff:elsewhere"], [jd.WORKING, "handoff:here"]):
            f = FakeLoom(jot("x", tags))
            with mock.patch.object(jd.jn, "edit", f.edit):
                self.assertIsNone(jd.take_handoff("x", 7, "here", self.NAMES))
            self.assertFalse(any(t.startswith(jd.HANDOFF) for t in f.j["tags"]))

    def test_dispatch_follows_handoffs_and_stops_a_loop(self):
        f = FakeLoom(jot("q\n\nyou: build it", ["replied"]))
        args = types.SimpleNamespace(loom="x", local_name="here", runners={"lab": "http://lab"}, gpu_runner=None)
        hosts = []

        def run_on(args, host, jid, extra, names, push):
            hosts.append(host)
            other = "lab" if host == "here" else "here"
            f.j["tags"] = f.j["tags"] + ["handoff:" + other]    # the agent always passes it on
            return 0, "run", host
        with mock.patch.object(jd.jn, "edit", f.edit), mock.patch.object(jd, "get_jot", lambda *a: dict(f.j)), \
                mock.patch.object(jd, "run_on", run_on):
            jd.dispatch(args, 7)
        self.assertEqual(hosts, ["here", "lab", "here", "lab"])
        self.assertEqual(f.j["tags"], ["notify"])
        self.assertIn("handed on 3 times", f.j["text"])


class RunReports(unittest.TestCase):
    def test_local_lifecycle(self):
        args = types.SimpleNamespace(loom="http://example.invalid", local_name="desktop", timeout=60,
                                     claude="claude", model=None, loom_mcp="mcp", runs_dir=".", notes_file=None)
        with mock.patch.object(jd.agentrun, "start") as start, mock.patch.object(jd, "report") as report:
            start.return_value.wait.side_effect = [jd.subprocess.TimeoutExpired("claude", 20), 0]
            code, _ = jd.run_local(args, 7, "test")
            self.assertEqual(code, 0)
            self.assertEqual([c.args[-1] for c in report.call_args_list], ["start", "pulse", "finish"])
            self.assertEqual(report.call_args.args[2], "desktop")

    def test_remote_lifecycle(self):
        args = types.SimpleNamespace(loom="http://example.invalid", runners={"lab": "http://lab"},
                                     timeout=60, runner_token="secret")
        with mock.patch.object(jd, "http_json") as http, mock.patch.object(jd, "report") as report, \
                mock.patch.object(jd.time, "sleep"):
            http.side_effect = [{"run": "job"}, {"state": "running"}, {"state": "done", "exit": 1}]
            self.assertEqual(jd.run_remote(args, "lab", 7, "test"), (1, "job"))
            self.assertEqual([c.args[-1] for c in report.call_args_list], ["start", "pulse", "fail"])
            self.assertEqual(report.call_args.args[2:4], ("lab", "job"))

    def test_reporting_failure_does_not_abort_dispatch(self):
        with mock.patch.object(jd.urllib.request, "urlopen", side_effect=OSError("offline")):
            jd.report("http://example.invalid", 7, "lab", "job", "start")


class Runner(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        d = self.dir.name
        claude = os.path.join(d, "claude")
        with open(claude, "w") as f:
            f.write(FAKE_CLAUDE)
        os.chmod(claude, os.stat(claude).st_mode | stat.S_IEXEC)
        notes = os.path.join(d, "notes.txt")
        with open(notes, "w") as f:
            f.write("publish to /srv/out\n")
        self.token = "t" * 40
        with open(os.path.join(d, agentrunner.OAUTH_FILE), "w") as f:
            f.write("sk-oauth-test\n")
        args = types.SimpleNamespace(claude=claude, model=None, loom_mcp="http://loom/mcp",
                                     token_file=os.path.join(d, "agent-runner.token"),
                                     runs_dir=os.path.join(d, "runs"), notes_file=notes, timeout=30, log_file=None)
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), agentrunner.make_handler(agentrunner.Runner(args), self.token))
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.url = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.dir.cleanup()

    def test_run_and_wait(self):
        name = jd.http_json("POST", f"{self.url}/run", self.token, {"id": 7, "prompt": "do the thing\nmore"})["run"]
        for _ in range(100):
            st = jd.http_json("GET", f"{self.url}/run/{name}", self.token)
            if st["state"] == "done":
                break
            time.sleep(0.05)
        self.assertEqual(st["exit"], 3)
        self.assertIn("prompt do the thing", st["tail"])
        self.assertIn("notes", st["tail"].split("\n")[1])
        self.assertIn("oauth sk-oauth-test", st["tail"])   # the long-lived login, when there is one

    def test_push_only_when_told(self):
        for body, want in (({}, "no push"), ({"push": "yes"}, "no push"), ({"push": True}, "may push")):
            name = jd.http_json("POST", f"{self.url}/run", self.token, dict(body, id=7, prompt="x"))["run"]
            for _ in range(100):
                st = jd.http_json("GET", f"{self.url}/run/{name}", self.token)
                if st["state"] == "done":
                    break
                time.sleep(0.05)
            self.assertIn(want, st["tail"])

    def test_needs_the_token_and_a_good_body(self):
        for token, body in (("wrong" * 10, {"id": 7, "prompt": "x"}), (self.token, {"id": "7", "prompt": "x"}),
                            (self.token, {"id": 7, "prompt": " "}), (self.token, {"id": True, "prompt": "x"})):
            with self.assertRaises(urllib.error.HTTPError) as e:
                jd.http_json("POST", f"{self.url}/run", token, body)
            self.assertIn(e.exception.code, (400, 401))
        with self.assertRaises(urllib.error.HTTPError) as e:
            jd.http_json("GET", f"{self.url}/run/../../etc", self.token)
        self.assertEqual(e.exception.code, 404)


if __name__ == "__main__":
    unittest.main()
