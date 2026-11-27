#include "SchedulePageHandler.h"
#include "JsonHelpers.h"

using namespace json_api;

namespace {
// Parses "HH:MM". Range checks are left to FeedScheduler.
bool parseTime(JsonVariant value, uint8_t &hour, uint8_t &minute) {
    if (!value.is<const char *>()) return false;
    const char *text = value.as<const char *>();
    unsigned h, m;
    char extra;
    if (strlen(text) != 5 || sscanf(text, "%2u:%2u%c", &h, &m, &extra) != 2) return false;
    hour = static_cast<uint8_t>(h);
    minute = static_cast<uint8_t>(m);
    return h <= 23 && m <= 59;
}

void writeSlot(JsonObject obj, const ScheduleSlot &slot) {
    char time[6];
    snprintf(time, sizeof(time), "%02u:%02u", slot.hour, slot.minute);
    obj["id"] = slot.id;
    obj["time"] = time;
    obj["grams"] = slot.grams;
    obj["enabled"] = slot.enabled;
    if (slot.lastRunDate != 0) {
        char date[11];
        snprintf(date, sizeof(date), "%04u-%02u-%02u", slot.lastRunDate / 10000, (slot.lastRunDate / 100) % 100,
                 slot.lastRunDate % 100);
        obj["lastRunDate"] = date;
    } else {
        obj["lastRunDate"] = nullptr;
    }
}

void sendSlot(AsyncWebServerRequest *request, int code, const ScheduleSlot &slot) {
    JsonDocument doc;
    writeSlot(doc.to<JsonObject>(), slot);
    sendJson(request, code, doc);
}
} // namespace

void SchedulePageHandler::registerRoutes(AsyncWebServer &server) {
    _server = &server;
    _server->on("/api/schedule", HTTP_GET, [this](AsyncWebServerRequest *request) { handleGet(request); });
    _server->on("/api/schedule", HTTP_DELETE, [this](AsyncWebServerRequest *request) { handleDelete(request); });
    addJsonRoute(server, "/api/schedule", HTTP_POST,
                 [this](AsyncWebServerRequest *request, JsonVariant &json) { handleCreate(request, json); });
    addJsonRoute(server, "/api/schedule", HTTP_PUT,
                 [this](AsyncWebServerRequest *request, JsonVariant &json) { handleUpdate(request, json); });
}

void SchedulePageHandler::handleGet(AsyncWebServerRequest *request) {
    JsonDocument doc;
    doc["clockSynced"] = _clock->isValid();
    JsonArray slots = doc["slots"].to<JsonArray>();
    for (const ScheduleSlot &slot : _scheduler->slots()) {
        writeSlot(slots.add<JsonObject>(), slot);
    }
    sendJson(request, 200, doc);
}

void SchedulePageHandler::handleCreate(AsyncWebServerRequest *request, JsonVariant &json) {
    JsonObject body = json.as<JsonObject>();
    uint8_t hour, minute;
    if (body.isNull() || !parseTime(body["time"], hour, minute) || !body["grams"].is<int>()) {
        sendError(request, 400, "expected {\"time\": \"HH:MM\", \"grams\": 1-500, \"enabled\": true}");
        return;
    }
    const int grams = body["grams"].as<int>();
    if (grams < 1 || grams > FeedScheduler::kMaxSlotGrams) {
        sendError(request, 400, "grams must be 1-500");
        return;
    }
    const bool enabled = body["enabled"].is<bool>() ? body["enabled"].as<bool>() : true;

    ScheduleSlot created;
    if (const char *error = _scheduler->addSlot(hour, minute, static_cast<uint16_t>(grams), enabled, created)) {
        sendError(request, 409, error);
        return;
    }
    sendSlot(request, 201, created);
}

void SchedulePageHandler::handleUpdate(AsyncWebServerRequest *request, JsonVariant &json) {
    JsonObject body = json.as<JsonObject>();
    if (body.isNull() || !body["id"].is<int>()) {
        sendError(request, 400, "expected {\"id\": N, ...fields to change}");
        return;
    }
    const int id = body["id"].as<int>();

    ScheduleSlot slot;
    bool found = false;
    for (const ScheduleSlot &existing : _scheduler->slots()) {
        if (existing.id == id) {
            slot = existing;
            found = true;
            break;
        }
    }
    if (!found) {
        sendError(request, 404, "slot not found");
        return;
    }

    if (!body["time"].isNull() && !parseTime(body["time"], slot.hour, slot.minute)) {
        sendError(request, 400, "time must be \"HH:MM\"");
        return;
    }
    if (!body["grams"].isNull()) {
        const int grams = body["grams"].is<int>() ? body["grams"].as<int>() : 0;
        if (grams < 1 || grams > FeedScheduler::kMaxSlotGrams) {
            sendError(request, 400, "grams must be 1-500");
            return;
        }
        slot.grams = static_cast<uint16_t>(grams);
    }
    if (!body["enabled"].isNull()) {
        if (!body["enabled"].is<bool>()) {
            sendError(request, 400, "enabled must be true or false");
            return;
        }
        slot.enabled = body["enabled"].as<bool>();
    }

    ScheduleSlot updated;
    if (const char *error = _scheduler->updateSlot(slot, updated)) {
        sendError(request, strcmp(error, "slot not found") == 0 ? 404 : 409, error);
        return;
    }
    sendSlot(request, 200, updated);
}

void SchedulePageHandler::handleDelete(AsyncWebServerRequest *request) {
    if (!request->hasParam("id")) {
        sendError(request, 400, "expected ?id=N");
        return;
    }
    const long id = request->getParam("id")->value().toInt();
    if (id <= 0 || id > 255 || !_scheduler->removeSlot(static_cast<uint8_t>(id))) {
        sendError(request, 404, "slot not found");
        return;
    }
    JsonDocument doc;
    doc["status"] = "deleted";
    sendJson(request, 200, doc);
}
