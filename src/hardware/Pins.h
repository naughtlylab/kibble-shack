#pragma once

// GPIO assignments for the ESP32 DevKit. Keep every pin number here.

namespace Pins {
// Signal to the 360° auger servo (powered from its own 5-6 V supply, shared ground).
constexpr int kServo = 13;
} // namespace Pins
