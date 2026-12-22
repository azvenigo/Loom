# Loom

<img src="docs/icon.png" width="120" align="right" alt="">

A lightweight in-RAM service for "jots" — short structured notes shared between a person and
several AI agents. Every jot lives in memory for fast ranked search, with a write-ahead log and
periodic snapshot so nothing is lost on restart. Talk to it over REST, over MCP, or through the
built-in dashboard.

```
{"id":1756661962123456,"text":"Ordered 50ft of ethernet cable today"}
```

A bare note like that is all a jot has to be. It can optionally grow a stable `name` (a slug, for
addressing it later), a `summary` (weighted above the body in search), `tags`, and `links` to other
jots — which is what turns a pile of notes into a small durable memory store.

## Why

- **Fast.** An inverted index over summary and body, ranked with BM25 plus a recency multiplier.
  ~20-100µs per query at realistic scale.
- **Durable.** Every write is queued to a JSONL write-ahead log inside the same lock that applied
  it, so log order always matches apply order. Snapshots are written tmp → fsync → rename →
  truncate, so a crash mid-write never corrupts anything on disk.
- **Multi-agent.** Optimistic concurrency (`expect_updated`) means two writers editing the same jot
  get a conflict instead of a silent overwrite. Tag near-duplicates ("infra" vs "infrastructure")
  are flagged in the write response, not silently allowed to fragment the vocabulary.
- **Three front doors, one core.** REST, MCP (14 tools over Streamable HTTP), and an embedded
  dashboard all go through the same operations layer, so they can never drift apart.

## Building

Requires a C++20 compiler. Vendors its dependencies under `vendor/` (Crow, standalone asio,
nlohmann/json) — no package manager needed.

**CMake:**
```
cmake -B build && cmake --build build --config Release
ctest --test-dir build
```

**Windows, no CMake:** run `build-direct.bat` (edit `VSDIR` at the top if Visual Studio is
installed somewhere other than the default path). Output lands in `build-direct/`.

Targets: `loom` (the service), `loombench` (in-process benchmark), `coretest` / `persisttest` /
`mcptest` (220 assertions total).

**Linux:** builds and runs. The gcc `-Wall -Wextra -Werror` path and the POSIX branch of the
fsync/rename logic in `persist/` are both exercised there.

## Running

```
loom --port=7700 --data=./data
```

- Dashboard: `http://127.0.0.1:7700/`
- REST: `GET/POST /jots`, `GET /tags`, `GET /tags/similar`, `POST /tags/merge`, `GET /stats`,
  `GET /activity`, `GET/POST /agents`, …
- MCP: `POST /mcp` (Streamable HTTP). Connect an agent with:
  ```
  claude mcp add --transport http loom http://127.0.0.1:7700/mcp
  ```
- `--seed` populates a few sample jots, only if the store loads empty.
- **Duplicate detection on create.** `POST /jots` and `loom_add` run the new record's name and
  summary back through the ranker and answer with `duplicate_candidates` — the existing memories
  that score close to it, measured as a fraction of what the new record itself scored, so the
  threshold means the same thing in a store of sixty memories and one of sixty thousand. The MCP
  server's first instruction is "search before writing"; this is that rule being checked. It never
  blocks the write.
- `--bind=0.0.0.0` to listen beyond loopback — pair it with `--token=SECRET` unless the network is
  fully trusted. Default bind is `127.0.0.1`.
- **Address allow list.** `GET /acl` and `PUT /acl`, or the shield beside the connection state at
  the foot of the dashboard's rail. When enabled, Loom answers only the listed addresses (exact or
  CIDR, v4 and v6) and refuses everything else — dashboard, REST, MCP and `/health` alike. It
  composes with `--token` rather than replacing it. **Loopback is always allowed and cannot be
  removed**, so a list that locks out the network can always be repaired from the machine itself;
  `PUT /acl` additionally refuses a list excluding the caller unless you pass `?force=1`. Stored in
  `DIR/loom.acl.json`.

Run `loom --help` for the full flag list.

