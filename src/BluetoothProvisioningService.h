#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h> // Required for BLE Notifications

#include "ConfigurationManager.h"


extern volatile bool deviceProvisioned;

class BluetoothCharacteristicCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      ConfigurationManager config("network");
      std::string value = pCharacteristic->getValue();
      
      if (value.length() > 0) {
        size_t firstDelim = value.find(";;;");
        
        if (firstDelim != std::string::npos) {
          size_t secondDelim = value.find(";;;", firstDelim + 3);
          
          if (secondDelim != std::string::npos) {
            std::string ssid = value.substr(0, firstDelim);
            std::string password = value.substr(firstDelim + 3, secondDelim - (firstDelim + 3));
            std::string hostname = value.substr(secondDelim + 3);
          
            config.begin();
            config.put("ssid", ssid.c_str());
            config.put("password", password.c_str());
            config.put("hostname", hostname.c_str());
            config.end();

            Serial.println("\n[SYSTEM] Device Wifi Provisioned using BLE");
            deviceProvisioned = true;
          } else {
            Serial.println("\n[BLE] Error: Payload missing second delimiter");
          }
        }
      }
    }
};


class BluetoothProvisioningService {
private:
public:
    BluetoothProvisioningService();
    bool startProvisioning();
};
