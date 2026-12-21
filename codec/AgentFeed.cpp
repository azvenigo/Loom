// Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.
#include "core/AgentFeed.h"
#include "core/LoomTime.h"
#include "persist/History.h"
#include "vendor/json.hpp"

using json = nlohmann::json;

AgentFeed::AgentFeed() : mnEpoch(LOOMTIME::NowMicros()) {}

uint64_t AgentFeed::Append(std::string sEvent)
{
    std::lock_guard lock(mMutex);
    ++mnSerial;
    mEvents.push_back(std::move(sEvent));
    if (mEvents.size() > 1024)
        mEvents.pop_front();
    return mnSerial;
}

std::string AgentFeed::ReplyName(uint64_t nSerial) const
{
    return "agent-answer-" + std::to_string(mnEpoch) + "-" + std::to_string(nSerial);
}

std::string AgentFeed::Report(const std::string& sBody, const std::string& sOrigin, std::string& outResult)
{
    if (sBody.size() > 4096) return "signal too large";
    const json in = json::parse(sBody, nullptr, false);
    if (!in.is_object()) return "expected a signal object";
    json e = {{"origin", sOrigin}, {"at", LOOMTIME::NowMicros()}};
    for (const auto& [key, value] : in.items())
    {
        if (key == "id")
        {
            if (!value.is_number_integer() || value <= 0 || value > 9007199254740991LL)
                return "invalid jot id";
        }
        else
        {
            if (key != "kind" && key != "agent" && key != "device" && key != "task"
                && key != "summary" && key != "to" && key != "project" && key != "to_device")
                return "unknown signal field";
            if (!value.is_string()) return "expected a string";
            const auto& s = value.get_ref<const std::string&>();
            if (s.find_first_not_of(" \r\n\t") == std::string::npos || s.size() > (key == "summary" ? 320u : 80u))
                return "empty or oversized signal field";
        }
        e[key] = value;
    }
    if (!e.contains("agent") || !e.contains("task")) return "agent and task are required";
    const auto kind = e.value("kind", "");
    if (kind != "start" && kind != "pulse" && kind != "finish" && kind != "fail"
        && kind != "message" && kind != "handoff" && kind != "question" && kind != "answered")
        return "unknown signal kind";
    if (kind == "message" && !e.contains("to")) return "message needs a recipient";
    if (kind == "handoff" && (!e.contains("to_device") || !e.contains("to")))
        return "handoff needs to and to_device";
    const auto serial = Append(e.dump());
    json result = {{"ok", true}};
    if (kind == "question") result["reply_name"] = ReplyName(serial);
    outResult = result.dump();
    return {};
}

namespace
{
    // The product name a client declares in its User-Agent ("some-agent/1.2 (cli)" is "some-agent").
    // An HTTP library's default says nothing about who is using it, so it counts as undeclared.
    std::string ClientName(const std::string& sUserAgent)
    {
        const std::string s = sUserAgent.substr(0, sUserAgent.find_first_of("/ ("));
        if (s.empty() || s.size() > 40)
            return {};
        std::string sLower;
        for (const char c : s)
        {
            const bool bAlpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            if (!bAlpha && !(c >= '0' && c <= '9') && c != '-' && c != '_' && c != '.')
                return {};
            sLower.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c);
        }
        for (const char* p : { "mozilla", "node", "node-fetch", "undici", "axios", "bun", "deno", "curl", "wget",
                               "reqwest", "go-http-client", "okhttp", "java", "python-httpx", "python-requests",
                               "python-urllib", "python", "aiohttp" })
            if (sLower == p)
                return {};
        return s;
    }
}

void AgentFeed::Observe(const std::string& sTool, const std::string& sOrigin, int64_t nDurationUS,
                        int64_t nJotID, const std::string& sClient)
{
    // A read has no declared editor, only the name its client sends with the request. Never infer an
    // identity from the last writer on that IP, or keep query text, arguments, credentials or tool
    // output.
    const auto sName = ClientName(sClient);
    json e = {{"kind", "read"}, {"agent", sName.empty() ? "MCP client" : sName}, {"origin", sOrigin},
              {"at", LOOMTIME::NowMicros()}, {"summary", sTool}, {"duration_us", nDurationUS}};
    if (nJotID > 0) e["id"] = nJotID;
    Append(e.dump());
}

std::string AgentFeed::Snapshot(const History* pHistory, int64_t nTriageStart, uint64_t nAfter,
                                uint64_t nSince, int64_t nEpoch, const std::string& sHost) const
{
    if (nEpoch != mnEpoch) nAfter = nSince = 0;
    std::deque<std::string> events;
    uint64_t serial;
    {
        std::lock_guard lock(mMutex);
        serial = mnSerial;
        for (auto it = mEvents.rbegin(); it != mEvents.rend() && serial - events.size() > nSince; ++it)
            events.push_back(*it);
    }
    json out = {{"epoch", mnEpoch}, {"serial", serial}, {"history", pHistory && pHistory->Stats().mbEnabled},
                {"host", sHost}, {"triage_start", nTriageStart}, {"events", json::array()}};
    for (const auto& s : events)
    {
        auto e = json::parse(s);
        if (e["kind"] == "question") e["reply_name"] = ReplyName(serial);
        e["serial"] = serial--;
        out["events"].push_back(std::move(e));
    }
    if (pHistory)
    {
        for (const auto& w : pHistory->AgentWrites(nAfter))
            out["events"].push_back({{"seq", w.mnSeq}, {"at", w.mnAtUS}, {"id", w.mID},
                {"agent", w.msEditor}, {"origin", w.msOrigin}, {"kind", w.msKind},
                {"summary", w.msCaption}, {"topic", w.msTopic}, {"project",w.msProject}});
    }
    out["now"] = LOOMTIME::NowMicros();
    return out.dump(-1, ' ', false, json::error_handler_t::replace);
}
