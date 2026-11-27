#include "FeedScheduler.h"

#include <algorithm>

#include "FeedEvent.h"

#include "../ConfigurationManager.h"

namespace {
constexpr uint64_t kCheckIntervalMs = 1000;
constexpr uint8_t kStorageVersion = 1;

// NVS blob layout. Bump kStorageVersion when it changes; a mismatch loads an empty schedule.
struct StoredSchedule {
    uint8_t version;
    uint8_t count;
    uint8_t nextId;
    ScheduleSlot slots[FeedScheduler::kMaxSlots];
};

String formatTime(uint8_t hour, uint8_t minute) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%02u:%02u", hour, minute);
    return String(buf);
}
} // namespace

FeedScheduler::FeedScheduler(FeederService &feeder, ClockService &clock)
    : _feeder(feeder), _clock(clock) {}

uint32_t FeedScheduler::dateOf(const struct tm &local) {
    return static_cast<uint32_t>((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

void FeedScheduler::begin() {
    load();
    Serial.printf("[Schedule] %u slot(s) loaded\n", static_cast<unsigned>(_count));
}

void FeedScheduler::loop() {
    const uint64_t now = FeederService::nowMs();
    if (now - _lastCheckMs < kCheckIntervalMs) {
        return;
    }
    _lastCheckMs = now;

    check();

    portENTER_CRITICAL(&_mux);
    const bool dirty = _dirty;
    portEXIT_CRITICAL(&_mux);
    if (dirty) {
        save();
    }
}

void FeedScheduler::check() {
    struct tm local;
    if (!_clock.localTime(local)) {
        return; // no synced clock: nothing fires, and missed slots are reported once it syncs
    }
    const uint32_t today = dateOf(local);
    const int nowMinutes = local.tm_hour * 60 + local.tm_min;

    for (const ScheduleSlot &slot : slots()) {
        if (!slot.enabled || slot.lastRunDate == today) {
            continue;
        }
        const int lateBy = nowMinutes - (slot.hour * 60 + slot.minute);
        if (lateBy < 0) {
            continue; // later today
        }
        if (lateBy > kLateToleranceMinutes) {
            markDone(slot.id, today);
            reportMissed(slot, "late");
            continue;
        }

        const FeedResult result = _feeder.requestGrams(slot.grams, FeedSource::Schedule, slot.id);
        if (result == FeedResult::Accepted) {
            markDone(slot.id, today);
            Serial.printf("[Schedule] Slot %u (%s): dispensing %u g\n", slot.id,
                          formatTime(slot.hour, slot.minute).c_str(), slot.grams);
        } else if (result == FeedResult::Busy || result == FeedResult::QueueFull) {
            // Motor in use: try again next second, until the tolerance runs out.
        } else {
            // A limit says no (e.g. the cat was just fed): skip, don't retry.
            markDone(slot.id, today);
            reportMissed(slot, toString(result));
        }
    }
}

void FeedScheduler::markDone(uint8_t id, uint32_t date) {
    portENTER_CRITICAL(&_mux);
    for (size_t i = 0; i < _count; ++i) {
        if (_slots[i].id == id) {
            _slots[i].lastRunDate = date;
            _dirty = true;
            break;
        }
    }
    portEXIT_CRITICAL(&_mux);
}

void FeedScheduler::reportMissed(const ScheduleSlot &slot, const char *reason) {
    const String time = formatTime(slot.hour, slot.minute);
    Serial.printf("[Schedule] Slot %u (%s, %u g) missed: %s\n", slot.id, time.c_str(), slot.grams, reason);

    FeedEvent event{FeedEventType::Missed};
    event.source = FeedSource::Schedule;
    event.slotId = slot.id;
    event.hour = slot.hour;
    event.minute = slot.minute;
    event.grams = slot.grams;
    event.reason = reason;
    emit(event);
}

bool FeedScheduler::nextSlot(ScheduleSlot &next, bool &tomorrow) {
    struct tm local;
    if (!_clock.localTime(local)) {
        return false;
    }
    const uint32_t today = dateOf(local);
    const int nowMinutes = local.tm_hour * 60 + local.tm_min;

    const std::vector<ScheduleSlot> sorted = slots(); // sorted by time
    for (const ScheduleSlot &slot : sorted) {
        // Still due today: not run yet and not past the late tolerance.
        if (slot.enabled && slot.lastRunDate != today &&
            slot.hour * 60 + slot.minute + kLateToleranceMinutes >= nowMinutes) {
            next = slot;
            tomorrow = false;
            return true;
        }
    }
    for (const ScheduleSlot &slot : sorted) {
        if (slot.enabled) {
            next = slot;
            tomorrow = true;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Slot management (any task)
// ---------------------------------------------------------------------------

std::vector<ScheduleSlot> FeedScheduler::slots() {
    ScheduleSlot copy[kMaxSlots];
    size_t count;
    portENTER_CRITICAL(&_mux);
    count = _count;
    memcpy(copy, _slots, sizeof(ScheduleSlot) * count);
    portEXIT_CRITICAL(&_mux);

    std::vector<ScheduleSlot> result(copy, copy + count);
    std::sort(result.begin(), result.end(), [](const ScheduleSlot &a, const ScheduleSlot &b) {
        return a.hour * 60 + a.minute < b.hour * 60 + b.minute;
    });
    return result;
}

const char *FeedScheduler::validate(uint8_t hour, uint8_t minute, uint16_t grams) {
    if (hour > 23 || minute > 59) return "time must be HH:MM, 00:00-23:59";
    if (grams < 1 || grams > kMaxSlotGrams) return "grams must be 1-500";
    return nullptr;
}

uint32_t FeedScheduler::initialLastRunDate(uint8_t hour, uint8_t minute) const {
    struct tm local;
    if (!_clock.localTime(local)) {
        return 0;
    }
    const int nowMinutes = local.tm_hour * 60 + local.tm_min;
    return hour * 60 + minute < nowMinutes ? dateOf(local) : 0;
}

bool FeedScheduler::timeTakenLocked(uint8_t hour, uint8_t minute, uint8_t exceptId) const {
    for (size_t i = 0; i < _count; ++i) {
        if (_slots[i].id != exceptId && _slots[i].hour == hour && _slots[i].minute == minute) {
            return true;
        }
    }
    return false;
}

const char *FeedScheduler::addSlot(uint8_t hour, uint8_t minute, uint16_t grams, bool enabled,
                                   ScheduleSlot &created) {
    if (const char *error = validate(hour, minute, grams)) {
        return error;
    }
    const uint32_t lastRunDate = initialLastRunDate(hour, minute);

    const char *error = nullptr;
    portENTER_CRITICAL(&_mux);
    if (_count >= kMaxSlots) {
        error = "schedule is full (8 slots)";
    } else if (timeTakenLocked(hour, minute, 0)) {
        error = "a slot already exists at that time";
    } else {
        // Ids wrap at 255; skip any still in use.
        auto taken = [this](uint8_t id) {
            for (size_t i = 0; i < _count; ++i) {
                if (_slots[i].id == id) return true;
            }
            return false;
        };
        while (taken(_nextId)) {
            _nextId = _nextId == 255 ? 1 : _nextId + 1;
        }
        ScheduleSlot &slot = _slots[_count++];
        slot.id = _nextId;
        _nextId = _nextId == 255 ? 1 : _nextId + 1;
        slot.hour = hour;
        slot.minute = minute;
        slot.grams = grams;
        slot.enabled = enabled;
        slot.lastRunDate = lastRunDate;
        created = slot;
        _dirty = true;
    }
    portEXIT_CRITICAL(&_mux);
    return error;
}

const char *FeedScheduler::updateSlot(const ScheduleSlot &changes, ScheduleSlot &updated) {
    if (const char *error = validate(changes.hour, changes.minute, changes.grams)) {
        return error;
    }
    const uint32_t lastRunDate = initialLastRunDate(changes.hour, changes.minute);

    const char *error = "slot not found";
    portENTER_CRITICAL(&_mux);
    for (size_t i = 0; i < _count; ++i) {
        ScheduleSlot &slot = _slots[i];
        if (slot.id != changes.id) continue;

        if (timeTakenLocked(changes.hour, changes.minute, slot.id)) {
            error = "a slot already exists at that time";
            break;
        }
        const bool timeChanged = slot.hour != changes.hour || slot.minute != changes.minute;
        const bool enabledNow = changes.enabled && !slot.enabled;
        slot.hour = changes.hour;
        slot.minute = changes.minute;
        slot.grams = changes.grams;
        slot.enabled = changes.enabled;
        if (timeChanged || enabledNow) {
            slot.lastRunDate = lastRunDate;
        }
        updated = slot;
        _dirty = true;
        error = nullptr;
        break;
    }
    portEXIT_CRITICAL(&_mux);
    return error;
}

bool FeedScheduler::removeSlot(uint8_t id) {
    bool removed = false;
    portENTER_CRITICAL(&_mux);
    for (size_t i = 0; i < _count; ++i) {
        if (_slots[i].id == id) {
            _slots[i] = _slots[--_count];
            _dirty = true;
            removed = true;
            break;
        }
    }
    portEXIT_CRITICAL(&_mux);
    return removed;
}

// ---------------------------------------------------------------------------
// Persistence (NVS namespace "schedule")
// ---------------------------------------------------------------------------

void FeedScheduler::load() {
    StoredSchedule stored{};
    ConfigurationManager cfg("schedule");
    cfg.begin(true);
    const size_t read = cfg.getBytes("slots", &stored, sizeof(stored));
    cfg.end();

    if (read != sizeof(stored) || stored.version != kStorageVersion || stored.count > kMaxSlots) {
        return;
    }
    portENTER_CRITICAL(&_mux);
    memcpy(_slots, stored.slots, sizeof(_slots));
    _count = stored.count;
    _nextId = stored.nextId == 0 ? 1 : stored.nextId;
    portEXIT_CRITICAL(&_mux);
}

void FeedScheduler::save() {
    StoredSchedule stored{};
    portENTER_CRITICAL(&_mux);
    stored.version = kStorageVersion;
    stored.count = static_cast<uint8_t>(_count);
    stored.nextId = _nextId;
    memcpy(stored.slots, _slots, sizeof(_slots));
    _dirty = false;
    portEXIT_CRITICAL(&_mux);

    ConfigurationManager cfg("schedule");
    cfg.begin(false);
    cfg.putBytes("slots", &stored, sizeof(stored));
    cfg.end();
}

void FeedScheduler::emit(const FeedEvent &event) {
    if (_eventSink) {
        _eventSink(event);
    }
}
