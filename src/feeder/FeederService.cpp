#include "FeederService.h"
#include "FeedEvent.h"

#include <esp_timer.h>

#include "../ConfigurationManager.h"

namespace {
constexpr uint64_t kHourMs = 3600000ULL;
constexpr uint64_t kDayHours = 24;
} // namespace

const char *toString(FeedSource source) {
    switch (source) {
    case FeedSource::Manual: return "manual";
    case FeedSource::Schedule: return "schedule";
    case FeedSource::Jog: return "jog";
    case FeedSource::Calibration: return "calibration";
    }
    return "unknown";
}

const char *toString(FeederState state) {
    switch (state) {
    case FeederState::Idle: return "idle";
    case FeederState::Dispensing: return "dispensing";
    case FeederState::Reversing: return "reversing";
    }
    return "unknown";
}

const char *toString(FeedResult result) {
    switch (result) {
    case FeedResult::Accepted: return "accepted";
    case FeedResult::InvalidRequest: return "invalid_request";
    case FeedResult::NotCalibrated: return "not_calibrated";
    case FeedResult::ExceedsMaxRun: return "exceeds_max_run";
    case FeedResult::DailyLimit: return "daily_limit";
    case FeedResult::TooSoon: return "too_soon";
    case FeedResult::Busy: return "busy";
    case FeedResult::QueueFull: return "queue_full";
    }
    return "unknown";
}

FeederService::FeederService(ContinuousServoController &servo, ClockService &clock)
    : _servo(servo), _clock(clock) {
    for (size_t i = 0; i < kDayHours; ++i) {
        _uptimeBuckets[i] = {-1, 0};
        _clockBuckets[i] = {-1, 0};
    }
}

uint64_t FeederService::nowMs() {
    // 64-bit, so unlike millis() it never wraps.
    return static_cast<uint64_t>(esp_timer_get_time() / 1000);
}

void FeederService::begin() {
    // Motor off before anything else happens.
    _servo.begin();

    _queue = xQueueCreate(8, sizeof(Command));
    loadSettings();
    loadUsage();
    _servo.setStopPulse(_settings.stopPulseUs);

    if (_settings.calibrated()) {
        Serial.printf("[Feeder] Ready (stop %d us, speed %d, %.2f g/s, meal %u g, snack %u g)\n",
                      _settings.stopPulseUs, _settings.feedSpeed, _settings.gramsPerSecond,
                      _settings.mealGrams, _settings.snackGrams);
    } else {
        Serial.printf("[Feeder] Ready (stop %d us, speed %d, NOT CALIBRATED)\n",
                      _settings.stopPulseUs, _settings.feedSpeed);
    }
}

// ---------------------------------------------------------------------------
// Requests (any task)
// ---------------------------------------------------------------------------

FeedResult FeederService::requestMeal() {
    return requestGrams(static_cast<float>(settings().mealGrams), FeedSource::Manual);
}

FeedResult FeederService::requestSnack() {
    return requestGrams(static_cast<float>(settings().snackGrams), FeedSource::Manual);
}

FeedResult FeederService::requestGrams(float grams, FeedSource source, uint8_t slotId) {
    const FeederSettings s = settings();
    if (!s.calibrated()) {
        return FeedResult::NotCalibrated;
    }
    if (!(grams > 0.0f) || grams > 1000.0f) {
        return FeedResult::InvalidRequest;
    }
    const float ms = grams * 1000.0f / s.gramsPerSecond;
    if (ms > kHardMaxRunMs) {
        return FeedResult::ExceedsMaxRun;
    }
    return requestDispense(static_cast<uint32_t>(lroundf(ms)), source, slotId);
}

FeedResult FeederService::requestDispense(uint32_t durationMs, FeedSource source, uint8_t slotId) {
    Command cmd{};
    cmd.type = CommandType::Dispense;
    cmd.source = source;
    cmd.slotId = slotId;
    cmd.durationMs = durationMs;
    return enqueueMotion(cmd);
}

