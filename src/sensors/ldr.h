#pragma once
// =============================================================================
// ldr.h / ldr.cpp — LDR Light Intensity Sensor
// =============================================================================

#include <Arduino.h>
#include "../../include/config.h"
#include "../utils/logger.h"

class LDRSensor {
public:
    explicit LDRSensor(uint8_t pin) : _pin(pin) {}

    void begin() {
        pinMode(_pin, INPUT);
        LOG_I("LDR", "Initialised on pin %d", _pin);
    }

    // Returns estimated lux (0–10000). Informational only — no actuator mapped.
    uint16_t readLux() {
        uint16_t raw = analogRead(_pin);

        // Map raw ADC (inverted: dark = high ADC) to lux estimate
        uint16_t lux = map(raw, LDR_RAW_DARK, LDR_RAW_BRIGHT,
                           LIGHT_LOW_LUX, LIGHT_HIGH_LUX);
        lux = constrain(lux, 0, LIGHT_HIGH_LUX);

        LOG_D("LDR", "raw=%d  lux=%d", raw, lux);
        return lux;
    }

private:
    uint8_t _pin;
};
