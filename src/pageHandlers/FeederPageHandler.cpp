// FeederPageHandler.cpp
#include "FeederPageHandler.h"

FeederPageHandler::FeederPageHandler(ContinuousServoController *servoController, WebSocketPageHandler *webSocketHandler)
    : _servoController(servoController), _webSocketHandler(webSocketHandler)
{
}
void FeederPageHandler::registerRoutes(AsyncWebServer &server)
{
    _server = &server;

    _server->on("/api/feeder/test", HTTP_GET, [this](AsyncWebServerRequest *request)
                { handlePostDispenseMeal(request); });
    _server->on("/api/feeder/meal", HTTP_POST, [this](AsyncWebServerRequest *request)
                { handlePostDispenseMeal(request); });
    _server->on("/api/feeder/snack", HTTP_POST, [this](AsyncWebServerRequest *request)
                { handlePostDispenseSnack(request); });
}

void FeederPageHandler::handlePostDispenseMeal(AsyncWebServerRequest *request)
{
    _servoController->runFor(32, 5000);
    request->send(200);
}

void FeederPageHandler::handlePostDispenseSnack(AsyncWebServerRequest *request)
{

    request->send(200);
}