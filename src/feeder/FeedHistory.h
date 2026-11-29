#pragma once

#include <Arduino.h>
#include <vector>

#include "../clock/ClockService.h"
#include "FeedEvent.h"

// What happened to each feed since boot: completed, rejected and missed feeds, and usage resets.
// RAM only (lost on reboot), to keep flash writes down. Jogs aren't recorded.
class FeedHistory {
public:
    static constexpr size_t kCapacity = 64;

    struct Entry {
        uint32_t seq;      // increases by one per entry since boot
        int64_t epoch;     // wall-clock seconds, -1 if the clock wasn't synced
        uint64_t uptimeMs;
        FeedEvent event;
    };

    explicit FeedHistory(ClockService &clock) : _clock(clock) {}

    // Records Done, Rejected, Missed and UsageReset events; ignores the rest. Call from the loop task.
    void record(const FeedEvent &event);

    // Newest first, at most `limit` entries. Safe from any task.
    std::vector<Entry> entries(size_t limit = kCapacity);

private:
    ClockService &_clock;
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    Entry _entries[kCapacity];
    size_t _count = 0;
    size_t _next = 0; // where the next entry goes
    uint32_t _seq = 0;
};