FeedResult FeederService::requestJog(int speedPercent, uint32_t durationMs) {
    if (speedPercent < -100 || speedPercent > 100) {
        return FeedResult::InvalidRequest;
    }
    Command cmd{};
    cmd.type = CommandType::Jog;
    cmd.source = FeedSource::Jog;
    cmd.speed = static_cast<int8_t>(speedPercent);
    cmd.durationMs = durationMs;
    return enqueueMotion(cmd);
}

FeedResult FeederService::requestCalibrationRun(uint32_t durationMs) {
    if (durationMs < kMinCalibrationRunMs) {
        return FeedResult::InvalidRequest;
    }
    return requestDispense(durationMs, FeedSource::Calibration);
}

const char *FeederService::requestCalibration(float grams) {
    if (!(grams > 0.0f)) {
        return "grams must be greater than 0";
    }

    portENTER_CRITICAL(&_mux);
    const uint32_t runMs = _status.calibrationRunMs;
    const bool running = _status.state != FeederState::Idle || _motionQueued;
    FeederSettings s = _settings;
    portEXIT_CRITICAL(&_mux);

    if (running) {
        return "wait for the current run to finish";
    }
    if (runMs < kMinCalibrationRunMs) {
        return "no completed calibration run; POST /api/feeder/calibration/run first";
    }

    s.gramsPerSecond = grams * 1000.0f / runMs;
    return requestSettingsUpdate(s);
}

FeedResult FeederService::enqueueMotion(const Command &cmd) {
    const Now now = capture();
    FeedResult result;

    portENTER_CRITICAL(&_mux);
    if (_status.state != FeederState::Idle || _motionQueued) {
        result = FeedResult::Busy;
    } else {
        result = checkLimitsLocked(cmd.durationMs, cmd.source, now);
        if (result == FeedResult::Accepted) {
            // Only one motion may be queued, so the next stop cancels exactly this one.
            _motionQueued = true;
        }
    }
    portEXIT_CRITICAL(&_mux);

    if (result != FeedResult::Accepted) {
        return result;
    }

    if (xQueueSend(_queue, &cmd, 0) != pdTRUE) {
        portENTER_CRITICAL(&_mux);
        _motionQueued = false;
        portEXIT_CRITICAL(&_mux);
        return FeedResult::QueueFull;
    }
    return FeedResult::Accepted;
}

void FeederService::requestStop() {
    Command cmd{};
    cmd.type = CommandType::Stop;
    // To the front, so it overtakes anything already waiting.
    xQueueSendToFront(_queue, &cmd, 0);
}

FeedResult FeederService::requestUsageReset() {
    portENTER_CRITICAL(&_mux);
    const bool busy = _status.state != FeederState::Idle || _motionQueued;
    portEXIT_CRITICAL(&_mux);
    if (busy) {
        return FeedResult::Busy;
    }
    Command cmd{};
    cmd.type = CommandType::ResetUsage;
    return xQueueSend(_queue, &cmd, 0) == pdTRUE ? FeedResult::Accepted : FeedResult::QueueFull;
}

const char *FeederService::requestSettingsUpdate(const FeederSettings &settings) {
    if (const char *error = validate(settings)) {
        return error;
    }
    Command cmd{};
    cmd.type = CommandType::UpdateSettings;
    cmd.settings = settings;
    if (xQueueSend(_queue, &cmd, 0) != pdTRUE) {
        return "queue full";
    }
    return nullptr;
}

FeederSettings FeederService::settings() {
    portENTER_CRITICAL(&_mux);
    FeederSettings copy = _settings;
    portEXIT_CRITICAL(&_mux);
    return copy;
}

FeederStatus FeederService::status() {
    const Now now = capture();
    portENTER_CRITICAL(&_mux);
    FeederStatus copy = _status;
    copy.last24hMs = usageLast24hLocked(now);
    portEXIT_CRITICAL(&_mux);
    return copy;
}

// ---------------------------------------------------------------------------
// Limits
// ---------------------------------------------------------------------------