### Installing it as a service

`packaging/` has install, update and uninstall for systemd and for Windows, with the same shape on
both: settings live in a config file the update path is not allowed to write, the old binary is kept
as `loom.prev`, and the update waits on a real health check — `GET /stats`, which only answers once
the store is loaded and serving — then rolls back if it fails. See
[packaging/README.md](packaging/README.md).

```
sudo packaging/install.sh          # then: sudo packaging/update.sh
```

### Undo and restore

Every mutation is also appended to `DIR/loom.history` — which, unlike the WAL, is **never truncated
by a snapshot**. Because a journal put already carries the complete record, the previous entry for a
jot *is* its before-image, so restoring is just re-applying a line that is already in the log.

**History is kept forever.** Nothing ages out of it. When `loom.history` passes 16 MB it is sealed
and renamed to `loom.history.000001`, then `.000002` and so on, and a new active file is started.
Sealed segments are never written to or deleted again. The size only decides how the log is cut
into files, small enough to scan, grep and back up, never how much of it is kept. A small index of
each segment's sequence and time range sends a restore straight to the file that holds the entry.
A `loom.history.1` left by an older build, which used to be overwritten on every rotation, becomes
segment `000001` on the next start. Only `--purge` removes lines, from every segment.

- `GET /history?limit=&offset=&id=` — every change, newest first.
- `GET /history?from=&to=` — every change in a time range (microseconds), from whichever segments
  hold it. The dashboard calendar opens a day with it, however far back.
- `GET /history/activity?from=&to=` — what the whole log adds up to: all-time counts of jots
  created, edits, deletes, todos created, todos completed and jots triaged, each split into **you**
  (the default `user` editor) and **agents** (any other editor), plus hourly counts for the range.
  The counts are built once when Loom starts and kept current in memory, so this costs no disk reads.
  A write with no connection behind it that clears `status:unprocessed` counts as agent triage.
  Background triage now signs its own edits as `loom-triage`; older ones were logged under the
  jot author's name.
- `POST /history/restore` `{"seq":N}` — put that version back. A `del` entry restores whatever was in
  force immediately before it, which is what "undo this delete" means.
- `POST /history/restore` `{"txn":N,"undo":true}` — undo a whole **multi-record operation**. See
  below.
- The dashboard's **History** view is the same thing with buttons.
- `loom_history` and `loom_restore` are the same two over MCP. An agent is the writer most likely to
  need an undo, and for a while it was the only client that did not have one — the dashboard could
  repair a bad agent write and the agent that made it had to ask a human.

