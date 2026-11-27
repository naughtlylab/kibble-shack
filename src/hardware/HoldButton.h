#pragma once

#include <Arduino.h>

// A push button (active low, internal pull-up) that fires once after being held
// for a set time. Non-blocking: call update() every loop.
class HoldButton {
public:
    HoldButton(int pin, uint32_t holdMs) : _pin(pin), _holdMs(holdMs) {}

    void begin() { pinMode(_pin, INPUT_PULLUP); }

    // True once, when the button has been held for holdMs.
    bool update() {
        const bool down = digitalRead(_pin) == LOW;
        const uint32_t now = millis();
        if (!down) {
            _pressedSince = 0;
            _fired = false;
            return false;
        }
        if (_pressedSince == 0) {
            _pressedSince = now == 0 ? 1 : now;
            return false;
        }
        if (!_fired && now - _pressedSince >= _holdMs) {
            _fired = true;
            return true;
        }
        return false;
    }

    // True while held, but before it fires (e.g. to log a countdown).
    bool isHeld() const { return _pressedSince != 0 && !_fired; }

private:
    int _pin;
    uint32_t _holdMs;
    uint32_t _pressedSince = 0;
    bool _fired = false;
};
