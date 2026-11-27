#pragma once

#include <Arduino.h>
#include <ESP32Servo.h>

// Low-level driver for a 360° continuous-rotation servo.
//
// The pulse width sets speed and direction, not position. When idle the
// servo is detached and the signal pin held low, so a slightly wrong stop
// pulse can't make the auger creep. Only FeederService should use this class.
class ContinuousServoController {
public:
    static constexpr int kMinPulseUs = 500;
    static constexpr int kMaxPulseUs = 2500;
    // Pulse offset from the stop pulse at 100% speed.
    static constexpr int kFullSpeedOffsetUs = 500;

    explicit ContinuousServoController(int pin);

    // Makes sure the servo is detached and the pin driven low. Call first thing in setup().
    void begin();

    void setStopPulse(int stopPulseUs) { m_stopPulseUs = stopPulseUs; }
    int stopPulse() const { return m_stopPulseUs; }

    // speedPercent: -100..100. 0 holds the servo at the stop pulse (attached),
    // which is how the stop point is calibrated.
    void drive(int speedPercent);

    // Detach and drive the pin low: no pulses, no movement.
    void stop();

    bool isActive() const { return m_active; }

private:
    Servo m_servo;
    int m_pin;
    int m_stopPulseUs = 1500;
    bool m_active = false;
};
