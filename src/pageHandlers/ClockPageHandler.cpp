#include "ClockPageHandler.h"
#include "JsonHelpers.h"

using namespace json_api;

void ClockPageHandler::registerRoutes(AsyncWebServer &server) {
    _server = &server;
    _server->on("/api/clock", HTTP_GET, [this](AsyncWebServerRequest *request) { handleGet(request); });
    addJsonRoute(server, "/api/clock", HTTP_POST,
                 [this](AsyncWebServerRequest *request, JsonVariant &json) { handlePost(request, json); });
}

void ClockPageHandler::handleGet(AsyncWebServerRequest *request) {
    JsonDocument doc;
    struct tm local;
    const bool synced = _clock->localTime(local);
    doc["synced"] = synced;
    if (synced) {
        char buf[24];
        strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &local);
        doc["epoch"] = static_cast<int64_t>(_clock->now());
        doc["localTime"] = buf;
    } else {
        doc["epoch"] = nullptr;
        doc["localTime"] = nullptr;
    }
    doc["timeZone"] = _clock->timeZone();
    sendJson(request, 200, doc);
}

void ClockPageHandler::handlePost(AsyncWebServerRequest *request, JsonVariant &json) {
    JsonObject body = json.as<JsonObject>();
    if (body.isNull() || !body["timeZone"].is<const char *>()) {
        sendError(request, 400, "expected {\"timeZone\": \"CET-1CEST,M3.5.0,M10.5.0/3\"}");
        return;
    }
    const String tz = body["timeZone"].as<const char *>();
    if (const char *error = _clock->requestTimeZone(tz)) {
        sendError(request, 400, error);
        return;
    }
    JsonDocument doc;
    doc["status"] = "accepted";
    doc["timeZone"] = tz;
    sendJson(request, 202, doc);
}