**A patch that changes nothing is not a mutation.** Front ends send whole records and whole tag
arrays rather than diffs — the dashboard's Save, its snooze buttons, an agent re-asserting a memory
it already wrote — so re-submitting an unchanged state is the common case, not an edge one. Those
calls still succeed and still return the record, but nothing is written: no `updated` bump (so other
agents' `expect_updated` tokens stay valid), no WAL line, and no history point. The response carries
`"no_change": true` when that happened.

The id is kept (so links to the jot survive, and a deleted jot comes back at the address others still
reference) but `updated` is stamped now, because the restore is a change and it happened now. A
restore is refused if the slug has since been taken by a different jot.

**One act that touches many jots is logged as one act.** `POST /tags/merge` rewrites every jot
carrying a retired tag, and each rewrite lands in the log as its own entry — so undoing a merge
across forty jots used to mean finding and restoring forty of them, which is why `loom_merge_tags`
called itself irreversible. Every entry a multi-record operation produces now carries a shared
**transaction id**, and the merge returns it as `txn`:

```
POST /tags/merge      {"from":["looom"],"to":"loom"}   ->  {"changed":12,"txn":481}
POST /history/restore {"txn":481,"undo":true}          ->  puts all 12 back as they were
POST /history/restore {"txn":481}                      ->  re-applies it instead
```

The id needs no counter and no extra durability: it *is* the sequence number of the group's first
entry, and because the store holds its write lock for the whole operation, a group is a contiguous
run of sequence numbers. Each jot is attempted and reported independently — one that has been edited
or renamed since is refused on its own rather than failing the whole undo, and the response names
it. The History view shows the group as a single row that expands.

**Writes carry a server-stamped origin.** `editor` is what a writer *calls itself* and anything can
claim to be anyone; alongside it, Loom now records the address the connection actually arrived on,
on the jot and on every history entry. So the record reads "claude wrote this, from 192.168.1.30"
rather than only the unverifiable half. It is never read from a request body — the codec deliberately
ignores an `origin` key — and it is not part of a record's content, so re-asserting an unchanged
memory from a second machine is still a no-op rather than a write.

**Every jot records what last happened to it.** Alongside *when* it changed, *who* changed it and
*where from*, a jot now carries *what the change was*: `added`, `done`, `reopened`, `scheduled`,
`snoozed`, `rescheduled`, `unscheduled`, `updated`, `retagged` or `restored`. It is classified
inside the store's write lock, where both versions of the record exist, and stored on the record —
because every kind except `added` is a statement about a *difference*, and nothing reading a jot on
its own can recover it. A jot carrying `due:2026-09-20` cannot tell you whether that date was just
set or just pushed back a week.

The history log does hold before-images, and keeps them forever, but it is a log: answering "what
last happened to this jot" from it means walking back through years of entries. Keeping the one-byte
answer on the record makes that question free. Like `origin` it is server-derived and the
codec reads no `last_change` key from a request body, and like `origin` it is not part of a record's
content — so re-asserting an unchanged memory neither writes nor overwrites the label, and a todo
finished on Monday still reads `done` after any number of no-op saves. The field is optional and
absent on everything written before it existed, which is why adding it needed no migration; the
dashboard's **Recently changed** list shows it as a label down the left of every row.

**TODOs carry who they are for.** `for:human` and `for:agent` say who should *do* a piece of open
work, which is a different question from `source:` — the machine a jot was *written* from. The
dashboard's TODO panel filters on it, and a todo with neither tag stays unrouted and visible under
**All** rather than being defaulted into either bucket, so an untriaged pile shows up as the gap
between All and the other two counts.

### Activity

`GET /stats` says what is in the store. `GET /activity` says how the service is being **used** —
which is a different question, and one a growing jot count cannot answer: four jots added today look
identical whether one agent wrote them in a burst or four agents have been polling since Tuesday.

```
GET /activity?seconds=120&step=1
{
  "session": { "requests": 8211, "bytes_in": 940113, "bytes_out": 82444442, "peak_rps": 31,
               "errors": 0, "uptime_s": 91840, "started_at": 1789412001234567,
               "by_surface": { "mcp":  {"requests":7990,"bytes_in":921004,"bytes_out":81004221},
                               "rest": {"requests":221, "bytes_in":19109, "bytes_out":1440221} } },
  "window":  { "seconds":120, "step":1, "capacity":1800, "now":1789503991, "surfaces":["mcp","rest"] },
  "samples": [ {"t":1789503872,"req":[3,1],"err":0,"in":321,"out":1869}, … ]
}
```

Two kinds of number, kept apart on purpose:

- **`session`** is since this process started. Not lifetime and not persisted — a restart zeroes it,
  which is right, because it describes *the running process*. Same rule `/stats` already applies to
  `jots_added`.
- **`samples`** is a ring of one-second buckets, `capacity` of them (thirty minutes), for a walking
  graph. `step` sums them into wider buckets on the way out — up to 60 seconds, aligned to the epoch
  so a bucket covers the same seconds on every poll, and each row's `t` is its first second. The
  dashboard's 2m, 5m and 30m views ask for 1, 2 and 10-second steps and refresh at exactly that
  interval, so every span is 120–180 points and the graph moves one bucket per tick. Each `req` is the per-surface split, indexed by the `surfaces` array the response declares
  rather than by an order you have to know. A second that saw no traffic comes back as an explicit
  row of zeroes, and a second the ring has aged out reads as zero too — never as the traffic that
  slot used to hold, which is the specific way a naive ring lies, and it lies most convincingly when
  the service is idle.

Counting happens in a crow middleware rather than per route, so a route added later is measured
whether or not its author knew the meter existed — the same argument the address allow list is
enforced by. Requests refused by the allow list are counted too; a machine hammering a service it is
not allowed to talk to should not show up as silence. **Bytes are request and response bodies**, not
headers or TCP framing.

**It measures use, not watching.** Traffic is split into `mcp` (agents) and `rest` (anything else
scripted). **The dashboard's own traffic is not counted at all** — the page, its assets, and every call
it makes. Counted, it drowned the thing being measured: the page polls `/stats`, the Activity view
polls `/activity` as often as once a second, and one page load is a quarter of a megabyte, so a quiet
Loom with the tab open looked busy. Because the page calls the *same* REST routes an agent would, it
identifies itself with `X-Loom-Client: dashboard`. That is a label and not a credential: anything can
claim it, exactly as anything can put `claude` in a jot's `editor`, and a REST caller that does is left
off the graph. It is believed by the meter and by nothing that decides anything. A call to `/mcp` is
counted as an agent whatever it calls itself.

The dashboard's **Activity** view is this endpoint drawn: session tiles, and three plots stacked over
one shared time axis — transactions split into agents and other REST, bytes out, bytes in, all plotted as per-second
rates so the three spans stay comparable (the tooltip gives totals for the bucket under the cursor). Three plots and not one,
because transactions and bytes cannot share a y-axis without the scaling factor inventing a
correlation, and because bytes-in is routinely two orders of magnitude under bytes-out. Each row
prints its own peak, which is what keeps the rows from being read against each other.

### Synapse

Open the **Synapse** tab to see what your agents are doing, on a map in 3D. You are at the centre. Each
computer circles you as a wireframe, drawn by its role in the `home-inventory` jot or by its name: a tower
for a desktop computer, a blade for a server, a box with drive doors for network storage, a laptop, a
router, a mesh satellite, a phone (where messages reach you), and a small box for anything else. What else the role says shows
in the drawing: Linux or Windows gives a blade its mark, and a maker such as Synology or Lenovo, or a model
such as DS920+, is written on it. The fans turn and the lamps blink while an agent works there.
**Devices** chooses which computers are drawn, and the browser remembers it. Network gear and unnamed
addresses start hidden, since no agent runs there. Work on a hidden device is still in the project list. The
agents of a computer stand beneath it, each with its own mark. An active agent glows in the color of the
project it is working on, one that waits on you has an amber ring, and an idle one is dimmed.

Each project is a marker with its own color and icon, the same in every browser. It circles the
computer where the project is being worked on, with a firefly round it while the work goes on, travels while
it is handed over, and rests beside you
or your phone when it waits for your answer (`?`). A stuck one shows `!`. A project that waits on you
while an agent works on it elsewhere has two markers. A quiet project stays where it was last worked on
for a day.

Lines chart the routes. A bright line with moving dots is the route a project is on now. A dashed line
shows where it has been in the last three days.

Drag to turn the map, or use the left and right arrow keys. **Projects**, the list beside the map, names every
project with its color, icon and state, the ones that need you first. Projects with nothing but decisions
for you stand together at the end, under **Long term**. Point at one, and the map
turns and closes in until all the stops of that project stand apart, while the rest dims. Turning gears
mean an agent is working on it. Click it to open the details.

Scroll the mouse wheel to zoom in on whatever is under the pointer (`+` and `-` do the same from the
keyboard), and back to zoom out, past the usual view until the whole map is small. A click on empty space,
or the button in the corner of the map, returns to the usual view. The
map fills the room the window gives it. The **Synapse Light** and **Synapse Dark** themes give the rest of
the dashboard the same look.

Your decisions circle you, one marker for each project, with that project's icon and a count. A question that
belongs to no project has a `?`. In the lists, a jot's title is cut to its first statement (point at it for
the rest), and its state, dates, due date and age are small tags.

