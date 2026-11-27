#pragma once

// GPIO assignments for the ESP32 DevKit. Keep every pin number here.

namespace Pins {
// Signal to the 360° auger servo (powered from its own 5-6 V supply, shared ground).
constexpr int kServo = 13;

// The DevKit's BOOT button (GPIO 0, active low). Hold it for 5 s while running to
// forget the Wi-Fi settings. Don't hold it while powering on or resetting: that
// puts the ESP32 into flashing mode instead.
constexpr int kResetButton = 0;
} // namespace Pins