const char *FeederService::validate(const FeederSettings &s) {
    if (s.stopPulseUs < 1000 || s.stopPulseUs > 2000) return "stopPulseUs must be 1000-2000";
    if (s.feedSpeed < -100 || s.feedSpeed > 100 || abs(s.feedSpeed) < 10)
        return "feedSpeed must be -100..-10 or 10..100";
    if (s.pulseForwardMs < 200 || s.pulseForwardMs > 10000) return "pulseForwardMs must be 200-10000";
    if (s.pulseReverseMs > 2000) return "pulseReverseMs must be 0-2000";
    if (s.maxRunMs < 1000 || s.maxRunMs > kHardMaxRunMs) return "maxRunMs must be 1000-60000";
    if (!(s.gramsPerSecond == 0.0f || (s.gramsPerSecond >= 0.1f && s.gramsPerSecond <= 100.0f)))
        return "gramsPerSecond must be 0 (uncalibrated) or 0.1-100";
    if (s.mealGrams < 1 || s.mealGrams > 500) return "mealGrams must be 1-500";
    if (s.snackGrams < 1 || s.snackGrams > 500) return "snackGrams must be 1-500";
    if (s.dailyMaxMs < s.maxRunMs || s.dailyMaxMs > kHardMaxDailyMs)
        return "dailyMaxMs must be maxRunMs..600000";
    if (s.minIntervalMs > 86400000UL) return "minIntervalMs must be at most 24 h";
    return nullptr;
}

FeedResult FeederService::checkLimitsLocked(uint32_t durationMs, FeedSource source, const Now &now) const {
    if (durationMs == 0) {
        return FeedResult::InvalidRequest;
    }
    if (source == FeedSource::Calibration) {
        // Goes into a cup to be weighed, not the bowl: only the run cap applies.
        return durationMs > _settings.maxRunMs ? FeedResult::ExceedsMaxRun : FeedResult::Accepted;
    }
    if (source == FeedSource::Jog) {
        // Jogs bypass the minimum interval but are short, and forward jogs
        // still count toward the daily limit (checked at the end).
        if (durationMs > kMaxJogMs) return FeedResult::ExceedsMaxRun;
    } else {
        if (durationMs > _settings.maxRunMs) return FeedResult::ExceedsMaxRun;
        if (_status.lastFeedEndedMs >= 0 &&
            now.uptimeMs - static_cast<uint64_t>(_status.lastFeedEndedMs) < _settings.minIntervalMs) {
            return FeedResult::TooSoon;
        }
    }
    if (usageLast24hLocked(now) + durationMs > _settings.dailyMaxMs) {
        return FeedResult::DailyLimit;
    }
    return FeedResult::Accepted;
}

FeederService::Now FeederService::capture() const {
    Now now;
    now.uptimeMs = nowMs();
    now.uptimeHour = static_cast<int32_t>(now.uptimeMs / kHourMs);
    const time_t epoch = _clock.now();
    now.clockHour = epoch < 0 ? -1 : static_cast<int32_t>(epoch / 3600);
    return now;
}

uint32_t FeederService::usageLast24hLocked(const Now &now) const {
    uint32_t total = 0;
    for (size_t i = 0; i < kDayHours; ++i) {
        const UsageBucket &up = _uptimeBuckets[i];
        if (up.hour >= 0 && now.uptimeHour - up.hour < static_cast<int32_t>(kDayHours)) {
            total += up.ms;
        }
        const UsageBucket &wall = _clockBuckets[i];
        if (wall.hour < 0) continue;
        // Until the clock syncs we can't tell how old saved usage is, so count all
        // of it. Buckets "in the future" (clock moved back) also count.
        if (now.clockHour < 0 || now.clockHour - wall.hour < static_cast<int32_t>(kDayHours)) {
            total += wall.ms;
        }
    }
    return total;
}

