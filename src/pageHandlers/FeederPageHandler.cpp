// FeederPageHandler.cpp
#include <ArduinoJson.h>
#include <AsyncJson.h>

#include <type_traits>

#include "FeederPageHandler.h"

namespace {
void sendJson(AsyncWebServerRequest *request, int code, JsonDocument &doc) {
    String body;
    serializeJson(doc, body);
    request->send(code, "application/json", body);
}

void sendError(AsyncWebServerRequest *request, int code, const char *error) {
    JsonDocument doc;
    doc["status"] = "error";
    doc["error"] = error;
    sendJson(request, code, doc);
}

void writeSettings(JsonObject obj, const FeederSettings &s) {
    obj["stopPulseUs"] = s.stopPulseUs;
    obj["feedSpeed"] = s.feedSpeed;
    obj["pulseForwardMs"] = s.pulseForwardMs;
    obj["pulseReverseMs"] = s.pulseReverseMs;
    obj["gramsPerSecond"] = s.gramsPerSecond;
    obj["mealGrams"] = s.mealGrams;
    obj["snackGrams"] = s.snackGrams;
    obj["maxRunMs"] = s.maxRunMs;
    obj["dailyMaxMs"] = s.dailyMaxMs;
    obj["minIntervalMs"] = s.minIntervalMs;
}

// Copies a field from JSON if present. Returns false if present but not an integer.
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

bool readFloat(JsonObject obj, const char *key, float &target) {
    JsonVariant value = obj[key];
    if (value.isNull()) return true;
    if (!value.is<float>()) return false;
    target = value.as<float>();
    return true;
}

// Reads a positive number field. Returns false if missing or not a positive number.
bool readPositive(JsonObject obj, const char *key, float &target) {
    JsonVariant value = obj[key];
    if (!value.is<float>() || !(value.as<float>() > 0.0f)) return false;
    target = value.as<float>();
    return true;
}
} // namespace

FeederPageHandler::FeederPageHandler(FeederService *feeder) : _feeder(feeder) {}

void FeederPageHandler::registerRoutes(AsyncWebServer &server) {
    _server = &server;

    _server->on("/api/feeder/status", HTTP_GET,
                [this](AsyncWebServerRequest *request) { handleGetStatus(request); });
    _server->on("/api/feeder/meal", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleFeedResult(request, _feeder->requestMeal());
    });
    _server->on("/api/feeder/snack", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleFeedResult(request, _feeder->requestSnack());
    });
    _server->on("/api/feeder/stop", HTTP_POST, [this](AsyncWebServerRequest *request) {
        _feeder->requestStop();
        JsonDocument doc;
        doc["status"] = "accepted";
        sendJson(request, 202, doc);
    });

    addJsonRoute("/api/feeder/dispense", &FeederPageHandler::handlePostDispense);
    addJsonRoute("/api/feeder/jog", &FeederPageHandler::handlePostJog);
    addJsonRoute("/api/feeder/settings", &FeederPageHandler::handlePostSettings);
    addJsonRoute("/api/feeder/calibration/run", &FeederPageHandler::handlePostCalibrationRun);
    addJsonRoute("/api/feeder/calibration/result", &FeederPageHandler::handlePostCalibrationResult);
}

void FeederPageHandler::addJsonRoute(const char *uri,
                                     void (FeederPageHandler::*fn)(AsyncWebServerRequest *, JsonVariant &)) {
    auto *handler = new AsyncCallbackJsonWebHandler(
        uri, [this, fn](AsyncWebServerRequest *request, JsonVariant &json) { (this->*fn)(request, json); });
    handler->setMethod(HTTP_POST);
    _server->addHandler(handler);
}

void FeederPageHandler::handleGetStatus(AsyncWebServerRequest *request) {
    const FeederStatus status = _feeder->status();
    const FeederSettings settings = _feeder->settings();

    JsonDocument doc;
    doc["state"] = toString(status.state);
    doc["source"] = toString(status.source);
    doc["targetMs"] = status.targetMs;
    doc["dispensedMs"] = status.dispensedMs;
    doc["last24hMs"] = status.last24hMs;
    if (settings.calibrated()) {
        doc["dispensedGrams"] = settings.msToGrams(status.dispensedMs);
        doc["last24hGrams"] = settings.msToGrams(status.last24hMs);
    }
    doc["feedsSinceBoot"] = status.feedsSinceBoot;
    if (status.lastFeedEndedMs >= 0) {
        doc["msSinceLastFeed"] = static_cast<uint32_t>(FeederService::nowMs() - static_cast<uint64_t>(status.lastFeedEndedMs));
    } else {
        doc["msSinceLastFeed"] = nullptr;
    }
    JsonObject calibration = doc["calibration"].to<JsonObject>();
    calibration["calibrated"] = settings.calibrated();
    calibration["gramsPerSecond"] = settings.gramsPerSecond;
    calibration["lastRunMs"] = status.calibrationRunMs;
    writeSettings(doc["settings"].to<JsonObject>(), settings);
    sendJson(request, 200, doc);
}

