# Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.
"""Tests for jotnotify: the reminder schedule and the checks on what the phone sends.

    python3 -m unittest -v notify/test_jotnotify.py
"""

import base64
import io
import json
import os
import tempfile
import types
import unittest
from unittest import mock

import time

# The schedule is in local time (the 08:00 summary), so pin a zone: the times below are all in the
# small hours there, clear of the summary.
os.environ["TZ"] = "America/Los_Angeles"
time.tzset()

import jotnotify as jn

H, D = jn.H, jn.D


def b64(n, lead=b""):
    return base64.urlsafe_b64encode(lead + b"\x01" * (n - len(lead))).rstrip(b"=").decode()


GOOD_SUB = {"endpoint": "https://web.push.apple.com/QGxyz", "keys": {"p256dh": b64(65, b"\x04"), "auth": b64(16)}}


class Schedule(unittest.TestCase):
    def test_offsets_by_lead(self):
        self.assertEqual([n for n, _ in jn.offsets_for(30 * D, False)], ["week", "day", "hour"])
        self.assertEqual([n for n, _ in jn.offsets_for(7 * D, False)], ["day", "hour"])
        self.assertEqual([n for n, _ in jn.offsets_for(5 * H, False)], ["hour"])
        self.assertEqual(jn.offsets_for(30 * 60, False), [("due", 0)])
        self.assertEqual(jn.offsets_for(30, False), [("due", 0)])
        self.assertEqual([n for n, _ in jn.offsets_for(30 * D, True)], ["week", "day"])

    def test_parse_places(self):
        text = "# notes: 1,2\nHome: 47.61012,-122.34211 150 m\nWork: 47.6,-122.3\nBad: 95,10\nnot a place"
        self.assertEqual(jn.parse_places(text), [{"name": "Home", "lat": 47.61012, "lon": -122.34211, "r": 150.0},
                                                 {"name": "Work", "lat": 47.6, "lon": -122.3, "r": 150.0}])

    def test_parse_due(self):
        self.assertFalse(jn.parse_due(["due:2026-10-20t12:00"])[1])
        self.assertTrue(jn.parse_due(["due:2026-10-20"])[1])
        self.assertIsNone(jn.parse_due(["due:friday"]))
        self.assertIsNone(jn.parse_due(["due:2026-13-40"]))


class Subscription(unittest.TestCase):
    def check(self, sub):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "subscription.json"), "w") as f:
                json.dump(sub, f)
            return jn.load_subscription(d)

    def test_accepts_apple(self):
        self.assertIsNotNone(self.check(GOOD_SUB))

    def test_rejects_anything_that_could_reach_elsewhere(self):
        for ep in ("http://web.push.apple.com/x", "https://10.0.0.5/x", "https://web.push.apple.com.evil.test/x",
                   "https://user@web.push.apple.com/x", "https://web.push.apple.com:8443/x", "file:///etc/passwd"):
            with self.subTest(ep=ep):
                self.assertIsNone(self.check(dict(GOOD_SUB, endpoint=ep)))

    def test_rejects_bad_keys(self):
        self.assertIsNone(self.check(dict(GOOD_SUB, keys={"p256dh": b64(64), "auth": b64(16)})))
        self.assertIsNone(self.check(dict(GOOD_SUB, keys={"p256dh": b64(65, b"\x04"), "auth": "not base64!"})))


