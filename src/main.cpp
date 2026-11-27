#include <Arduino.h>
#include <LittleFS.h>

#include "ApiHost.h"
#include "BluetoothProvisioningService.h"
#include "ConfigurationManager.h"
#include "NetworkConfigurationManager.h"
#include "clock/ClockService.h"
#include "feeder/FeedEvent.h"
#include "feeder/FeedHistory.h"
#include "feeder/FeedScheduler.h"
#include "feeder/FeederService.h"
#include "hardware/ContinuousServoController.h"
#include "hardware/Pins.h"

#include "pageHandlers/ClockPageHandler.h"
#include "pageHandlers/ControlPageHandler.h"
#include "pageHandlers/FeederPageHandler.h"
#include "pageHandlers/HistoryPageHandler.h"
#include "pageHandlers/SchedulePageHandler.h"
#include "pageHandlers/StatusPageHandler.h"
#include "pageHandlers/WebSocketPageHandler.h"

ConfigurationManager config("network");
BluetoothProvisioningService *bleService = nullptr;
NetworkConfigurationManager *netConfig = nullptr;
ContinuousServoController servoController(Pins::kServo);
ClockService deviceClock;
FeederService feeder(servoController, deviceClock);
FeedScheduler scheduler(feeder, deviceClock);
FeedHistory history(deviceClock);
ApiHost apiHost(80);

WebSocketPageHandler webSocketHandler;
StatusPageHandler statusHandler;
ControlPageHandler controlHandler(&webSocketHandler);
FeederPageHandler feederHandler(&feeder, &scheduler, &deviceClock);
HistoryPageHandler historyHandler(&history);
ClockPageHandler clockHandler(&deviceClock);
SchedulePageHandler scheduleHandler(&scheduler, &deviceClock);

volatile bool deviceProvisioned = false;

void setup()
{
    Serial.begin(115200);

    // Motor off before anything else, so a reset mid-dispense never leaves it running.
    feeder.begin();
    deviceClock.begin();
    scheduler.begin();

    // Every feeder event goes to the history and to WebSocket clients.
    auto onFeedEvent = [](const FeedEvent &event) {
        history.record(event);
        webSocketHandler.broadcast(toJson(event));
    };
    feeder.onEvent(onFeedEvent);
    scheduler.onEvent(onFeedEvent);

    if (!LittleFS.begin(true))
    {
        Serial.println("An error occurred while mounting LittleFS");
        return;
    }

    config.begin();

    if (config.hasKeys({"hostname", "ssid", "password"}))
    {
        const std::string hostname = config.get("hostname", "catfeeder");
        const std::string ssid = config.get("ssid", "");
        const std::string password = config.get("password", "");

        netConfig = new NetworkConfigurationManager(hostname.c_str(), ssid.c_str(), password.c_str());

        if (netConfig->begin())
        {
            deviceClock.startSync();
            apiHost.addHandler(&webSocketHandler);
            apiHost.addHandler(&statusHandler);
            apiHost.addHandler(&feederHandler);
            apiHost.addHandler(&scheduleHandler);
            apiHost.addHandler(&clockHandler);
            apiHost.addHandler(&historyHandler);
            apiHost.addHandler(&controlHandler);
            apiHost.begin();
        }
    }
    else
    {

        bleService = new BluetoothProvisioningService();
        if (!bleService->startProvisioning())
        {
            Serial.println("[EROR] Failed to start advertising");
        }
    }

    config.end();
}

void loop()
{
    if (netConfig != nullptr)
    {
        netConfig->loop();
        apiHost.handle();
    }
    else
    {
        static bool loggedWaiting = false;
        if (!loggedWaiting)
        {
            Serial.println("[SYSTEM] Network not initialized, waiting for BLE provisioning");
            loggedWaiting = true;
        }
    }

    deviceClock.loop();
    scheduler.loop();
    feeder.loop();

    if (deviceProvisioned)
    {
        delay(500);
        ESP.restart();
    }
    // Short tick so feed pulses stay accurate; never block longer here.
    delay(10);

    // if (false) {
    //     webSocketHandler.broadcast("{\"event\":\"sound_detected\"}");
    // }
}