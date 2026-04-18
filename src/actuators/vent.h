#pragma once
// =============================================================================
// vent.h — Servo Vent Actuator
// =============================================================================
// Uses ESP32 LEDC hardware PWM — no jitter, no blocking delay.
// Arduino Servo.h is NOT used (it can conflict with WiFi on ESP32).
// =============================================================================

#include <Arduino.h>
#include "../../include/config.h"
#include "../utils/logger.h"

class VentServo {
public:
    explicit VentServo(uint8_t pin, uint8_t channel = 0)
        : _pin(pin), _channel(channel), _currentAngle(SERVO_CLOSED_DEG) {}

    void begin() {
        // 50 Hz PWM, 16-bit timer resolution
        ledcSetup(_channel, 50, 16);
        ledcAttachPin(_pin, _channel);
        setAngle(SERVO_CLOSED_DEG);  // Start closed
        LOG_I("VENT", "Servo on pin %d channel %d — closed", _pin, _channel);
    }

    void setAngle(uint8_t deg) {
        deg = constrain(deg, 0, 180);
        _currentAngle = deg;

        // Map angle to PWM pulse width within 16-bit timer space
        uint32_t pulse = map(deg, 0, 180,
                             _usToCycles(SERVO_MIN_PULSE_US),
                             _usToCycles(SERVO_MAX_PULSE_US));
        ledcWrite(_channel, pulse);
        LOG_D("VENT", "Angle=%d°  pulse=%lu", deg, pulse);
    }

    void open()  { setAngle(SERVO_OPEN_DEG);   }
    void close() { setAngle(SERVO_CLOSED_DEG); }

    uint8_t currentAngle() const { return _currentAngle; }
    bool    isOpen()        const { return _currentAngle > 10; }

private:
    uint8_t _pin;
    uint8_t _channel;
    uint8_t _currentAngle;

    // Convert microseconds to 16-bit LEDC timer counts at 50 Hz
    static uint32_t _usToCycles(uint32_t us) {
        // Period at 50 Hz = 20 000 µs → 65535 counts
        return static_cast<uint32_t>((us / 20000.0f) * 65535);
    }
};
