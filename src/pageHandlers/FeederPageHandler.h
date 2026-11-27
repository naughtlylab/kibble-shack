// FeederPageHandler.h
#pragma once

#include "../BasePageHandler.h"
#include "ContinuousServoController.h"
#include "WebSocketPageHandler.h"

class FeederPageHandler : public BasePageHandler {
private:
    ContinuousServoController* _servoController;
    WebSocketPageHandler* _webSocketHandler;

    /// void handle<name>(AsyncWebServerRequest *request);
    void handlePostDispenseSnack(AsyncWebServerRequest *request);
    void handlePostDispenseMeal(AsyncWebServerRequest *request);


public:
    explicit FeederPageHandler(ContinuousServoController* servoController, WebSocketPageHandler* webSocketHandler);
    void registerRoutes(AsyncWebServer& server) override;
};