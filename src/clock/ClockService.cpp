#include "ClockService.h"

#include "../ConfigurationManager.h"

namespace {
constexpr const char *kNtpServer1 = "pool.ntp.org";
constexpr const char *kNtpServer2 = "time.google.com";
} // namespace

void ClockService::begin() {
    ConfigurationManager cfg("clock");
    cfg.begin(true);
    std::string tz = cfg.get("tz", kDefaultTimeZone);
    cfg.end();

    if (validateTimeZone(String(tz.c_str())) != nullptr) {
        Serial.printf("[Clock] Stored time zone invalid (%s), using %s\n", tz.c_str(), kDefaultTimeZone);
        tz = kDefaultTimeZone;
    }
    strlcpy(_tz, tz.c_str(), sizeof(_tz));
    apply(_tz);
}

void ClockService::startSync() {
    // Also sets TZ; SNTP keeps retrying in the background until Wi-Fi is connected.
    configTzTime(_tz, kNtpServer1, kNtpServer2);
    Serial.printf("[Clock] NTP started (%s, %s), time zone %s\n", kNtpServer1, kNtpServer2, _tz);
}

void ClockService::loop() {
    char pending[sizeof(_pendingTz)];
    bool hasPending;

    portENTER_CRITICAL(&_mux);
    hasPending = _hasPending;
    if (hasPending) {
        memcpy(pending, _pendingTz, sizeof(pending));
        memcpy(_tz, _pendingTz, sizeof(_tz));
        _hasPending = false;
    }
    portEXIT_CRITICAL(&_mux);

    if (hasPending) {
        apply(pending);
        ConfigurationManager cfg("clock");
        cfg.begin(false);
        cfg.put("tz", pending);
        cfg.end();
        Serial.printf("[Clock] Time zone set to %s\n", pending);
    }

    if (!_loggedSync && isValid()) {
        _loggedSync = true;
        struct tm local;
        localTime(local);
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &local);
        Serial.printf("[Clock] Synced: %s local\n", buf);
    }
}

bool ClockService::isValid() const {
    return time(nullptr) >= kMinValidEpoch;
}

time_t ClockService::now() const {
    const time_t t = time(nullptr);
    return t >= kMinValidEpoch ? t : -1;
}

bool ClockService::localTime(struct tm &out) const {
    const time_t t = now();
    if (t < 0) {
        return false;
    }
    localtime_r(&t, &out);
    return true;
}

String ClockService::timeZone() {
    char copy[sizeof(_tz)];
    portENTER_CRITICAL(&_mux);
    memcpy(copy, _hasPending ? _pendingTz : _tz, sizeof(copy));
    portEXIT_CRITICAL(&_mux);
    return String(copy);
}

const char *ClockService::requestTimeZone(const String &tz) {
    if (const char *error = validateTimeZone(tz)) {
        return error;
    }
    portENTER_CRITICAL(&_mux);
    strlcpy(_pendingTz, tz.c_str(), sizeof(_pendingTz));
    _hasPending = true;
    portEXIT_CRITICAL(&_mux);
    return nullptr;
}

const char *ClockService::validateTimeZone(const String &tz) {
    if (tz.length() < 3 || tz.length() > kMaxTimeZoneLength) {
        return "timeZone must be a POSIX TZ string of 3-63 characters, e.g. CET-1CEST,M3.5.0,M10.5.0/3";
    }
    if (!isalpha(static_cast<unsigned char>(tz[0])) && tz[0] != '<') {
        return "timeZone must start with a zone name, e.g. UTC0 or CET-1CEST,M3.5.0,M10.5.0/3";
    }
    for (size_t i = 0; i < tz.length(); ++i) {
        const char c = tz[i];
        if (!isalnum(static_cast<unsigned char>(c)) && strchr("+-,./:<>", c) == nullptr) {
            return "timeZone contains invalid characters";
        }
    }
    return nullptr;
}

void ClockService::apply(const char *tz) {
    setenv("TZ", tz, 1);
    tzset();
}
