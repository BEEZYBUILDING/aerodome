#pragma once
// =============================================================================
// dht22.h — DHT22 Temperature & Humidity Sensor
// =============================================================================

#include <Arduino.h>

class DHT22Sensor {
public:
    explicit DHT22Sensor(uint8_t pin);

    // Call once in setup()
    void begin();

    // Returns true on valid read. Values are NaN on failure.
    bool read();

    float temperature() const { return _temp; }
    float humidity()    const { return _hum; }

    // How many consecutive failures in a row
    uint8_t faultCount() const { return _faultCount; }

    // Returns true if last read was successful
    bool isHealthy() const { return _faultCount == 0; }

private:
    uint8_t _pin;
    float   _temp    = NAN;
    float   _hum     = NAN;
    uint8_t _faultCount = 0;

    static constexpr uint8_t MAX_FAULTS = 5;
};
