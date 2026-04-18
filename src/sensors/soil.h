#pragma once
// =============================================================================
// soil.h — Capacitive Soil Moisture Sensor
// =============================================================================

#include <Arduino.h>

class SoilSensor {
public:
    explicit SoilSensor(uint8_t pin);
    void begin();

    // Returns moisture as 0.0–100.0%. Returns -1.0 on fault.
    float readPercent();

    bool isHealthy() const { return _faultCount == 0; }
    uint8_t faultCount() const { return _faultCount; }

private:
    uint8_t _pin;
    float   _lastValid = 50.0f;   // safe default until first read
    uint8_t _faultCount = 0;

    // Rolling average buffer
    static constexpr uint8_t  SAMPLES = 8;
    uint16_t _buf[SAMPLES] = {};
    uint8_t  _idx = 0;

    float average() const;
};
