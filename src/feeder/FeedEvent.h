#pragma once

#include <Arduino.h>

#include "FeederService.h"

// Something the feeder did, emitted by FeederService and FeedScheduler.
// main.cpp sends each one to the WebSocket (as JSON) and to FeedHistory.
enum class FeedEventType : uint8_t {
    Started,         // "feed_started"
    Done,            // "feed_done"
    Rejected,        // "feed_rejected": the loop refused a queued feed
    Missed,          // "feed_missed": a schedule slot was skipped
    SettingsUpdated, // "settings_updated"
    UsageReset,      // "usage_reset": the rolling 24 h usage was cleared
};

struct FeedEvent {
    explicit FeedEvent(FeedEventType type = FeedEventType::Started) : type(type) {}

    FeedEventType type;
    FeedSource source = FeedSource::Manual;
    uint8_t slotId = 0;      // schedule slot, 0 if not scheduled
    uint8_t hour = 0;        // slot time, for Missed
    uint8_t minute = 0;
    uint32_t targetMs = 0;
    uint32_t dispensedMs = 0; // for UsageReset: the usage that was cleared
    float grams = NAN;       // dispensed (Done) or planned (Missed) grams; NAN if unknown
    bool stoppedEarly = false;
    const char *reason = nullptr; // static string, for Rejected and Missed
};

const char *toString(FeedEventType type);
String toJson(const FeedEvent &event);
