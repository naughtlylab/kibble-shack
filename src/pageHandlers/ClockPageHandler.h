#pragma once

#include "../BasePageHandler.h"
#include "../clock/ClockService.h"

//   GET  /api/clock   {"synced", "epoch", "localTime", "timeZone"}
//   POST /api/clock   {"timeZone": POSIX TZ string}
class ClockPageHandler : public BasePageHandler {
private:
    ClockService *_clock;

    void handleGet(AsyncWebServerRequest *request);
    void handlePost(AsyncWebServerRequest *request, JsonVariant &json);

public:
    explicit ClockPageHandler(ClockService *clock) : _clock(clock) {}
    void registerRoutes(AsyncWebServer &server) override;
};