void FeederService::addUsageLocked(uint32_t ms, const Now &now) {
    const bool synced = now.clockHour >= 0;
    UsageBucket *buckets = synced ? _clockBuckets : _uptimeBuckets;
    const int32_t hour = synced ? now.clockHour : now.uptimeHour;
    UsageBucket &bucket = buckets[static_cast<size_t>(hour) % kDayHours];
    if (bucket.hour != hour) {
        bucket = {hour, 0};
    }
    bucket.ms += ms;
    if (synced) {
        _usageDirty = true;
    }
}

// ---------------------------------------------------------------------------
// Loop task
// ---------------------------------------------------------------------------

void FeederService::loop() {
    Command cmd;
    while (_queue && xQueueReceive(_queue, &cmd, 0) == pdTRUE) {
        handleCommand(cmd);
    }

    portENTER_CRITICAL(&_mux);
    const FeederState state = _status.state;
    const FeedSource source = _status.source;
    const FeederSettings s = _settings;
    portEXIT_CRITICAL(&_mux);

    if (state == FeederState::Idle) {
        return;
    }

    const Now nowPoint = capture();
    const uint64_t now = nowPoint.uptimeMs;
    const uint32_t delta = static_cast<uint32_t>(now - _lastTickMs);
    _lastTickMs = now;

    if (now - _feedStartMs >= kHardMaxActiveMs) {
        Serial.println("[Feeder] Hard active-time limit reached, stopping");
        finish(true);
        return;
    }

    if (state == FeederState::Dispensing) {
        bool done;
        portENTER_CRITICAL(&_mux);
        _status.dispensedMs = min(_status.dispensedMs + delta, _status.targetMs);
        if (_countsTowardDaily) {
            addUsageLocked(delta, nowPoint);
        }
        done = _status.dispensedMs >= _status.targetMs;
        portEXIT_CRITICAL(&_mux);

        if (done) {
            finish(false);
        } else if (source != FeedSource::Jog && s.pulseReverseMs > 0 &&
                   now - _phaseStartMs >= s.pulseForwardMs) {
            _servo.drive(-_speed);
            setState(FeederState::Reversing);
            _phaseStartMs = now;
        }
    } else if (state == FeederState::Reversing) {
        if (now - _phaseStartMs >= s.pulseReverseMs) {
            _servo.drive(_speed);
            setState(FeederState::Dispensing);
            _phaseStartMs = now;
        }
    }
}

void FeederService::handleCommand(const Command &cmd) {
    switch (cmd.type) {
    case CommandType::Stop: {
        portENTER_CRITICAL(&_mux);
        const bool idle = _status.state == FeederState::Idle;
        const bool hadQueued = _motionQueued;
        _motionQueued = false; // a queued motion behind this stop is discarded
        portEXIT_CRITICAL(&_mux);
        if (!idle) {
            finish(true);
        }
        if (hadQueued) {
            // Drain the cancelled motion but keep everything else (settings, usage reset).
            Command pending;
            const UBaseType_t count = uxQueueMessagesWaiting(_queue);
            for (UBaseType_t i = 0; i < count; ++i) {
                if (xQueueReceive(_queue, &pending, 0) != pdTRUE) break;
                if (pending.type != CommandType::Dispense && pending.type != CommandType::Jog) {
                    handleCommand(pending);
                }
            }
        }
        break;
    }

    case CommandType::Dispense:
    case CommandType::Jog: {
        FeedResult result;
        const Now now = capture();
        portENTER_CRITICAL(&_mux);
        _motionQueued = false;
        // Limits may have changed since the request was accepted; re-check.
        result = _status.state != FeederState::Idle
                     ? FeedResult::Busy
                     : checkLimitsLocked(cmd.durationMs, cmd.source, now);
        portEXIT_CRITICAL(&_mux);

        if (result == FeedResult::Accepted) {
            startMotion(cmd);
        } else {
            FeedEvent event{FeedEventType::Rejected};
            event.source = cmd.source;
            event.slotId = cmd.slotId;
            event.reason = toString(result);
            emit(event);
        }
        break;
    }

    case CommandType::UpdateSettings: {
        portENTER_CRITICAL(&_mux);
        _settings = cmd.settings;
        portEXIT_CRITICAL(&_mux);
        _servo.setStopPulse(cmd.settings.stopPulseUs);
        saveSettings(cmd.settings);

        emit(FeedEvent{FeedEventType::SettingsUpdated});
        break;
    }

    case CommandType::ResetUsage:
        resetUsage();
        break;
    }
}