void FeederPageHandler::handleFeedResult(AsyncWebServerRequest *request, FeedResult result) {
    int code;
    switch (result) {
    case FeedResult::Accepted: code = 202; break;
    case FeedResult::InvalidRequest:
    case FeedResult::ExceedsMaxRun: code = 400; break;
    case FeedResult::NotCalibrated:
    case FeedResult::DailyLimit:
    case FeedResult::TooSoon:
    case FeedResult::Busy: code = 409; break;
    case FeedResult::QueueFull:
    default: code = 503; break;
    }

    if (result == FeedResult::Accepted) {
        JsonDocument doc;
        doc["status"] = "accepted";
        sendJson(request, code, doc);
    } else {
        sendError(request, code, toString(result));
    }
}

void FeederPageHandler::handlePostJog(AsyncWebServerRequest *request, JsonVariant &json) {
    JsonObject body = json.as<JsonObject>();
    if (body.isNull() || !body["speed"].is<int>() || !body["durationMs"].is<long>() ||
        body["durationMs"].as<long>() <= 0) {
        sendError(request, 400, "expected {\"speed\": -100..100, \"durationMs\": >0}");
        return;
    }
    handleFeedResult(request, _feeder->requestJog(body["speed"].as<int>(),
                                                  static_cast<uint32_t>(body["durationMs"].as<long>())));
}

void FeederPageHandler::handlePostSettings(AsyncWebServerRequest *request, JsonVariant &json) {
    JsonObject body = json.as<JsonObject>();
    if (body.isNull()) {
        sendError(request, 400, "expected a JSON object");
        return;
    }

    FeederSettings s = _feeder->settings();
    const bool ok = readField(body, "stopPulseUs", s.stopPulseUs) &&
                    readField(body, "feedSpeed", s.feedSpeed) &&
                    readField(body, "pulseForwardMs", s.pulseForwardMs) &&
                    readField(body, "pulseReverseMs", s.pulseReverseMs) &&
                    readFloat(body, "gramsPerSecond", s.gramsPerSecond) &&
                    readField(body, "mealGrams", s.mealGrams) &&
                    readField(body, "snackGrams", s.snackGrams) &&
                    readField(body, "maxRunMs", s.maxRunMs) &&
                    readField(body, "dailyMaxMs", s.dailyMaxMs) &&
                    readField(body, "minIntervalMs", s.minIntervalMs);
    if (!ok) {
        sendError(request, 400, "settings must be non-negative numbers (integers except gramsPerSecond)");
        return;
    }

    if (const char *error = _feeder->requestSettingsUpdate(s)) {
        sendError(request, 400, error);
        return;
    }

    JsonDocument doc;
    doc["status"] = "accepted";
    writeSettings(doc["settings"].to<JsonObject>(), s);
    sendJson(request, 202, doc);
}

void FeederPageHandler::handlePostDispense(AsyncWebServerRequest *request, JsonVariant &json) {
    float grams;
    JsonObject body = json.as<JsonObject>();
    if (body.isNull() || !readPositive(body, "grams", grams)) {
        sendError(request, 400, "expected {\"grams\": >0}");
        return;
    }
    handleFeedResult(request, _feeder->requestGrams(grams, FeedSource::Manual));
}

void FeederPageHandler::handlePostCalibrationRun(AsyncWebServerRequest *request, JsonVariant &json) {
    uint32_t durationMs = FeederService::kDefaultCalibrationRunMs;
    JsonObject body = json.as<JsonObject>();
    if (!body.isNull() && !readField(body, "durationMs", durationMs)) {
        sendError(request, 400, "durationMs must be a positive integer");
        return;
    }
    if (durationMs < FeederService::kMinCalibrationRunMs) {
        sendError(request, 400, "durationMs must be at least 3000");
        return;
    }
    handleFeedResult(request, _feeder->requestCalibrationRun(durationMs));
}

void FeederPageHandler::handlePostCalibrationResult(AsyncWebServerRequest *request, JsonVariant &json) {
    float grams;
    JsonObject body = json.as<JsonObject>();
    if (body.isNull() || !readPositive(body, "grams", grams)) {
        sendError(request, 400, "expected {\"grams\": weight of the last calibration run}");
        return;
    }
    if (const char *error = _feeder->requestCalibration(grams)) {
        sendError(request, 409, error);
        return;
    }

    const FeederStatus status = _feeder->status();
    JsonDocument doc;
    doc["status"] = "accepted";
    doc["gramsPerSecond"] = grams * 1000.0f / status.calibrationRunMs;
    sendJson(request, 202, doc);
}
