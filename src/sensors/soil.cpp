// =============================================================================
// soil.cpp — Capacitive Soil Moisture Sensor Implementation
// =============================================================================

#include "soil.h"
#include "../utils/logger.h"
#include "../../include/config.h"

SoilSensor::SoilSensor(uint8_t pin) : _pin(pin) {}

void SoilSensor::begin() {
    pinMode(_pin, INPUT);
    // Pre-fill rolling buffer with mid-range value
    for (uint8_t i = 0; i < SAMPLES; i++) {
        _buf[i] = (SOIL_RAW_DRY + SOIL_RAW_WET) / 2;
    }
    LOG_I("SOIL", "Initialised on pin %d (dry=%d wet=%d)",
          _pin, SOIL_RAW_DRY, SOIL_RAW_WET);
}

float SoilSensor::readPercent() {
    uint16_t raw = analogRead(_pin);

    // Sanity: ADC should never be 0 or max — indicates wiring fault
    if (raw < 100 || raw > ADC_RESOLUTION - 50) {
        if (_faultCount < 10) _faultCount++;
        LOG_W("SOIL", "Suspicious raw ADC=%d (fault=%d)", raw, _faultCount);
        return _lastValid;
    }

    _buf[_idx] = raw;
    _idx = (_idx + 1) % SAMPLES;
    _faultCount = 0;

    float avg = average();

    // Map: higher raw ADC = drier (capacitive sensor inversely proportional)
    float pct = map(avg, SOIL_RAW_DRY, SOIL_RAW_WET, 0.0f, 100.0f);
    pct = constrain(pct, 0.0f, 100.0f);

    _lastValid = pct;
    LOG_D("SOIL", "raw=%.0f  moisture=%.1f%%", avg, pct);
    return pct;
}

float SoilSensor::average() const {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < SAMPLES; i++) sum += _buf[i];
    return static_cast<float>(sum) / SAMPLES;
}
