// FeederPageHandler.h
#pragma once

#include <ArduinoJson.h>

#include "../BasePageHandler.h"
#include "../clock/ClockService.h"
#include "../feeder/FeedScheduler.h"
#include "../feeder/FeederService.h"

// HTTP API for the feeder. Handlers run on the async_tcp task, so they only
// validate input, hand a request to FeederService and reply right away.
//
//   GET  /api/feeder/status    state, usage, clock, next meal, calibration and settings
//   POST /api/feeder/meal      dispense mealGrams
//   POST /api/feeder/snack     dispense snackGrams
//   POST /api/feeder/dispense  {"grams": >0}
//   POST /api/feeder/stop      stop immediately
//   POST /api/feeder/usage/reset  clear the rolling 24 h usage (409 busy while feeding)
//   POST /api/feeder/jog       {"speed": -100..100, "durationMs": 1..3000}
//   POST /api/feeder/settings  partial FeederSettings as JSON
//   POST /api/feeder/calibration/run     {"durationMs": >=3000} (optional, default 10000)
//   POST /api/feeder/calibration/result  {"grams": weight of the last calibration run}
class FeederPageHandler : public BasePageHandler {
private:
    FeederService *_feeder;
    FeedScheduler *_scheduler;
    ClockService *_clock;

    void handleGetStatus(AsyncWebServerRequest *request);
    void handleFeedResult(AsyncWebServerRequest *request, FeedResult result);
    void handlePostJog(AsyncWebServerRequest *request, JsonVariant &json);
    void handlePostSettings(AsyncWebServerRequest *request, JsonVariant &json);
    void handlePostDispense(AsyncWebServerRequest *request, JsonVariant &json);
    void handlePostCalibrationRun(AsyncWebServerRequest *request, JsonVariant &json);
    void handlePostCalibrationResult(AsyncWebServerRequest *request, JsonVariant &json);
    void addJsonRoute(const char *uri, void (FeederPageHandler::*fn)(AsyncWebServerRequest *, JsonVariant &));

public:
    FeederPageHandler(FeederService *feeder, FeedScheduler *scheduler, ClockService *clock);
    void registerRoutes(AsyncWebServer &server) override;
};
