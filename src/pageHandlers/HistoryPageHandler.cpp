#include "HistoryPageHandler.h"
#include "JsonHelpers.h"

using namespace json_api;

namespace {
const char *entryType(FeedEventType type) {
    switch (type) {
    case FeedEventType::Done: return "fed";
    case FeedEventType::Rejected: return "rejected";
    case FeedEventType::Missed: return "missed";
    case FeedEventType::UsageReset: return "usage_reset";
    default: return "other";
    }
}
} // namespace

void HistoryPageHandler::registerRoutes(AsyncWebServer &server) {
    _server = &server;
    _server->on("/api/history", HTTP_GET, [this](AsyncWebServerRequest *request) { handleGet(request); });
}

void HistoryPageHandler::handleGet(AsyncWebServerRequest *request) {
    size_t limit = FeedHistory::kCapacity;
    if (request->hasParam("limit")) {
        const long requested = request->getParam("limit")->value().toInt();
        if (requested <= 0) {
            sendError(request, 400, "limit must be a positive integer");
            return;
        }
        limit = static_cast<size_t>(requested);
    }

    JsonDocument doc;
    doc["capacity"] = FeedHistory::kCapacity;
    JsonArray entries = doc["entries"].to<JsonArray>();
    for (const FeedHistory::Entry &entry : _history->entries(limit)) {
        const FeedEvent &e = entry.event;
        JsonObject obj = entries.add<JsonObject>();
        obj["seq"] = entry.seq;
        obj["type"] = entryType(e.type);
        if (entry.epoch >= 0) {
            const time_t t = static_cast<time_t>(entry.epoch);
            struct tm local;
            localtime_r(&t, &local);
            char buf[24];
            strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &local);
            obj["time"] = buf;
        } else {
            obj["time"] = nullptr;
        }
        obj["uptimeMs"] = entry.uptimeMs;
        obj["source"] = toString(e.source);
        if (e.slotId != 0) obj["slotId"] = e.slotId;
        if (e.type == FeedEventType::Missed) {
            char time[6];
            snprintf(time, sizeof(time), "%02u:%02u", e.hour, e.minute);
            obj["slotTime"] = time;
        }
        obj["targetMs"] = e.targetMs;
        obj["dispensedMs"] = e.dispensedMs;
        if (!isnan(e.grams)) obj["grams"] = e.grams;
        obj["stoppedEarly"] = e.stoppedEarly;
        if (e.reason) obj["reason"] = e.reason;
    }
    sendJson(request, 200, doc);
}
