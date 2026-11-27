#include <Arduino.h>
#include <LittleFS.h>

#include "ApiHost.h"
#include "BluetoothProvisioningService.h"
#include "ConfigurationManager.h"
#include "NetworkConfigurationManager.h"
#include "ContinuousServoController.h"

#include "pageHandlers/ControlPageHandler.h"
#include "pageHandlers/FeederPageHandler.h"
#include "pageHandlers/StatusPageHandler.h"
#include "pageHandlers/WebSocketPageHandler.h"

ConfigurationManager config("network");
BluetoothProvisioningService *bleService = nullptr;
NetworkConfigurationManager *netConfig = nullptr;
ContinuousServoController servoController(13);
ApiHost apiHost(80);

WebSocketPageHandler webSocketHandler;
StatusPageHandler statusHandler;
ControlPageHandler controlHandler(&webSocketHandler);
FeederPageHandler feederHandler(&servoController, &webSocketHandler);

volatile bool deviceProvisioned = false;

void setup()
{
    Serial.begin(115200);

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
            apiHost.addHandler(&webSocketHandler);
            apiHost.addHandler(&statusHandler);
            apiHost.addHandler(&feederHandler);
            apiHost.addHandler(&controlHandler);
            apiHost.begin();
        }
        servoController.begin();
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
        servoController.update();
    }
    else
    {
        Serial.println("Network no initialized, waiting for BLE provisioning");
    }

    if (deviceProvisioned)
    {
        delay(500);
        ESP.restart();
    }
    delay(100);

    // if (false) {
    //     webSocketHandler.broadcast("{\"event\":\"sound_detected\"}");
    // }
}