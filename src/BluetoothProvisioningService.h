#pragma once

#include <Arduino.h>
#include <BLECharacteristic.h>

// First-time Wi-Fi setup over Bluetooth LE, used when NVS has no network credentials.
//
// The provisioning page (pages/, hosted on GitHub Pages) writes
// "ssid;;;password;;;hostname" to the credentials characteristic. The device then
// tries those credentials while Bluetooth stays up, and reports progress on the
// status characteristic (notify):
//
//   "CONNECTING"           credentials received, joining the network
//   "OK:<ip>"              connected; credentials saved, restarting in 2 s
//   "ERROR:INVALID"        malformed payload or invalid SSID/hostname
//   "ERROR:NO_NETWORK"     the network wasn't found
//   "ERROR:FAILED"         couldn't connect (usually a wrong password)
//
// Credentials are saved only after a successful connection, so a typo can simply be retried.
class BluetoothProvisioningService {
public:
    static constexpr uint32_t kConnectTimeoutMs = 20000;
    static constexpr uint32_t kRestartDelayMs = 2000; // lets the final notification reach the page

    bool startProvisioning();
    // Joins Wi-Fi with received credentials and reports the result. Loop task only.
    void loop();

    // Called from the BLE task with the written payload; only parses and stores it.
    void onCredentials(const std::string &payload);

    // mDNS-safe: 1-32 characters, lowercase letters, digits and hyphens, not starting/ending with a hyphen.
    static bool isValidHostname(const char *hostname);

private:
    enum class Phase : uint8_t { Waiting, Connecting, Restarting };

    struct Credentials {
        char ssid[33];
        char password[64];
        char hostname[33];
    };

    BLECharacteristic *_status = nullptr;

    // Written by the BLE task, read by the loop task; guarded by _mux.
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    Credentials _pending{};
    bool _hasPending = false;
    bool _pendingInvalid = false;

    // Loop task only.
    Phase _phase = Phase::Waiting;
    Credentials _trying{};
    uint32_t _phaseStartMs = 0;

    void report(const String &message);
    void startConnecting(const Credentials &credentials);
    void checkConnection();
};