void FeederService::resetUsage() {
    const Now now = capture();
    portENTER_CRITICAL(&_mux);
    // Re-check: a feed may have started since the request was accepted.
    const bool idle = _status.state == FeederState::Idle && !_motionQueued;
    uint32_t clearedMs = 0;
    if (idle) {
        clearedMs = usageLast24hLocked(now);
        for (size_t i = 0; i < kDayHours; ++i) {
            _uptimeBuckets[i] = {-1, 0};
            _clockBuckets[i] = {-1, 0};
        }
    }
    portEXIT_CRITICAL(&_mux);

    if (!idle) {
        Serial.println("[Feeder] 24 h usage reset skipped: a feed started in the meantime");
        return;
    }

    // Persist the empty buckets, or a reboot would bring the old usage back.
    saveUsage();
    Serial.printf("[Feeder] 24 h usage reset (cleared %u ms)\n", clearedMs);

    FeedEvent event{FeedEventType::UsageReset};
    event.dispensedMs = clearedMs;
    const FeederSettings s = settings();
    if (s.calibrated()) {
        event.grams = s.msToGrams(clearedMs);
    }
    emit(event);
}

void FeederService::startMotion(const Command &cmd) {
    const bool isJog = cmd.type == CommandType::Jog;
    const uint64_t now = nowMs();

    portENTER_CRITICAL(&_mux);
    _speed = isJog ? cmd.speed : _settings.feedSpeed;
    if (isJog) {
        // Forward jogs move kibble, so they count; reverse and neutral jogs don't.
        _countsTowardDaily = _speed != 0 && (_speed > 0) == (_settings.feedSpeed > 0);
    } else {
        _countsTowardDaily = cmd.source != FeedSource::Calibration;
    }
    _status.state = FeederState::Dispensing;
    _status.source = cmd.source;
    _status.slotId = cmd.slotId;
    _status.targetMs = cmd.durationMs;
    _status.dispensedMs = 0;
    portEXIT_CRITICAL(&_mux);

    _feedStartMs = _phaseStartMs = _lastTickMs = now;
    _servo.drive(_speed);

    Serial.printf("[Feeder] Start %s: %u ms at speed %d\n", toString(cmd.source), cmd.durationMs, _speed);

    FeedEvent event{FeedEventType::Started};
    event.source = cmd.source;
    event.slotId = cmd.slotId;
    event.targetMs = cmd.durationMs;
    emit(event);
}

void FeederService::finish(bool stoppedEarly) {
    _servo.stop();

    portENTER_CRITICAL(&_mux);
    _status.state = FeederState::Idle;
    if (_status.source == FeedSource::Manual || _status.source == FeedSource::Schedule) {
        _status.lastFeedEndedMs = static_cast<int64_t>(nowMs());
        _status.feedsSinceBoot++;
    } else if (_status.source == FeedSource::Calibration) {
        _status.calibrationRunMs = _status.dispensedMs;
    }
    const FeederStatus snapshot = _status;
    const FeederSettings s = _settings;
    const bool usageDirty = _usageDirty;
    portEXIT_CRITICAL(&_mux);

    // One NVS write per feed keeps flash wear negligible.
    if (usageDirty) {
        saveUsage();
    }

    Serial.printf("[Feeder] %s %s: %u/%u ms\n", stoppedEarly ? "Stopped" : "Done",
                  toString(snapshot.source), snapshot.dispensedMs, snapshot.targetMs);

    FeedEvent event{FeedEventType::Done};
    event.source = snapshot.source;
    event.slotId = snapshot.slotId;
    event.targetMs = snapshot.targetMs;
    event.dispensedMs = snapshot.dispensedMs;
    if (s.calibrated() && snapshot.source != FeedSource::Jog) {
        event.grams = s.msToGrams(snapshot.dispensedMs);
    }
    event.stoppedEarly = stoppedEarly;
    emit(event);
}

