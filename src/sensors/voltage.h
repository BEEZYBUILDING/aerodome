#pragma once
// =============================================================================
// voltage.h / voltage.cpp — Battery Voltage Monitor
// =============================================================================
// Reads voltage divider output, applies rolling average, maps to real voltage.
// Used by controller for power-aware decision making.
// =============================================================================

#include <Arduino.h>
#include "../../include/config.h"
#include "../utils/logger.h"

class VoltageSensor {
public:
    explicit VoltageSensor(uint8_t pin) : _pin(pin) {
        for (uint8_t i = 0; i < N; i++) _buf[i] = 0;
    }

    void begin() {
        pinMode(_pin, INPUT);
        // Warm up the rolling buffer with real reads
        for (uint8_t i = 0; i < N; i++) {
            _buf[i] = analogRead(_pin);
            delay(5);
        }
        LOG_I("VOLTAGE", "Initialised on pin %d  ratio=%.1f",
              _pin, VOLTAGE_DIVIDER_RATIO);
    }

    float readVolts() {
        _buf[_idx] = analogRead(_pin);
        _idx = (_idx + 1) % N;

        float avgRaw = 0;
        for (uint8_t i = 0; i < N; i++) avgRaw += _buf[i];
        avgRaw /= N;

        // Convert ADC reading to actual battery voltage
        float adcVolts  = (avgRaw / ADC_RESOLUTION) * (ADC_VREF_MV / 1000.0f);
        float battVolts = adcVolts * VOLTAGE_DIVIDER_RATIO;

        _lastVolts = battVolts;  // Store for stateOfCharge() and lastVolts()
        LOG_D("VOLTAGE", "raw=%.0f  adc=%.3fV  batt=%.2fV", avgRaw, adcVolts, battVolts);
        return battVolts;
    }

    // Convenience: battery state as 0–100%
    uint8_t stateOfCharge() const {
        float v = constrain(_lastVolts, BATT_CRITICAL_V, BATT_FULL_V);
        return static_cast<uint8_t>(
            (v - BATT_CRITICAL_V) / (BATT_FULL_V - BATT_CRITICAL_V) * 100.0f
        );
    }

    float lastVolts() const { return _lastVolts; }

private:
    static constexpr uint8_t N = VOLTAGE_SMOOTHING_N;
    uint8_t  _pin;
    uint16_t _buf[N];
    uint8_t  _idx      = 0;
    float    _lastVolts = 0.0f;
};
