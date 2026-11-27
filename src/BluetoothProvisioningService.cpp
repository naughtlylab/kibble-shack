#include "BluetoothProvisioningService.h"

#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <WiFi.h>

#include "ConfigurationManager.h"
#include "Globals.h"

#define SERVICE_UUID "1710ccf7-8e1b-4e1d-9070-d359796f0a35"
#define CHARACTERISTIC_UUID "14c7022c-54a8-4259-8097-5ac2e5cc7bf4"
#define STATUS_UUID "a1b2c3d4-e5f6-4a5b-8c9d-0e1f2a3b4c5d"

namespace {
class CredentialsCallbacks : public BLECharacteristicCallbacks {
public:
    explicit CredentialsCallbacks(BluetoothProvisioningService &service) : _service(service) {}

    void onWrite(BLECharacteristic *characteristic) override {
        _service.onCredentials(characteristic->getValue());
    }

private:
    BluetoothProvisioningService &_service;
};
} // namespace

bool BluetoothProvisioningService::startProvisioning() {
    BLEDevice::init(BLE_ADVERTISING_DEVICE_NAME);
    BLEDevice::setMTU(512);
    BLEServer *server = BLEDevice::createServer();
    if (server == nullptr) {
        return false;
    }
    BLEService *service = server->createService(SERVICE_UUID);

    BLECharacteristic *credentials =
        service->createCharacteristic(CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_WRITE);
    credentials->setCallbacks(new CredentialsCallbacks(*this));

    _status = service->createCharacteristic(STATUS_UUID, BLECharacteristic::PROPERTY_NOTIFY);
    _status->addDescriptor(new BLE2902());

    service->start();

    BLEAdvertising *advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(SERVICE_UUID);
    advertising->setScanResponse(true);
    BLEDevice::startAdvertising();

    Serial.printf("[BLE] Advertising as \"%s\", waiting for Wi-Fi credentials\n", BLE_ADVERTISING_DEVICE_NAME);
    return true;
}

void BluetoothProvisioningService::onCredentials(const std::string &payload) {
    // BLE task: parse into fixed buffers and hand over; the loop task does the work.
    Credentials parsed{};
    bool valid = false;

    const size_t first = payload.find(";;;");
    const size_t second = first == std::string::npos ? std::string::npos : payload.find(";;;", first + 3);
    if (second != std::string::npos) {
        const std::string ssid = payload.substr(0, first);
        const std::string password = payload.substr(first + 3, second - (first + 3));
        const std::string hostname = payload.substr(second + 3);
        valid = !ssid.empty() && ssid.size() < sizeof(parsed.ssid) && password.size() < sizeof(parsed.password) &&
                hostname.size() < sizeof(parsed.hostname);
        if (valid) {
            strlcpy(parsed.ssid, ssid.c_str(), sizeof(parsed.ssid));
            strlcpy(parsed.password, password.c_str(), sizeof(parsed.password));
            strlcpy(parsed.hostname, hostname.c_str(), sizeof(parsed.hostname));
            valid = isValidHostname(parsed.hostname);
        }
    }

    portENTER_CRITICAL(&_mux);
    _pending = parsed;
    _hasPending = true;
    _pendingInvalid = !valid;
    portEXIT_CRITICAL(&_mux);
}

void BluetoothProvisioningService::loop() {
    if (_phase == Phase::Restarting) {
        if (millis() - _phaseStartMs >= kRestartDelayMs) {
            Serial.println("[BLE] Restarting with the new network settings");
            ESP.restart();
        }
        return;
    }

    Credentials pending;
    bool hasPending;
    bool invalid;
    portENTER_CRITICAL(&_mux);
    hasPending = _hasPending;
    invalid = _pendingInvalid;
    pending = _pending;
    _hasPending = false;
    portEXIT_CRITICAL(&_mux);

    if (hasPending) {
        if (invalid) {
            Serial.println("[BLE] Received invalid credentials payload");
            report("ERROR:INVALID");
        } else {
            startConnecting(pending); // also restarts an attempt already in progress
        }
    }

    if (_phase == Phase::Connecting) {
        checkConnection();
    }
}

void BluetoothProvisioningService::startConnecting(const Credentials &credentials) {
    _trying = credentials;
    Serial.printf("[BLE] Trying Wi-Fi \"%s\" as %s\n", _trying.ssid, _trying.hostname);

    WiFi.disconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(_trying.hostname);
    WiFi.begin(_trying.ssid, _trying.password);

    _phase = Phase::Connecting;
    _phaseStartMs = millis();
    report("CONNECTING");
}

void BluetoothProvisioningService::checkConnection() {
    const wl_status_t status = WiFi.status();

    if (status == WL_CONNECTED) {
        const String ip = WiFi.localIP().toString();
        Serial.printf("[BLE] Connected to \"%s\" with IP %s, saving\n", _trying.ssid, ip.c_str());

        ConfigurationManager config("network");
        config.begin();
        config.put("ssid", _trying.ssid);
        config.put("password", _trying.password);
        config.put("hostname", _trying.hostname);
        config.end();

        report("OK:" + ip);
        _phase = Phase::Restarting;
        _phaseStartMs = millis();
        return;
    }

    if (millis() - _phaseStartMs < kConnectTimeoutMs) {
        return;
    }

    const char *error = status == WL_NO_SSID_AVAIL ? "ERROR:NO_NETWORK" : "ERROR:FAILED";
    Serial.printf("[BLE] Couldn't join \"%s\" (status %d): %s\n", _trying.ssid, status, error);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    _phase = Phase::Waiting;
    report(error);
}

void BluetoothProvisioningService::report(const String &message) {
    if (_status == nullptr) {
        return;
    }
    _status->setValue(message.c_str());
    _status->notify();
}

bool BluetoothProvisioningService::isValidHostname(const char *hostname) {
    const size_t len = strlen(hostname);
    if (len == 0 || len > 32 || hostname[0] == '-' || hostname[len - 1] == '-') {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        const char c = hostname[i];
        if (!(islower(static_cast<unsigned char>(c)) || isdigit(static_cast<unsigned char>(c)) || c == '-')) {
            return false;
        }
    }
    return true;
}