void FeederService::setState(FeederState state) {
    portENTER_CRITICAL(&_mux);
    _status.state = state;
    portEXIT_CRITICAL(&_mux);
}

void FeederService::emit(const FeedEvent &event) {
    if (_eventSink) {
        _eventSink(event);
    }
}

// ---------------------------------------------------------------------------
// Persistence (NVS namespace "feeder"; keys max 15 chars)
// ---------------------------------------------------------------------------

void FeederService::loadSettings() {
    const FeederSettings defaults;
    FeederSettings s;
    ConfigurationManager cfg("feeder");
    cfg.begin(true);
    s.stopPulseUs = cfg.get("stopUs", defaults.stopPulseUs);
    s.feedSpeed = cfg.get("speed", defaults.feedSpeed);
    s.pulseForwardMs = cfg.get("pulseFwdMs", static_cast<int>(defaults.pulseForwardMs));
    s.pulseReverseMs = cfg.get("pulseRevMs", static_cast<int>(defaults.pulseReverseMs));
    s.gramsPerSecond = cfg.get("gPerSec", defaults.gramsPerSecond);
    s.mealGrams = cfg.get("mealGrams", static_cast<int>(defaults.mealGrams));
    s.snackGrams = cfg.get("snackGrams", static_cast<int>(defaults.snackGrams));
    s.maxRunMs = cfg.get("maxRunMs", static_cast<int>(defaults.maxRunMs));
    s.dailyMaxMs = cfg.get("dailyMaxMs", static_cast<int>(defaults.dailyMaxMs));
    s.minIntervalMs = cfg.get("minIntvMs", static_cast<int>(defaults.minIntervalMs));
    cfg.end();

    if (const char *error = validate(s)) {
        Serial.printf("[Feeder] Stored settings invalid (%s), using defaults\n", error);
        s = defaults;
    }

    portENTER_CRITICAL(&_mux);
    _settings = s;
    portEXIT_CRITICAL(&_mux);
}

void FeederService::saveSettings(const FeederSettings &s) {
    ConfigurationManager cfg("feeder");
    cfg.begin(false);
    cfg.put("stopUs", s.stopPulseUs);
    cfg.put("speed", s.feedSpeed);
    cfg.put("pulseFwdMs", static_cast<int>(s.pulseForwardMs));
    cfg.put("pulseRevMs", static_cast<int>(s.pulseReverseMs));
    cfg.put("gPerSec", s.gramsPerSecond);
    cfg.put("mealGrams", static_cast<int>(s.mealGrams));
    cfg.put("snackGrams", static_cast<int>(s.snackGrams));
    cfg.put("maxRunMs", static_cast<int>(s.maxRunMs));
    cfg.put("dailyMaxMs", static_cast<int>(s.dailyMaxMs));
    cfg.put("minIntvMs", static_cast<int>(s.minIntervalMs));
    cfg.end();
}

// Saved as a fixed-size blob: 24 x {int32 hour, uint32 ms}.
void FeederService::loadUsage() {
    UsageBucket buckets[kDayHours];
    ConfigurationManager cfg("feeder");
    cfg.begin(true);
    const size_t read = cfg.getBytes("usage24h", buckets, sizeof(buckets));
    cfg.end();
    if (read != sizeof(buckets)) {
        return;
    }
    portENTER_CRITICAL(&_mux);
    memcpy(_clockBuckets, buckets, sizeof(buckets));
    portEXIT_CRITICAL(&_mux);
}

void FeederService::saveUsage() {
    UsageBucket buckets[kDayHours];
    portENTER_CRITICAL(&_mux);
    memcpy(buckets, _clockBuckets, sizeof(buckets));
    _usageDirty = false;
    portEXIT_CRITICAL(&_mux);

    ConfigurationManager cfg("feeder");
    cfg.begin(false);
    cfg.putBytes("usage24h", buckets, sizeof(buckets));
    cfg.end();
}
