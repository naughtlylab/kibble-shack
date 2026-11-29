#include "FeedEvent.h"

#include <ArduinoJson.h>

const char *toString(FeedEventType type) {
    switch (type) {
    case FeedEventType::Started: return "feed_started";
    case FeedEventType::Done: return "feed_done";
    case FeedEventType::Rejected: return "feed_rejected";
    case FeedEventType::Missed: return "feed_missed";
    case FeedEventType::SettingsUpdated: return "settings_updated";
    case FeedEventType::UsageReset: return "usage_reset";
    }
    return "unknown";
}

String toJson(const FeedEvent &e) {
    JsonDocument doc;
    doc["event"] = toString(e.type);

    switch (e.type) {
    case FeedEventType::Started:
        doc["source"] = toString(e.source);
        doc["targetMs"] = e.targetMs;
        break;
    case FeedEventType::Done:
        doc["source"] = toString(e.source);
        doc["dispensedMs"] = e.dispensedMs;
        doc["targetMs"] = e.targetMs;
        if (!isnan(e.grams)) doc["dispensedGrams"] = e.grams;
        doc["stoppedEarly"] = e.stoppedEarly;
        break;
    case FeedEventType::Rejected:
        doc["source"] = toString(e.source);
        doc["reason"] = e.reason;
        break;
    case FeedEventType::Missed: {
        char time[6];
        snprintf(time, sizeof(time), "%02u:%02u", e.hour, e.minute);
        doc["time"] = time;
        doc["grams"] = e.grams;
        doc["reason"] = e.reason;
        break;
    }
    case FeedEventType::SettingsUpdated:
        break;
    case FeedEventType::UsageReset:
        doc["clearedMs"] = e.dispensedMs;
        if (!isnan(e.grams)) doc["clearedGrams"] = e.grams;
        break;
    }
    if (e.slotId != 0) doc["slotId"] = e.slotId;

    String out;
    serializeJson(doc, out);
    return out;
}
