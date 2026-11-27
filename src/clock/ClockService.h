#pragma once

#include <Arduino.h>
#include <time.h>

// Wall-clock time from NTP, with the time zone stored in NVS (namespace "clock").
//
// The ESP32 has no RTC, so after every boot the time is unknown until the
// first NTP sync. Anything that depends on the date (the scheduler, the
// persisted daily limit) must check isValid() first.
class ClockService {
public:
    // Anything before this is "not synced yet" (the ESP32 boots at 1970).
    static constexpr time_t kMinValidEpoch = 1735689600; // 2025-01-01
    static constexpr const char *kDefaultTimeZone = "UTC0";
    static constexpr size_t kMaxTimeZoneLength = 63;

    // Loads and applies the time zone. Safe to call before Wi-Fi is up.
    void begin();
    // Starts NTP. Call once Wi-Fi has been started.
    void startSync();
    // Applies a pending time-zone change and logs the first sync. Loop task only.
    void loop();

    bool isValid() const;
    // Seconds since the epoch, or -1 if the clock isn't synced yet.
    time_t now() const;
    // Local time; returns false if the clock isn't synced yet.
    bool localTime(struct tm &out) const;

    String timeZone();
    // POSIX TZ string, e.g. "CET-1CEST,M3.5.0,M10.5.0/3". Any task.
    // Returns nullptr on success, otherwise why it was refused.
    const char *requestTimeZone(const String &tz);

    static const char *validateTimeZone(const String &tz);

private:
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    char _tz[kMaxTimeZoneLength + 1] = {};
    char _pendingTz[kMaxTimeZoneLength + 1] = {};
    bool _hasPending = false;
    bool _loggedSync = false;

    void apply(const char *tz);
};