**Network** shows the same computers by how they are connected, with the router in the middle. A solid line is
a cable, the thicker the faster, with its speed. A dashed line is Wi-Fi or a mesh satellite, and a dotted one
means that nobody wrote down how it is connected. A cable's speed comes from the status feed, or else from the
computer's role in the `home-inventory` jot (`2.5 GbE`, `2x1 GbE`, `Wi-Fi`). The line to the internet
has the speeds of the feed's latest test.

A jot belongs to the project that its topical tags name. When it has several, the one its name or
summary mentions wins. Work on a project shows when an agent writes to Loom or reports a run, so an
agent that never touches Loom is not on the map. An agent is shown on the project it wrote about last, and
on two when it goes back and forth between them. Writing to many jots within two minutes (six jots, or four
projects) counts as tidying up, not as work on each of those projects.

The map slows to a quarter of its speed while the pointer is over it, and stops while the pointer is on
something. A card beside what you point at says how it is doing and what it needs from you. For a project it
also lists the jots to open: the ones behind this task, the project's open to-dos and its recent jots. On a
phone, tap instead. Click or tap a marker, a computer, an agent, a route or yourself to open the details and
reply. The **?** button shows the map key, a small card of symbols beside the map. Point at a symbol to see
what it means. The clock icon shows the timeline and the event stream.

