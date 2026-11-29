#pragma once

#include <Arduino.h>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "../clock/ClockService.h"
#include "../hardware/ContinuousServoController.h"

enum class FeedSource : uint8_t { Manual, Schedule, Jog, Calibration };
enum class FeederState : uint8_t { Idle, Dispensing, Reversing };

enum class FeedResult : uint8_t {
    Accepted,
    InvalidRequest, // duration/speed/grams out of range
    NotCalibrated,  // grams requested but gramsPerSecond is unknown
    ExceedsMaxRun,  // longer than the single-run cap
    DailyLimit,     // would exceed the rolling 24 h limit
    TooSoon,        // inside the minimum interval since the last feed
    Busy,           // a feed is running or already queued
    QueueFull,
};

struct FeederSettings {
    int stopPulseUs = 1500;       // neutral pulse; calibrate per servo
    int feedSpeed = -100;         // -100..100, sign = auger direction that dispenses
    uint32_t pulseForwardMs = 1500;
    uint32_t pulseReverseMs = 250; // anti-jam reverse after each forward pulse; 0 disables
    float gramsPerSecond = 0.0f;   // forward run time -> grams; 0 = not calibrated
    uint32_t mealGrams = 25;
    uint32_t snackGrams = 5;
    // Safety limits stay in motor time, so a wrong calibration can't defeat them.
    uint32_t maxRunMs = 20000;     // cap on one feed's forward time
    uint32_t dailyMaxMs = 60000;   // cap on forward time in any rolling 24 h
    uint32_t minIntervalMs = 30000;

    bool calibrated() const { return gramsPerSecond > 0.0f; }
    float msToGrams(uint32_t ms) const { return gramsPerSecond * ms / 1000.0f; }
};

struct FeederStatus {
    FeederState state = FeederState::Idle;
    FeedSource source = FeedSource::Manual;
    uint8_t slotId = 0;           // schedule slot of the current/last run, 0 if none
    uint32_t targetMs = 0;
    uint32_t dispensedMs = 0;     // forward time in the current/last run
    uint32_t last24hMs = 0;       // forward time counted toward the daily limit
    int64_t lastFeedEndedMs = -1; // device uptime ms, -1 if never fed since boot
    uint32_t feedsSinceBoot = 0;
    uint32_t calibrationRunMs = 0; // forward time of the last calibration run, 0 if none
};

// Defined in FeedEvent.h.
struct FeedEvent;
using FeedEventSink = std::function<void(const FeedEvent &event)>;

const char *toString(FeedSource source);
const char *toString(FeederState state);
const char *toString(FeedResult result);

// The only component that moves the motor.
//
// request*() methods are safe to call from any task (e.g. the async web server):
// they pre-check the request, put a command on a queue and return. loop() runs on
// the Arduino loop task, drains the queue, re-checks limits and drives the servo.
class FeederService {
public:
    // Hard ceilings that settings can never exceed.
    static constexpr uint32_t kHardMaxRunMs = 60000;
    static constexpr uint32_t kHardMaxDailyMs = 600000;
    static constexpr uint32_t kMaxJogMs = 3000;
    // Safety net: never keep the motor powered longer than this in one go.
    static constexpr uint32_t kHardMaxActiveMs = 180000;
    // Calibration runs shorter than this give too noisy a rate.
    static constexpr uint32_t kMinCalibrationRunMs = 3000;
    static constexpr uint32_t kDefaultCalibrationRunMs = 10000;

    FeederService(ContinuousServoController &servo, ClockService &clock);

    // Stops the servo and loads settings and daily usage. Call first thing in setup().
    void begin();
    void loop();

    void onEvent(FeedEventSink sink) { _eventSink = std::move(sink); }

    FeedResult requestMeal();
    FeedResult requestSnack();
    // slotId identifies the schedule slot for scheduled feeds (0 otherwise).
    FeedResult requestGrams(float grams, FeedSource source, uint8_t slotId = 0);
    FeedResult requestDispense(uint32_t durationMs, FeedSource source, uint8_t slotId = 0);
    // Run at an arbitrary speed for testing direction and calibrating the stop point.
    FeedResult requestJog(int speedPercent, uint32_t durationMs);
    // Dispense for a fixed time, with the normal pulse pattern, into a cup to be weighed.
    // Skips the minimum interval and doesn't count toward the daily limit.
    FeedResult requestCalibrationRun(uint32_t durationMs);
    // Set gramsPerSecond from the weight of the last calibration run.
    // Returns nullptr on success, otherwise the reason it was refused.
    const char *requestCalibration(float grams);
    void requestStop();
    // Clears the rolling 24 h usage (lifting the daily limit until it fills again).
    // Refused with Busy while a feed runs or is queued.
    FeedResult requestUsageReset();
    // Returns nullptr on success, otherwise a description of the invalid field.
    const char *requestSettingsUpdate(const FeederSettings &settings);

    FeederSettings settings();
    FeederStatus status();

    // Device uptime in ms on the same clock as FeederStatus::lastFeedEndedMs.
    static uint64_t nowMs();

    static const char *validate(const FeederSettings &settings);

private:
    enum class CommandType : uint8_t { Dispense, Jog, Stop, UpdateSettings, ResetUsage };

    struct Command {
        CommandType type;
        FeedSource source;
        uint8_t slotId;
        int8_t speed;
        uint32_t durationMs;
        FeederSettings settings;
    };

    ContinuousServoController &_servo;
    ClockService &_clock;
    QueueHandle_t _queue = nullptr;
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    FeedEventSink _eventSink;

    // Shared with other tasks; guarded by _mux.
    FeederSettings _settings;
    FeederStatus _status;
    bool _motionQueued = false;

    // Loop-task only.
    int _speed = 0;
    bool _countsTowardDaily = false;
    uint64_t _phaseStartMs = 0;
    uint64_t _feedStartMs = 0;
    uint64_t _lastTickMs = 0;

    // Rolling 24 h usage in hourly buckets. Usage while the clock is synced goes
    // into wall-clock buckets, which are saved to NVS so the limit survives a
    // reboot. Usage before the first sync goes into uptime buckets (RAM only).
    struct UsageBucket {
        int32_t hour; // hours since epoch/boot, -1 = empty
        uint32_t ms;
    };
    UsageBucket _uptimeBuckets[24];
    UsageBucket _clockBuckets[24];
    bool _usageDirty = false;

    // A moment on both clocks. Take it outside critical sections: reading the
    // wall clock may block.
    struct Now {
        uint64_t uptimeMs;
        int32_t uptimeHour;
        int32_t clockHour; // -1 if the clock isn't synced
    };
    Now capture() const;

    FeedResult checkLimitsLocked(uint32_t durationMs, FeedSource source, const Now &now) const;
    uint32_t usageLast24hLocked(const Now &now) const;
    void addUsageLocked(uint32_t ms, const Now &now);

    FeedResult enqueueMotion(const Command &cmd);
    void handleCommand(const Command &cmd);
    void startMotion(const Command &cmd);
    void finish(bool stoppedEarly);
    void resetUsage();
    void setState(FeederState state);

    void loadSettings();
    void saveSettings(const FeederSettings &settings);
    void loadUsage();
    void saveUsage();

    void emit(const FeedEvent &event);
};
