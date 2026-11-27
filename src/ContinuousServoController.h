#pragma once

#include <Arduino.h>
#include <ESP32Servo.h>

class ContinuousServoController {
public:
    ContinuousServoController(int pin, int stopAngle = 90);

    void begin();
    
    // Command the servo to run at a speed value (0-180) for durationMs milliseconds
    void runFor(int speedAngle, unsigned long durationMs);
    
    // Stop immediately
    void stop();

    // Call this repeatedly in main loop to handle timing
    void update();

    bool isRunning() const { return m_isRunning; }

private:
    Servo m_servo;
    int m_pin;
    int m_stopAngle;
    
    bool m_isRunning;
    unsigned long m_startTime;
    unsigned long m_durationMs;
};