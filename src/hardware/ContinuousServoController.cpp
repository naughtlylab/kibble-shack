#include "ContinuousServoController.h"

ContinuousServoController::ContinuousServoController(int pin) : m_pin(pin) {}

void ContinuousServoController::begin() {
    m_servo.setPeriodHertz(50);
    stop();
}

void ContinuousServoController::drive(int speedPercent) {
    speedPercent = constrain(speedPercent, -100, 100);
    const int pulseUs = constrain(m_stopPulseUs + speedPercent * kFullSpeedOffsetUs / 100,
                                  kMinPulseUs, kMaxPulseUs);

    if (!m_servo.attached()) {
        m_servo.attach(m_pin, kMinPulseUs, kMaxPulseUs);
    }
    m_servo.writeMicroseconds(pulseUs);
    m_active = true;
}

void ContinuousServoController::stop() {
    if (m_servo.attached()) {
        m_servo.detach();
    }
    pinMode(m_pin, OUTPUT);
    digitalWrite(m_pin, LOW);
    m_active = false;
}
