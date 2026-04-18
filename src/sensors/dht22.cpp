// =============================================================================
// dht22.cpp — DHT22 Temperature & Humidity Sensor Implementation
// =============================================================================

#include "dht22.h"
#include "../utils/logger.h"
#include "../../include/config.h"
#include <DHT.h>

static DHT _dht(0, DHT22);  // pin set in begin()

DHT22Sensor::DHT22Sensor(uint8_t pin) : _pin(pin) {}

void DHT22Sensor::begin() {
    // Re-instantiate with correct pin (DHT lib takes pin at construction)
    new (&_dht) DHT(_pin, DHT22);
    _dht.begin();
    LOG_I("DHT22", "Initialised on pin %d", _pin);
}

bool DHT22Sensor::read() {
    float t = _dht.readTemperature();
    float h = _dht.readHumidity();

    // Validate: NaN check + physical plausibility bounds
    bool valid = !isnan(t) && !isnan(h)
              && t >= TEMP_MIN_C  && t <= TEMP_MAX_C
              && h >= 0.0f        && h <= 100.0f;

    if (valid) {
        _temp = t;
        _hum  = h;
        _faultCount = 0;
        LOG_D("DHT22", "T=%.1f°C  H=%.1f%%", _temp, _hum);
    } else {
        if (_faultCount < MAX_FAULTS) _faultCount++;
        LOG_W("DHT22", "Read failed (faults=%d) raw T=%.1f H=%.1f",
              _faultCount, t, h);
        // Retain last known good values — do NOT replace with NaN mid-run
        // so controller degrades gracefully rather than thrashing actuators
    }

    return valid;
}
