#pragma once

#include <Arduino.h>
#include <functional>
#include <vector>

#include "../clock/ClockService.h"
#include "FeederService.h"

struct ScheduleSlot {
    uint8_t id = 0;
    uint8_t hour = 0;   // local time
    uint8_t minute = 0;
    bool enabled = true;
    uint16_t grams = 0;
    uint32_t lastRunDate = 0; // local date as YYYYMMDD when it last ran or was skipped; 0 = never
};

// Fires scheduled meals through FeederService.
//
// A slot fires once per local day. If its time passes while the device is off,
// rebooting or has no synced clock, the meal is skipped and reported as missed:
// it is never caught up later. lastRunDate is saved in NVS, so a reboot can't
// make a slot fire twice on the same day.
class FeedScheduler {
public:
    static constexpr size_t kMaxSlots = 8;
    // How late a slot may still fire, to ride out a busy motor or a reboot in that minute.
    static constexpr int kLateToleranceMinutes = 2;
    static constexpr uint16_t kMaxSlotGrams = 500;

    FeedScheduler(FeederService &feeder, ClockService &clock);

    // Loads slots from NVS.
    void begin();
    // Checks slots once a second and saves changes. Loop task only.
    void loop();

    void onEvent(FeedEventSink sink) { _eventSink = std::move(sink); }

    // Safe from any task. Each returns nullptr on success, otherwise why it was refused.
    std::vector<ScheduleSlot> slots();
    const char *addSlot(uint8_t hour, uint8_t minute, uint16_t grams, bool enabled, ScheduleSlot &created);
    // Replaces hour, minute, grams and enabled of the slot with the same id.
    const char *updateSlot(const ScheduleSlot &slot, ScheduleSlot &updated);
    bool removeSlot(uint8_t id);

    // The next enabled slot that will fire, today or tomorrow. False if there is
    // none or the clock isn't synced.
    bool nextSlot(ScheduleSlot &slot, bool &tomorrow);

    static uint32_t dateOf(const struct tm &local);

private:
    FeederService &_feeder;
    ClockService &_clock;
    FeedEventSink _eventSink;

    // Guarded by _mux.
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    ScheduleSlot _slots[kMaxSlots];
    size_t _count = 0;
    uint8_t _nextId = 1;
    bool _dirty = false;

    uint64_t _lastCheckMs = 0;

    static const char *validate(uint8_t hour, uint8_t minute, uint16_t grams);
    // When a slot is created, moved or enabled after its time today, it starts
    // tomorrow instead of being reported as missed.
    uint32_t initialLastRunDate(uint8_t hour, uint8_t minute) const;
    bool timeTakenLocked(uint8_t hour, uint8_t minute, uint8_t exceptId) const;

    void check();
    void markDone(uint8_t id, uint32_t date);
    void reportMissed(const ScheduleSlot &slot, const char *reason);

    void load();
    void save();
    void emit(const FeedEvent &event);
};
