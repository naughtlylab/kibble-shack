#include "FeedHistory.h"

#include "FeederService.h"

void FeedHistory::record(const FeedEvent &event) {
    const bool interesting = event.type == FeedEventType::Done || event.type == FeedEventType::Rejected ||
                             event.type == FeedEventType::Missed || event.type == FeedEventType::UsageReset;
    if (!interesting || event.source == FeedSource::Jog) {
        return;
    }

    // Read the clock before taking the lock: it may block.
    const time_t epoch = _clock.now();
    const uint64_t uptime = FeederService::nowMs();

    portENTER_CRITICAL(&_mux);
    Entry &entry = _entries[_next];
    entry.seq = ++_seq;
    entry.epoch = epoch;
    entry.uptimeMs = uptime;
    entry.event = event;
    _next = (_next + 1) % kCapacity;
    if (_count < kCapacity) {
        _count++;
    }
    portEXIT_CRITICAL(&_mux);
}

std::vector<FeedHistory::Entry> FeedHistory::entries(size_t limit) {
    // Reserve up front: push_back must not allocate inside the critical section.
    std::vector<Entry> result;
    result.reserve(min(limit, kCapacity));

    portENTER_CRITICAL(&_mux);
    const size_t n = min(limit, _count);
    for (size_t i = 0; i < n; ++i) {
        result.push_back(_entries[(_next + kCapacity - 1 - i) % kCapacity]);
    }
    portEXIT_CRITICAL(&_mux);
    return result;
}
