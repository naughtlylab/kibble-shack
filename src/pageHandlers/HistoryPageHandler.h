#pragma once

#include "../BasePageHandler.h"
#include "../feeder/FeedHistory.h"

//   GET /api/history?limit=N   newest first, since boot (RAM only)
// Entry: {"seq", "type": "fed"|"rejected"|"missed"|"usage_reset", "time": local ISO time | null,
//         "uptimeMs", "source", "slotId"?, "targetMs", "dispensedMs", "grams"?,
//         "stoppedEarly", "reason"?}
class HistoryPageHandler : public BasePageHandler {
private:
    FeedHistory *_history;

    void handleGet(AsyncWebServerRequest *request);

public:
    explicit HistoryPageHandler(FeedHistory *history) : _history(history) {}
    void registerRoutes(AsyncWebServer &server) override;
};