class Run(unittest.TestCase):
    """Drive run() with a fake Loom and capture what would have been pushed."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        d = self.dir.name
        self.args = types.SimpleNamespace(notify_dir=d, state_dir=d, loom="x", key=os.path.join(d, "k.pem"),
                                          token_file=os.path.join(d, "tok"), page_url="https://example.test/jot/m",
                                          contact="https://example.test", dry_run=True)
        with open(self.args.token_file, "w") as f:
            f.write("t\n")
        jn.init_key(self.args.key)
        self.sent = []
        self.patches = [mock.patch.object(jn.Pusher, "send", lambda s, title, body, link, badge:
                                          self.sent.append((title, body, link, badge))),
                        mock.patch.object(jn, "fetch_places", lambda url: [])]
        for p in self.patches:
            p.start()

    def tearDown(self):
        for p in self.patches:
            p.stop()
        self.dir.cleanup()

    def tick(self, now, todos, actions=(), notes=()):
        if actions:
            with open(os.path.join(self.dir.name, "actions.jsonl"), "a") as f:
                for a in actions:
                    f.write(json.dumps(a) + "\n")
        self.sent.clear()
        with mock.patch.object(jn, "fetch_todos", lambda url: todos), \
                mock.patch.object(jn, "fetch_notes", lambda url: list(notes)), mock.patch.object(jn.time, "time", lambda: now):
            jn.run(self.args)
        return [s[0] for s in self.sent]

    def todo(self, created, due, title="call the bank"):
        return {"id": int(created * 1e6), "title": title, "due": due, "all_day": False,
                "due_str": str(due), "priority": "low"}

    def test_week_out_gets_day_and_hour_reminders_once(self):
        t0 = 1_800_000_000 + 3 * H   # a quiet hour, away from the morning summary
        t = self.todo(t0, t0 + 7 * D)
        self.assertEqual(self.tick(t0 + 60, [t]), [])
        self.assertEqual(self.tick(t0 + 6 * D + 30, [t]), ["call the bank"])      # a day before
        self.assertEqual(self.tick(t0 + 6 * D + 90, [t]), [])                     # not twice
        self.assertEqual(self.tick(t0 + 7 * D - H + 10, [t]), ["call the bank"])  # an hour before

    def test_short_notice_reminds_at_due_time(self):
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 10 * 60, "take the bread out")
        self.assertEqual(self.tick(t0 + 60, [t]), [])
        self.assertEqual(self.tick(t0 + 9 * 60, [t]), [])
        self.assertEqual(self.tick(t0 + 10 * 60 + 20, [t]), ["take the bread out"])
        self.assertEqual(self.tick(t0 + 11 * 60, [t]), [])

    def test_due_in_a_minute_still_reminds_when_first_seen_late(self):
        # Written at t0, due 40 s later, but triage only lands it in Loom 3 minutes after that.
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 40, "move the car")
        self.assertEqual(self.tick(t0 + 220, [t]), ["move the car"])
        self.assertEqual(self.tick(t0 + 280, [t]), [])
        # ...but not once it is more than ten minutes stale.
        u = self.todo(t0 + 1, t0 + 41, "stale")
        self.assertEqual(self.tick(t0 + 41 + 700, [u]), [])

    def test_test_action_sends_one_push(self):
        t0 = 1_800_000_000 + 3 * H
        self.assertEqual(self.tick(t0, [], [{"action": "test"}, {"action": "test"}]), ["Test from Loom"])
        self.assertEqual(self.tick(t0 + 60, []), [])

    def test_missed_reminders_are_not_sent_late_in_a_burst(self):
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 30 * D)
        # First seen 10 days before due: the week-before reminder is still ahead, nothing is sent now.
        self.assertEqual(self.tick(t0 + 20 * D, [t]), [])
        self.assertEqual(self.tick(t0 + 23 * D + 5, [t]), ["call the bank"])

    def test_mute_and_snooze(self):
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 7 * D)
        self.tick(t0 + 60, [t])
        self.tick(t0 + 120, [t], [{"id": t["id"], "action": "mute"}])
        self.assertEqual(self.tick(t0 + 6 * D + 30, [t]), [])
        self.tick(t0 + 6 * D + 60, [t], [{"id": t["id"], "action": "unmute"},
                                         {"id": t["id"], "action": "snooze", "until": t0 + 6 * D + 2 * H}])
        self.assertEqual(self.tick(t0 + 6 * D + H, [t]), [])
        self.assertEqual(self.tick(t0 + 6 * D + 2 * H + 10, [t]), ["call the bank"])

    def test_done_marks_loom_and_drops_the_todo(self):
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 7 * D)
        marked = []
        with mock.patch.object(jn, "mark_done", lambda url, tid: marked.append(tid)):
            self.tick(t0 + 60, [t], [{"id": t["id"], "action": "done"}, {"id": 999, "action": "done"}])
        self.assertEqual(marked, [t["id"]])   # never an id that is not an open todo
        up = jn.read_json(os.path.join(self.dir.name, "upcoming.json"), None)
        self.assertEqual(up["todos"], [])

    def note(self, nid, title="build finished"):
        return {"id": nid, "title": title, "text": "all green", "from": "claude", "at": nid}

    def test_agent_message_is_pushed_once_and_listed(self):
        t0 = 1_800_000_000 + 3 * H
        n = self.note(7)
        self.assertEqual(self.tick(t0, [], notes=[n]), ["build finished"])
        self.assertEqual(self.sent[0][1], "all green")
        self.assertIn("n=7", self.sent[0][2])
        self.assertEqual(self.sent[0][3], 1)
        self.assertEqual(self.tick(t0 + 60, [], notes=[n]), [])
        up = jn.read_json(os.path.join(self.dir.name, "upcoming.json"), None)
        self.assertEqual([x["id"] for x in up["notes"]], [7])

    def test_thread_shows_its_latest_agent_entry(self):
        self.assertEqual(jn.message_of("all green"), "all green")
        thread = "long setup\nstep 1\n\nyou: do it\n\nagent (zserver): done, see x\n\nyou: thanks\n\nagent (here): url"
        self.assertEqual(jn.message_of(thread), "url")
        self.assertEqual(jn.message_of("intro\n\nyou: what now?"), "intro\n\nyou: what now?")

    def test_fetched_thread_keeps_the_whole_jot_for_show_all(self):
        body = {"jots": [{"id": 7, "summary": "s", "tags": ["notify"], "editor": "claude",
                          "text": "setup " * 50 + "\n\nyou: go\n\nagent (zserver): done"},
                         {"id": 8, "summary": "t", "tags": ["notify"], "text": "short"}]}
        with mock.patch.object(jn.urllib.request, "urlopen") as u:
            u.return_value.__enter__.return_value = io.BytesIO(json.dumps(body).encode())
            notes = {n["id"]: n for n in jn.fetch_notes("http://x")}
        self.assertEqual(notes[7]["text"], "done")
        self.assertTrue(notes[7]["full"].startswith("setup"))
        self.assertNotIn("full", notes[8])

    def test_dismissed_message_goes_and_can_be_sent_again(self):
        t0 = 1_800_000_000 + 3 * H
        n, seen = self.note(7), []
        self.tick(t0, [], notes=[n])
        with mock.patch.object(jn, "mark_seen", lambda url, tid: seen.append(tid)):
            self.tick(t0 + 60, [], [{"id": 7, "action": "seen"}, {"id": 8, "action": "seen"},
                                    {"id": 7, "action": "done"}], notes=[n])
        self.assertEqual(seen, [7])   # never an id that does not carry the tag
        up = jn.read_json(os.path.join(self.dir.name, "upcoming.json"), None)
        self.assertEqual(up["notes"], [])
        self.assertEqual(self.tick(t0 + 120, [], notes=[n]), ["build finished"])

    def test_many_messages_make_one_push(self):
        t0 = 1_800_000_000 + 3 * H
        self.assertEqual(self.tick(t0, [], notes=[self.note(i) for i in range(5, 0, -1)]), ["5 messages from agents"])

    def test_seen_swaps_the_tag_and_keeps_the_rest(self):
        got = []
        with mock.patch.object(jn.urllib.request, "urlopen") as u:
            u.return_value.__enter__.return_value.read.return_value = b'{"id": 7, "tags": ["todo", "notify"]}'
            jn.mark_seen("http://x", 7)
            got = json.loads(u.call_args_list[1][0][0].data)
        self.assertEqual(got, {"tags": ["todo", "notify:seen"]})

    def test_reply_appends_and_tags_replied(self):
        with mock.patch.object(jn.urllib.request, "urlopen") as u:
            u.return_value.__enter__.return_value.read.return_value = \
                b'{"id": 7, "text": "which branch?\\n", "tags": ["todo", "notify"]}'
            jn.add_reply("http://x", 7, "the release one")
            got = json.loads(u.call_args_list[1][0][0].data)
        self.assertEqual(got, {"text": "which branch?\n\nyou: the release one",
                               "tags": ["todo", "notify:seen", "replied"], "editor": "user"})

    def test_reply_needs_text_and_a_message(self):
        t0 = 1_800_000_000 + 3 * H
        n, got = self.note(7), []
        self.tick(t0, [], notes=[n])
        with mock.patch.object(jn, "add_reply", lambda url, tid, text, rev: got.append((tid, text)) or True):
            self.tick(t0 + 60, [], [{"id": 7, "action": "reply", "text": "  "},
                                    {"id": 7, "action": "reply", "text": 5},
                                    {"id": 8, "action": "reply", "text": "not a message"},
                                    {"id": 7, "action": "reply", "text": " yes " + "x" * 2000}], notes=[n])
        self.assertEqual(len(got), 1)
        self.assertEqual(got[0][0], 7)
        self.assertEqual(len(got[0][1]), jn.REPLY_CHARS)
        up = jn.read_json(os.path.join(self.dir.name, "upcoming.json"), None)
        self.assertEqual(up["notes"], [])
        state = jn.read_json(os.path.join(self.dir.name, "state.json"), None)
        self.assertEqual(state["replies"], [{"id": 7, "at": t0 + 60}])   # what jotdispatch acts on

    def test_send_hands_a_saved_reply_to_an_agent(self):
        def sent(tags, reply=""):
            j = {"id": 7, "text": "which?\n\nyou: b", "tags": tags}
            got = []
            with mock.patch.object(jn, "edit", lambda url, tid, change: got.append(change(j)) or got[0] is not None):
                jn.send_reply("http://x", 7, reply)
            return got[0]
        saved = ["for:human", "notify:seen", "replied", "reply:loom"]
        self.assertEqual(sent(saved), {"tags": ["for:human", "notify:seen", "replied"], "editor": "user"})
        self.assertEqual(sent(saved, "and c")["text"], "which?\n\nyou: b\n\nyou: and c")
        self.assertEqual(sent(["notify:seen"], "more")["tags"], ["notify:seen", "replied"])
        self.assertIsNone(sent(["notify:seen"]))                            # nothing to send
        self.assertEqual(sent(["todo", "for:human"], "do b")["tags"], ["todo", "for:human", "notify:seen", "replied"])
        self.assertIsNone(sent(["todo", "for:human"]))                      # no decision yet
        self.assertIsNone(sent(["todo", "for:human", "status:done"], "hi"))
        self.assertIsNone(sent(["todo"], "hi"))                             # not a conversation
        self.assertIsNone(sent(["replied", "agent:working"], "hi"))         # an agent has it

    def test_send_is_recorded_for_the_dispatcher(self):
        t0, got = 1_800_000_000 + 3 * H, []
        self.tick(t0, [])
        with mock.patch.object(jn, "send_reply", lambda url, tid, text: got.append((tid, text)) or tid == 7):
            self.tick(t0 + 60, [], [{"id": 7, "action": "send"}, {"id": 8, "action": "send", "text": " x "},
                                    {"id": 9, "action": "send", "text": 5}])
        self.assertEqual(got, [(7, ""), (8, "x")])
        state = jn.read_json(os.path.join(self.dir.name, "state.json"), None)
        self.assertEqual(state["replies"], [{"id": 7, "at": t0 + 60}])

    def test_old_phone_answer_cannot_reply_to_new_turn(self):
        with mock.patch.object(jn.urllib.request, "urlopen") as u:
            u.return_value.__enter__.return_value.read.return_value = \
                b'{"id":7,"updated":10,"text":"A new question","tags":["notify"]}'
            self.assertFalse(jn.add_reply("http://x", 7, "old answer", 9))
            self.assertEqual(u.call_count, 1)
            self.assertTrue(jn.add_reply("http://x", 7, "new answer", 10))
            self.assertTrue(u.call_args.args[0].full_url.endswith("expect_updated=10"))

    def test_bad_actions_are_ignored(self):
        t0 = 1_800_000_000 + 3 * H
        t = self.todo(t0, t0 + 7 * D)
        self.tick(t0 + 60, [t], [{"id": 12345, "action": "mute"},                     # not an open todo
                                 {"id": t["id"], "action": "rm -rf"},
                                 {"id": t["id"], "action": "snooze", "until": t0 + 400 * D}])
        state = jn.read_json(os.path.join(self.dir.name, "state.json"), None)
        self.assertEqual(set(state["todos"]), {str(t["id"])})
        self.assertNotIn("snooze_until", state["todos"][str(t["id"])])
        self.assertFalse(state["todos"][str(t["id"])].get("muted"))

    def test_upcoming_has_summaries_only(self):
        t0 = 1_800_000_000 + 3 * H
        self.tick(t0, [self.todo(t0, t0 + 2 * D)])
        up = jn.read_json(os.path.join(self.dir.name, "upcoming.json"), None)
        self.assertEqual(set(up["todos"][0]), {"id", "title", "due", "all_day", "priority", "muted", "snoozed_until"})
        self.assertTrue(up["vapid_key"])


if __name__ == "__main__":
    unittest.main()
