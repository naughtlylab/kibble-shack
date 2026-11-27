#include "ContinuousServoController.h"

ContinuousServoController::ContinuousServoController(int pin, int stopAngle)
    : m_pin(pin),
      m_stopAngle(stopAngle),
      m_isRunning(false),
      m_startTime(0),
      m_durationMs(0) {}

void ContinuousServoController::begin() {
    m_servo.setPeriodHertz(50);
    m_servo.attach(m_pin, 500, 2400);
    stop();
}

void ContinuousServoController::runFor(int speedAngle, unsigned long durationMs) {
    m_servo.write(speedAngle);
    m_startTime = millis();
    m_durationMs = durationMs;
    m_isRunning = true;
}

void ContinuousServoController::stop() {
    m_servo.write(m_stopAngle);
    m_isRunning = false;
}

void ContinuousServoController::update() {
    if (m_isRunning) {
        if (millis() - m_startTime >= m_durationMs) {
            stop();
        }
    }
}