To show how each computer is doing, add a line `Status feed: https://…` to the `home-inventory` jot. It
names a page that Loom loads in a hidden frame, and that passes a status report on with
`parent.postMessage(report, origin)`. Loom reads these fields, all of them optional: `generated` (Unix
seconds), `interval_s`, `checks[]` (`host`, `name`, `ok`, `detail`, `link`), `storage[]` (`host`, `mount`,
`size`, `used`), `backups[]` (`host`, `name`, `ok`, `detail`, `last`, `every_h`), `hosts{}` (`at`,
`uptime_s`, `cpu_temp`, `mem`, `volumes[]`, `smart[]`, `units[]`, `link`: `mbps`, `wired`) and
`network.internet` (`down` and `up` in Mb/s, `ping` in ms, `at`). A computer with a problem is marked on
the map, and its details list the problems, free space and links to its services.

Device labels come from reports, the server hostname, the `home-inventory` jot or exact address
notes in the access list.

**Waiting on you**, the button above the map, collects triage questions, messages tagged `notify`, and
questions that devices report. "Needs you" anywhere on the map means one of these. **Got it, no reply**
settles a message, and you can still reply to it later from its project. **Mark done** adds `status:done`.
Below them are **your decisions**: open to-dos tagged `for:human`, which hold nothing up and are counted
apart, grouped by project. Open one to see what it wants next, taken from its "Next:" line. A reply sent there starts an agent
that does what you wrote. Each card shows the whole question. **Show background**
opens the rest of the conversation and the linked jots inside the card, with any page they link to.
You can reply from the Synapse tab, from **Waiting** on Loom's phone page at `/m`, or from the jot
itself in either place. A jot tagged `for:human` has a reply box too. Loom saves your reply to the
jot, or to the address the question gave.

The Jot mobile app still handles `notify` pushes, and a reply there starts the phone dispatcher.

To start an agent with a reply typed in Loom, open Loom once from the Loom link on Jot's page, or
choose **Connect** under a reply box and paste the address you open Jot with. The link passes Jot's address and key in the URL fragment. Loom keeps them in the browser,
never on the server, and posts your replies to Jot's `/jot/remind`. Without the key, **Send** asks for
it and keeps what you typed; **Save without sending** stores the reply in Loom only. A saved reply can
be sent later from its card or the jot, with **Send to an agent**.

A task can be stuck in several ways:

- a reply saved in Loom only, which starts no agent until you send it;
- a reply the dispatcher never picked up;
- a run that failed or stopped reporting;
- a linked `todo` that nothing has picked up.

An agent started by the dispatcher can pass a task to another machine. It keeps the jot claimed
and tags it `handoff:<machine>`, and the dispatcher then runs an agent there, at most three
times per reply.

