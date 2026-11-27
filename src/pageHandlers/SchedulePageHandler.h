#pragma once

#include "../BasePageHandler.h"
#include "../feeder/FeedScheduler.h"

//   GET    /api/schedule          {"clockSynced", "slots": [slot...]}
//   POST   /api/schedule          {"time": "HH:MM", "grams": 1-500, "enabled": true}  -> 201 slot
//   PUT    /api/schedule          {"id", and any of "time", "grams", "enabled"}       -> 200 slot
//   DELETE /api/schedule?id=N                                                         -> 200
// A slot is {"id", "time", "grams", "enabled", "lastRunDate": "YYYY-MM-DD" | null}.
class SchedulePageHandler : public BasePageHandler {
private:
    FeedScheduler *_scheduler;
    ClockService *_clock;

    void handleGet(AsyncWebServerRequest *request);
    void handleCreate(AsyncWebServerRequest *request, JsonVariant &json);
    void handleUpdate(AsyncWebServerRequest *request, JsonVariant &json);
    void handleDelete(AsyncWebServerRequest *request);

public:
    SchedulePageHandler(FeedScheduler *scheduler, ClockService *clock) : _scheduler(scheduler), _clock(clock) {}
    void registerRoutes(AsyncWebServer &server) override;
};
