#pragma once
// Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.

#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

class History;

// Process-local observations. Jot changes come from History separately, so recording a
// heartbeat never edits a jot, changes its revision or triggers another agent.
class AgentFeed
{
public:
    AgentFeed();
    std::string Report(const std::string& sBody, const std::string& sOrigin, std::string& outResult);
    void Observe(const std::string& sTool, const std::string& sOrigin, int64_t nDurationUS,
                 int64_t nJotID, const std::string& sClient = {});
    std::string Snapshot(const History* pHistory, int64_t nTriageStart, uint64_t nAfter,
                         uint64_t nSince, int64_t nEpoch, const std::string& sHost = {}) const;

private:
    uint64_t Append(std::string sEvent);
    std::string ReplyName(uint64_t nSerial) const;
    const int64_t mnEpoch;
    mutable std::mutex mMutex;
    std::deque<std::string> mEvents;
    uint64_t mnSerial = 0;
};
