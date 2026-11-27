#pragma once

#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <type_traits>

#include "../Networking.h"

// Small helpers shared by the JSON API handlers.
namespace json_api {

inline void sendJson(AsyncWebServerRequest *request, int code, JsonDocument &doc) {
    String body;
    serializeJson(doc, body);
    request->send(code, "application/json", body);
}

inline void sendError(AsyncWebServerRequest *request, int code, const char *error) {
    JsonDocument doc;
    doc["status"] = "error";
    doc["error"] = error;
    sendJson(request, code, doc);
}

// Registers a handler that receives the parsed JSON body. Requests need
// Content-Type: application/json and a body, or the server answers 400.
inline void addJsonRoute(AsyncWebServer &server, const char *uri, WebRequestMethodComposite method,
                         ArJsonRequestHandlerFunction fn) {
    auto *handler = new AsyncCallbackJsonWebHandler(uri, std::move(fn));
    handler->setMethod(method);
    server.addHandler(handler);
}

// Copies an integer field if present. Returns false if present but not a valid integer for T.
template <typename T>
bool readField(JsonObject obj, const char *key, T &target) {
    JsonVariant value = obj[key];
    if (value.isNull()) return true;
    if (!value.is<long>()) return false;
    const long v = value.as<long>();
    if (std::is_unsigned<T>::value && v < 0) return false;
    target = static_cast<T>(v);
    return true;
}

// Copies a number field if present. Returns false if present but not a number.
inline bool readFloat(JsonObject obj, const char *key, float &target) {
    JsonVariant value = obj[key];
    if (value.isNull()) return true;
    if (!value.is<float>()) return false;
    target = value.as<float>();
    return true;
}

// Reads a required positive number field. Returns false if missing or not positive.
inline bool readPositive(JsonObject obj, const char *key, float &target) {
    JsonVariant value = obj[key];
    if (!value.is<float>() || !(value.as<float>() > 0.0f)) return false;
    target = value.as<float>();
    return true;
}

} // namespace json_api