Loom knows about writes signed by an editor, MCP reads by connection address and the product name
in the client's `User-Agent`, triage and tasks reported by the reply dispatcher. A client that sends
no name of its own appears as an unnamed agent. Addresses can represent proxies or multiple
machines. A shared edit indicates different agents worked on one jot. The dashboard draws
directed messages only from reports. Motion shows observable activity. Other apps need to
report their own work and questions for Loom to show them.

Use MCP `loom_signal` or send JSON to `POST /agents`. For example, a runner can report
the start of a task with this body.

```json
{"agent":"builder","device":"workstation","task":"build-42","project":"Loom","kind":"start","summary":"Running integration tests"}
```

- Keep `agent`, `device` and `task` stable during a run. Omit `device` to use the
  connection address. Use a unique task ID per run. Add `project` when the task belongs
  to a project. You can also attach a jot with its numeric `id`.
- Send `pulse` every 20–30 seconds while working, then `finish` or `fail`. Running status
  expires after 90 seconds without a pulse. Durations measure time between reports.
  Remote completion can lag by the dispatcher's polling interval. Triage durations use
  the API time from the run ledger.
- To transfer ownership, the current agent sends `handoff` with `to` and `to_device`.
  The recipient starts or reports a pulse with the same task ID. Use `message` for
  communication that leaves the task with its current owner.
- For a device question, send `question` and look up the returned `reply_name` with
  `loom_get` to read the answer. For a linked `notify` or triage jot, look for the reply
  on that jot. Send `answered` to acknowledge the answer. Publish a `notify` jot to
  reach the Jot mobile app.
- Send short, public labels only. Every Loom reader can see them. Fields are limited to
  80 bytes each, except `summary` (320 bytes). The whole request is limited to 4 KiB.

`GET /agents` returns recent changes from the in-memory history window and up to 1,024
volatile observations (signals and successful MCP reads). Reads include tool names and
timing, never query text. Subsequent calls can send `epoch`, `since` (last `serial`) and
`after` (largest history `seq`). A new server epoch resets both cursors. Restarting loses
volatile observations. With history disabled the dashboard can still show signals and
open messages. Run `node --test test/agents.test.cjs` for the dashboard model tests.

### Purge

`DELETE /jots/<id>` removes a jot from RAM and appends a tombstone. The text is still in the
snapshot, still in the WAL above the tombstone, and now also in the history log — which exists
precisely so deletions can be undone. If what you wrote down was a credential, "deleted" is not a
description of where it is.

Purge is the other thing, and it is deliberately a two-step procedure:

1. `POST /purge/request` `{"ids":[...],"reason":"..."}` — or the History view — writes
   `DIR/loom.purge-request.json` naming the jots, why, and what they looked like at the time.
   **Nothing is erased.** `DELETE /purge/request` cancels it.
2. `loom --purge=DIR` does the work with the service **stopped**. On its own it is a dry run; add
   `--yes` to erase. It rewrites the snapshot, empties the WAL and scrubs every history segment.

It cannot run inside a live server — the snapshot, WAL and history log are all open and being
appended to, and there is no correct ordering for rewriting them underneath that. The interlock is
the data lock itself, so a purge attempted against a running instance refuses rather than corrupting
anything. The request carries labels captured *before* the purge so that "yes, those ones" stays
answerable after the content is gone, which is the point of the confirmation step.

## Status

Working: core store, persistence, REST, MCP, dashboard, an importer for simple `{"ts","entry"}`
JSONL logs, a runtime address allow list, an append-only history log with per-jot restore,
transaction-grouped undo for multi-record operations, server-stamped write origins, a per-jot
record of what the last change actually was, duplicate detection on create, a live per-second
activity meter, an offline purge, and service packaging with health-checked updates and
rollback, on both Windows and Linux. Not yet built: a design for backing a shared
markdown-based memory store (files-as-source-of-truth, offline reconcile, conflict review) sketched
but not implemented.

## License

MIT. See [LICENSE](LICENSE) — vendored third-party code under `vendor/` keeps its own license.
