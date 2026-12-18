// Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.
//////////////////////////////////////////////////////////////////////////////////////////////////
// persisttest - assertions over the durability layer.
//
// Separate from coretest because it needs the codec and journal objects, which are compiled at a
// relaxed warning level (vendored nlohmann does not survive /Wall /WX). Keeping it apart is what
// lets core stay strict.
//
// The properties asserted here are the ones that are invisible until the day they matter:
//
//   - a hard kill loses nothing that was flushed
//   - a torn final line is DROPPED, not treated as corruption that blocks startup
//   - replay is idempotent, so restarting twice does not double the store
//   - a delete replays in the right order relative to the puts around it
//   - the snapshot commit point (tmp -> fsync -> rename -> truncate) never loses records
//
// Every case here was reproduced by hand against the running server first; these exist so they
// stay fixed.
//////////////////////////////////////////////////////////////////////////////////////////////////

#include "codec/JotJson.h"
#include "core/JotStore.h"
#include "core/Ops.h"
#include "persist/History.h"
#include "persist/Journal.h"
#include "vendor/json.hpp"
#include "persist/Snapshot.h"
#include "persist/Places.h"
#include "persist/TriageClient.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int gnChecks = 0;
    int gnFailed = 0;

    void Check(bool bCondition, const char* pWhat)
    {
        ++gnChecks;
        std::printf("  %s  %s\n", bCondition ? "ok  " : "FAIL", pWhat);
        if (!bCondition)
            ++gnFailed;
    }

    void Section(const char* pName) { std::printf("\n[%s]\n", pName); }

    std::string gsDir;

    SnapshotConfig Paths()
    {
        SnapshotConfig c;
        c.msPath    = gsDir + "/loom.snapshot";
        c.msWalPath = gsDir + "/loom.wal";
        return c;
    }

    void Reset()
    {
        std::error_code ec;
        std::filesystem::remove_all(gsDir, ec);
        std::filesystem::create_directories(gsDir, ec);
    }

    JotInput Text(const std::string& s)
    {
        JotInput in;
        in.msText = s;
        return in;
    }

    size_t CountLines(const std::string& sPath)
    {
        FILE* p = std::fopen(sPath.c_str(), "rb");
        if (!p)
            return 0;
        size_t n = 0;
        int ch;
        while ((ch = std::fgetc(p)) != EOF)
        {
            if (ch == '\n')
                ++n;
        }
        std::fclose(p);
        return n;
    }

    //--------------------------------------------------------------------------------------------

    void TestJournalReplay()
    {
        Section("journal replay");
        Reset();

        tJotID nKeep = 0, nDoomed = 0;
        {
            JotStore store;
            Ops      ops(store);
            Journal  journal;

            JournalConfig cfg;
            cfg.msPath = Paths().msWalPath;
            cfg.mSync  = eSyncPolicy::kAlways;
            Check(!journal.Open(cfg), "journal opens");
            store.SetJournalSink(&journal);

            AddResult a, b;
            JotInput named = Text("the surviving record");
            named.msName = "keeper";
            named.mTags  = std::vector<std::string>{ "durability" };
            ops.Add(named, a);
            nKeep = a.mJot.mID;

            ops.Add(Text("this one gets deleted"), b);
            nDoomed = b.mJot.mID;

            // An edit after the create: replay must end at the LAST value, not the first.
            AddResult upd;
            ops.Update(nKeep, Text("edited before the crash"), 0, upd);

            ops.Delete(nDoomed);

            Check(!journal.Flush(), "flush succeeds");
            journal.Close();
        }

        // Fresh process, so to speak.
        {
            JotStore store;
            size_t nApplied = 0, nDropped = 0;
            Check(!Journal::Replay(Paths().msWalPath, store, nApplied, nDropped), "replay succeeds");
            Check(nDropped == 0, "nothing dropped from an intact log");
            Check(store.Size() == 1, "the deleted record did not come back");

            Jot jot;
            Check(store.GetByName("keeper", jot), "named record recovered by slug");
            Check(jot.msText == "edited before the crash", "the LAST write won, not the first");
            Check(jot.mID == nKeep, "id preserved across replay");
            Check(jot.mTags.size() == 1, "tags survived interning round-trip");
        }
    }

    void TestTornFinalLine()
    {
        Section("torn final line");
        Reset();

        {
            JotStore store;
            Ops      ops(store);
            Journal  journal;

            JournalConfig cfg;
            cfg.msPath = Paths().msWalPath;
            cfg.mSync  = eSyncPolicy::kAlways;
            journal.Open(cfg);
            store.SetJournalSink(&journal);

            AddResult r;
            ops.Add(Text("a complete record"), r);
            journal.Flush();
            journal.Close();
        }

        // Exactly what a power cut mid-write leaves behind: a partial line, no newline.
        {
            FILE* p = std::fopen(Paths().msWalPath.c_str(), "ab");
            const char* pTorn = "{\"op\":\"put\",\"jot\":{\"id\":424242,\"text\":\"never fini";
            std::fwrite(pTorn, 1, std::strlen(pTorn), p);
            std::fclose(p);
        }

        {
            JotStore store;
            size_t nApplied = 0, nDropped = 0;
            const std::error_code ec = Journal::Replay(Paths().msWalPath, store, nApplied, nDropped);

            // The important half: a torn tail is EXPECTED crash residue. Refusing to start over one
            // would turn a clean recovery into an outage.
            Check(!ec, "replay does not fail on a torn tail");
            Check(nDropped == 1, "the torn line is counted as dropped");
            Check(store.Size() == 1, "the intact record before it still loaded");

            Jot jot;
            Check(!store.Get(424242, jot), "the torn record is not present");
        }
    }

    void TestReplayIdempotent()
    {
        Section("replay idempotence");
        Reset();

        {
            JotStore store;
            Ops      ops(store);
            Journal  journal;
            JournalConfig cfg;
            cfg.msPath = Paths().msWalPath;
            cfg.mSync  = eSyncPolicy::kAlways;
            journal.Open(cfg);
            store.SetJournalSink(&journal);

            for (int i = 0; i < 20; ++i)
            {
                AddResult r;
                ops.Add(Text("record " + std::to_string(i)), r);
            }
            journal.Flush();
            journal.Close();
        }

        // Replaying the same log twice into the same store must not duplicate anything - which is
        // what makes a put carry the whole record rather than a delta.
        JotStore store;
        size_t nApplied = 0, nDropped = 0;
        Journal::Replay(Paths().msWalPath, store, nApplied, nDropped);
        const size_t nFirst = store.Size();
        Journal::Replay(Paths().msWalPath, store, nApplied, nDropped);

        Check(nFirst == 20, "first replay loaded everything");
        Check(store.Size() == nFirst, "second replay changed nothing");
    }

    void TestSnapshotCycle()
    {
        Section("snapshot cycle");
        Reset();

        const SnapshotConfig paths = Paths();

        {
            JotStore store;
            Ops      ops(store);
            Journal  journal;
            JournalConfig cfg;
            cfg.msPath = paths.msWalPath;
            cfg.mSync  = eSyncPolicy::kAlways;
            journal.Open(cfg);
            store.SetJournalSink(&journal);

            for (int i = 0; i < 10; ++i)
            {
                JotInput in = Text("snapshot record " + std::to_string(i));
                if (i % 3 == 0)
                    in.msName = "snap-" + std::to_string(i);
                AddResult r;
                ops.Add(in, r);
            }

            journal.Flush();
            Check(CountLines(paths.msWalPath) == 10, "log holds every mutation before the snapshot");

            size_t nWritten = 0;
            Check(!SNAPSHOT::Write(paths, store, &journal, nWritten), "snapshot writes");
            Check(nWritten == 10, "every live record made it into the snapshot");
            Check(CountLines(paths.msPath) == 10, "snapshot file has one line per record");

            // Truncation is the LAST step, after the rename commit point.
            Check(CountLines(paths.msWalPath) == 0, "log truncated once the snapshot is durable");

            // Writes after the snapshot land in the fresh log.
            AddResult after;
            ops.Add(Text("written after the snapshot"), after);
            journal.Flush();
            Check(CountLines(paths.msWalPath) == 1, "post-snapshot write goes to the new log");
            journal.Close();
        }

        {
            JotStore store;
            size_t nLoaded = 0, nReplayed = 0, nDropped = 0;
            Check(!SNAPSHOT::Load(paths, store, nLoaded, nReplayed, nDropped), "load succeeds");
            Check(nLoaded == 10, "snapshot half restored");
            Check(nReplayed == 1, "log half replayed on top");
            Check(store.Size() == 11, "both halves present, nothing double-counted");

            Jot jot;
            Check(store.GetByName("snap-0", jot), "named record survived the snapshot round-trip");
        }
    }

    void TestLastChangeSurvivesRestart()
    {
        Section("last change survives a restart");
        Reset();

        const SnapshotConfig paths = Paths();
        tJotID nSnoozed = kInvalidJotID, nDone = kInvalidJotID;

        {
            JotStore store;
            Ops      ops(store);
            Journal  journal;
            JournalConfig cfg;
            cfg.msPath = paths.msWalPath;
            cfg.mSync  = eSyncPolicy::kAlways;
            journal.Open(cfg);
            store.SetJournalSink(&journal);

            // One jot whose last change lands in the SNAPSHOT half, one whose last change lands in
            // the WAL half - the field has to come back through both readers, and they are separate
            // code paths that could each drop it on its own.
            JotInput in;
            in.msText = "Get the case out of the closet.";
            in.mTags  = std::vector<std::string>{ "todo", "due:2026-09-13t17:00" };
            AddResult created;
            ops.Add(in, created);
            nSnoozed = created.mJot.mID;

            JotInput later;
            later.mTags = std::vector<std::string>{ "todo", "due:2026-09-27t17:00" };
            AddResult r;
            ops.Update(nSnoozed, later, 0, r);
            Check(r.mJot.mLastChange == eChangeKind::kSnoozed, "snoozed before the snapshot");

            JotInput second;
            second.msText = "Verify /mnt/fast/Alex against the NAS.";
            second.mTags  = std::vector<std::string>{ "todo" };
            AddResult other;
            ops.Add(second, other);
            nDone = other.mJot.mID;

            journal.Flush();
            size_t nWritten = 0;
            Check(!SNAPSHOT::Write(paths, store, &journal, nWritten), "snapshot writes");

            // After the checkpoint, so this one is only in the fresh log.
            JotInput done;
            done.mTags = std::vector<std::string>{ "todo", "status:done" };
            ops.Update(nDone, done, 0, r);
            Check(r.mJot.mLastChange == eChangeKind::kDone, "finished after the snapshot");
            journal.Flush();
            journal.Close();
        }

        {
            JotStore store;
            size_t nLoaded = 0, nReplayed = 0, nDropped = 0;
            Check(!SNAPSHOT::Load(paths, store, nLoaded, nReplayed, nDropped), "reload succeeds");

            Jot jot;
            Check(store.Get(nSnoozed, jot) && jot.mLastChange == eChangeKind::kSnoozed,
                  "a kind written before the snapshot comes back out of the snapshot");
            Check(store.Get(nDone, jot) && jot.mLastChange == eChangeKind::kDone,
                  "a kind written after it comes back out of the replayed log");
        }
    }

    void TestNoPersistIsSilent()
    {
        Section("no sink attached");

        // The store must work identically with no journal - that is the --no-persist path, and the
        // path every unit test in coretest runs on.
        JotStore store;
        Ops      ops(store);

        AddResult r;
        Check(!ops.Add(Text("no journal attached"), r), "add works with no sink");
        Check(!ops.Delete(r.mJot.mID), "delete works with no sink");
        Check(store.Size() == 0, "store is consistent");
    }

    FlatJot HistJot(tJotID id, const std::string& sText)
    {
        FlatJot jot;
        jot.mID     = id;
        jot.msName  = "jot-" + std::to_string(id);
        jot.msText  = sText + std::string(200, 'x');
        jot.mTags   = { "segmenttest" };
        return jot;
    }

    void TestHistorySegments()
    {
        Section("history is kept forever, in sealed segments");
        Reset();

        const std::string sPath = gsDir + "/loom.history";

        // What an older build left behind: one previous generation, which it would have overwritten
        // at the next rotation.
        if (FILE* p = std::fopen((sPath + ".1").c_str(), "wb"))
        {
            std::fputs("{\"seq\":1,\"at\":1000,\"op\":\"del\",\"id\":42,\"name\":\"legacy-entry\"}\n", p);
            std::fclose(p);
        }

        HistoryConfig hc;
        hc.msPath            = sPath;
        hc.mnMaxBytes        = 4096;   // a few entries per file, so the test crosses many boundaries
        hc.mnMemory          = 4;      // so almost every lookup has to go to the files
        hc.mnFlushIntervalMS = 5;

        std::error_code ec;
        uint64_t nTxnID = 0;
        {
            History history;
            Check(!history.Open(hc), "the log opens beside a legacy .1");
            Check(!std::filesystem::exists(sPath + ".1", ec) &&
                  std::filesystem::exists(sPath + ".000001", ec),
                  "the legacy .1 becomes segment 000001 instead of waiting to be overwritten");

            // What Open() left behind - the adopted legacy file. Any segment beyond this count was
            // sealed by the running writer.
            const size_t nSegmentsAtOpen = history.Stats().mnSegments;

            // seqs 2..61
            for (int i = 0; i < 60; ++i)
                history.OnPut(HistJot(1000 + i, "version one of " + std::to_string(i)));
            // seq 62
            history.OnDelete(1005);

            // seqs 63..82, one batch each, so the group is cut by at least one seal.
            history.BeginTransaction();
            for (int i = 0; i < 20; ++i)
            {
                history.OnPut(HistJot(2000 + i, "merged " + std::to_string(i)));
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
            }
            nTxnID = history.EndTransaction();
            Check(nTxnID == 63, "the transaction is named after its first seq");

            // seq 83: the oldest jot again, so it now lives in the first segment AND the last file.
            history.OnPut(HistJot(1000, "version two of 0"));

            // MORE SEGMENTS THAN AT OPEN, not a fixed count. The writer seals only between batches,
            // and a batch is whatever queued inside one flush interval - so the 60 puts above, issued
            // back to back, usually land as ONE batch and ONE seal however many 4096-byte files
            // their bytes would fill. A fixed count therefore measures thread scheduling. It used to
            // be ">= 5" and saw 4. What the check means is only that a seal happened while this
            // History object was alive, before any restart could have done it.
            bool bSealedLive = false;
            for (int i = 0; i < 200 && !bSealedLive; ++i)
            {
                bSealedLive = history.Stats().mnSegments > nSegmentsAtOpen;
                if (!bSealedLive)
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            Check(bSealedLive, "the active file is sealed while running, not only at a restart");
        }

        // Every file, in order: contiguous numbering and a gapless, increasing seq across all of them.
        const std::vector<std::string> vFiles = History::AllFiles(sPath);
        std::vector<uint64_t> vSeqs;
        size_t nTxnFiles = 0;
        for (const std::string& sFile : vFiles)
        {
            bool bHasTxn = false;
            std::ifstream in(sFile);
            std::string sLine;
            while (std::getline(in, sLine))
            {
                const nlohmann::json j = nlohmann::json::parse(sLine, nullptr, false);
                if (j.is_discarded())
                    continue;
                vSeqs.push_back(j.value("seq", 0ull));
                if (j.value("txn", 0ull) == nTxnID)
                    bHasTxn = true;
            }
            if (bHasTxn)
                ++nTxnFiles;
        }

        bool bNumbered = vFiles.size() >= 3 && vFiles.back() == sPath;
        for (size_t i = 0; bNumbered && i + 1 < vFiles.size(); ++i)
        {
            char sz[32];
            std::snprintf(sz, sizeof(sz), ".%06zu", i + 1);
            bNumbered = vFiles[i] == sPath + sz;
        }
        Check(bNumbered, "segments are numbered 000001 upward with no gaps, active file last");

        bool bGapless = vSeqs.size() == 83;
        for (size_t i = 0; bGapless && i < vSeqs.size(); ++i)
            bGapless = vSeqs[i] == i + 1;
        Check(bGapless, "all 83 entries survive, seq 1..83 in order across every file");
        Check(nTxnFiles >= 2, "the transaction really does straddle a segment boundary");

        {
            History history;
            Check(!history.Open(hc), "the segmented log reopens");

            HistoryStats st = history.Stats();
            Check(st.mnSegments == vFiles.size() - 1, "every sealed segment is indexed");

            HistoryEntry e;
            Check(history.Get(1, e) && e.mbDelete && e.mID == 42,
                  "the legacy generation's entry is still reachable by seq");
            Check(history.Get(2, e) && e.mID == 1000 && e.msRecord.find("version one of 0") != std::string::npos,
                  "the first entry of the first sealed segment is reachable by seq");
            Check(history.Previous(62, e) && e.mID == 1005 && !e.mbDelete,
                  "undo of a delete finds the put before it in an older segment");
            Check(history.Previous(83, e) && e.mnSeq == 2,
                  "the previous version is found even when every file in between lacks it");

            std::vector<HistoryEntry> vTxn;
            history.ListTransaction(nTxnID, vTxn);
            bool bWhole = vTxn.size() == 20;
            for (size_t i = 0; bWhole && i < vTxn.size(); ++i)
                bWhole = vTxn[i].mnSeq == nTxnID + i;
            Check(bWhole, "a transaction split across segments comes back whole, oldest first");

            std::vector<HistoryEntry> vRows;
            size_t nTotal = 0;
            history.List(kInvalidJotID, 100, 0, vRows, nTotal);
            Check(vRows.size() == 4 && vRows[0].mnSeq == 83,
                  "a restart fills the memory window even when the active file is nearly empty");

            history.OnPut(HistJot(3000, "after the restart"));
        }

        {
            History history;
            Check(!history.Open(hc), "reopens again");
            HistoryEntry e;
            Check(history.Get(84, e) && e.mID == 3000, "the counter continued across the restart");
        }

        // The purge tool's one sanctioned exception: a purged jot leaves every segment.
        size_t nRemoved = 0, nKept = 0;
        bool   bRewrote = true;
        for (const std::string& sFile : History::AllFiles(sPath))
        {
            size_t nR = 0, nK = 0;
            bRewrote = !History::PurgeFile(sFile, { 1000 }, nR, nK) && bRewrote;
            nRemoved += nR;
            nKept    += nK;
        }
        Check(bRewrote, "purge rewrites every file of the log");
        Check(nRemoved == 2 && nKept == 82, "purge removes the jot from the first segment and the last");

        {
            History history;
            Check(!history.Open(hc), "reopens after the purge");
            HistoryEntry e;
            Check(!history.Get(2, e) && !history.Get(83, e), "neither purged version is reachable");
            Check(history.Get(3, e) && e.mID == 1001, "its neighbours are untouched");
        }
    }

    void TestHistoryActivity()
    {
        Section("activity tallies: who did what, across all of history");
        Reset();

        HistoryConfig hc;
        hc.msPath            = gsDir + "/loom.history";
        hc.mnMaxBytes        = 1024;   // sealed often, so a reopen has to tally from sealed segments
        hc.mnMemory          = 2;
        hc.mnFlushIntervalMS = 5;

        const auto Put = [](History& h, tJotID id, const char* pEditor, const char* pOrigin,
                            const char* pChange, std::vector<std::string> vTags)
        {
            FlatJot jot = HistJot(id, "activity");
            jot.msEditor     = pEditor;
            jot.msOrigin     = pOrigin;
            jot.msLastChange = pChange;
            jot.mTags        = std::move(vTags);
            h.OnPut(jot);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        };

        const auto Expect = [](const ActivitySummary& sum, const char* pWhen)
        {
            const auto Is = [&](eActivity k, uint64_t nHuman, uint64_t nAgent)
            { return sum.mTotals[0][k] == nHuman && sum.mTotals[1][k] == nAgent; };
            std::string s = pWhen;
            Check(Is(kActAdded, 2, 1),     (s + ": added - two by a person, one by an agent").c_str());
            Check(Is(kActUpdated, 2, 1),   (s + ": updated - a run of edits by one editor counts once").c_str());
            Check(Is(kActDeleted, 1, 0),   (s + ": deleted").c_str());
            Check(Is(kActTodoAdded, 0, 2), (s + ": todos added, and a restore is not a new one").c_str());
            Check(Is(kActTodoDone, 1, 0),  (s + ": todos done, counted once through delete and restore").c_str());
            Check(Is(kActTriaged, 0, 2),   (s + ": triaged - an unsigned in-process write is the agent").c_str());
        };

        {
            History h;
            Check(!h.Open(hc), "the log opens");
            const tJotID A = 5000, B = 5001, C = 5002;
            // Newer ids than the log's start would be, so the pre-label rule is not what decides.
            Put(h, A, "",            "10.0.0.1", "added",   { "status:unprocessed" });
            Put(h, A, "loom-triage", "",         "updated", { "todo" });
            Put(h, A, "loom-triage", "",         "updated", { "todo", "priority:high" });
            Put(h, B, "claude",      "10.0.0.2", "added",   { "todo" });
            Put(h, B, "user",        "10.0.0.1", "done",    { "todo", "status:done" });
            h.OnDelete(B);
            Put(h, B, "user",        "10.0.0.1", "restored", { "todo", "status:done" });
            Put(h, C, "",            "",         "added",   { "status:unprocessed" });
            Put(h, C, "",            "",         "updated", { "journal" });

            ActivitySummary sum;
            h.Activity(0, INT64_MAX, sum);
            Expect(sum, "live");
            Check(!sum.mHours.empty() && sum.mnFirstAtUS > 0, "hours and the log's start are reported");

            std::vector<HistoryEntry> vDay;
            h.ListRange(0, INT64_MAX, vDay);
            Check(vDay.size() == 7 && vDay[0].mID == C, "a range lists coalesced rows, newest first");
        }
        {
            History h;
            Check(!h.Open(hc), "reopens across sealed segments");
            Check(h.Stats().mnSegments >= 2, "the tally really is spread over several files");
            ActivitySummary sum;
            h.Activity(0, INT64_MAX, sum);
            Expect(sum, "after a restart");

            std::vector<HistoryEntry> vDay;
            h.ListRange(0, INT64_MAX, vDay);
            Check(vDay.size() == 7, "a range older than memory is read back from the segments");
        }
    }

    void TestPlaces()
    {
        Section("places");
        const std::string sList = "# notes: 1,2\nHome: 47.61012,-122.34211 150 m\nWork: 47.62000,-122.35000\n"
                                  "Bad: 95,10\nlocation is not a place";
        const std::vector<PLACES::Place> v = PLACES::Parse(sList);
        Check(v.size() == 2 && v[0].msName == "Home" && v[1].mdRadiusM == 150.0,
              "the list parses, notes and bad lines skipped");
        Check(PLACES::Slug("Mom's Place!") == "mom-s-place" && PLACES::Slug("  ").empty(),
              "names slug the same way the page does");

        double dLat = 0.0, dLon = 0.0;
        Check(PLACES::LocationOf("milk\n\nlocation: 47.61050,-122.34200 (\xC2\xB1" "12 m)", dLat, dLon) &&
              std::fabs(dLat - 47.6105) < 1e-9, "the location line is read back");
        Check(!PLACES::LocationOf("location: 47.6,-122.3", dLat, dLon), "only the importer's last line counts");

        const PLACES::Place* pAt = PLACES::At(v, 47.61050, -122.34200);   // about 43 m from Home
        Check(pAt && pAt->msName == "Home", "a jot inside a circle is at that place");
        Check(!PLACES::At(v, 47.70, -122.34), "and one far away is at none");

        PLACES::Place moved;
        moved.msName = "home";
        moved.mdLat  = 47.5;
        moved.mdLon  = -122.2;
        const std::string sMoved = PLACES::WithPlace(sList, moved);
        const std::vector<PLACES::Place> v2 = PLACES::Parse(sMoved);
        Check(v2.size() == 2 && v2[0].mdLat == 47.5 && sMoved.rfind("# notes", 0) == 0,
              "saving a name again moves it and keeps the notes");
        PLACES::Place gym;
        gym.msName = "Gym";
        gym.mdLat  = 1.0;
        gym.mdLon  = 2.0;
        Check(PLACES::Parse(PLACES::WithPlace("", gym)).size() == 1, "a first place starts the list");
    }

    // What triage asks the service about a jot. The bug this pins: "remind me at 10:15pm to
    // check on the laptop" was short and unbracketed, so it was asked only for topics and never
    // became a todo.
    void TestTriageWants()
    {
        Section("triage wants");

        TriageFacts reminder;                 // short, no brackets
        reminder.bShort = true;
        TriageWants w = WantsFor(reminder);
        Check(w.bClassify && w.bDue && w.bPriority && w.bAudience,
              "a short unbracketed jot is asked what it is, when, how urgent and for whom");
        Check(!w.bSummary, "a short jot is its own summary");

        TriageFacts todo;                     // "[todo] call the dentist"
        todo.bBracketed = true;
        todo.bShort     = true;
        todo.bTodo      = true;
        w = WantsFor(todo);
        Check(!w.bClassify, "an explicit [todo] is not asked what kind it is");
        Check(w.bDue && w.bPriority && w.bAudience, "an explicit [todo] still gets due, priority, audience");

        todo.bHasPriority = true;
        todo.bHasDue      = true;
        todo.bHasAudience = true;
        w = WantsFor(todo);
        Check(!w.bPriority && !w.bDue && !w.bAudience, "an existing priority, due or for: is never re-asked");

        TriageFacts tagged;                   // "[loom] a note about the watcher"
        tagged.bBracketed = true;
        tagged.bShort     = true;
        w = WantsFor(tagged);
        Check(!w.bClassify && !w.bDue && !w.bPriority, "a bracketed non-todo is taken as the author wrote it");

        TriageFacts prose;                    // long, no brackets
        w = WantsFor(prose);
        Check(w.bSummary && w.bClassify && w.bDue, "long prose is summarized and classified");
        prose.bHasSummary = true;
        Check(!WantsFor(prose).bSummary, "an existing summary is never re-asked");

        TriageFacts topical;
        topical.bHasTopic = true;
        Check(!WantsFor(topical).bTopics && WantsFor(TriageFacts()).bTopics, "topics only when none yet");
    }
}


int main(int argc, char** argv)
{
    gsDir = (argc > 1) ? argv[1] : "persisttest-data";
    std::printf("persisttest - Loom phase 2   (scratch dir: %s)\n", gsDir.c_str());

    TestJournalReplay();
    TestTornFinalLine();
    TestReplayIdempotent();
    TestSnapshotCycle();
    TestLastChangeSurvivesRestart();
    TestNoPersistIsSilent();
    TestHistorySegments();
    TestHistoryActivity();
    TestPlaces();
    TestTriageWants();

    std::error_code ec;
    std::filesystem::remove_all(gsDir, ec);

    std::printf("\n%d checks, %d failed\n", gnChecks, gnFailed);
    return gnFailed == 0 ? 0 : 1;
}
