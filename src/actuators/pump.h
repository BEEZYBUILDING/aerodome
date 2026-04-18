#pragma once
// =============================================================================
// pump.h — Water Pump Actuator with Safety State Machine
// =============================================================================
// Pump is driven via relay (active LOW). State machine enforces:
//   - Max single-run duration (PUMP_ON_DURATION_MS)
//   - Minimum inter-run interval (PUMP_LOCKOUT_MS)
//   - Daily run count ceiling (PUMP_MAX_DAILY_RUNS)
//   - External disable (low battery, manual override)
// =============================================================================

#include <Arduino.h>
#include "../../include/config.h"
#include "../../include/types.h"
#include "../utils/logger.h"

class PumpActuator {
public:
    explicit PumpActuator(uint8_t pin) : _pin(pin) {}

    void begin() {
        pinMode(_pin, OUTPUT);
        _deactivate();   // Ensure relay is off at startup
        _state = PumpState::IDLE;
        LOG_I("PUMP", "Initialised on pin %d (relay active-LOW)", _pin);
    }

    // Call every control loop tick — manages state transitions
    void update() {
        uint32_t now = millis();

        switch (_state) {
            case PumpState::RUNNING:
                if (now - _runStart >= PUMP_ON_DURATION_MS) {
                    _deactivate();
                    _lockoutStart = now;
                    _state        = PumpState::LOCKOUT;
                    _dailyRuns++;
                    LOG_I("PUMP", "Run complete. Daily=%d  entering lockout.", _dailyRuns);
                }
                break;

            case PumpState::LOCKOUT:
                if (now - _lockoutStart >= PUMP_LOCKOUT_MS) {
                    _state = (_dailyRuns >= PUMP_MAX_DAILY_RUNS)
                           ? PumpState::OFF
                           : PumpState::IDLE;
                    LOG_I("PUMP", "Lockout lifted. State=%d", (int)_state);
                }
                break;

            case PumpState::IDLE:
            case PumpState::OFF:
                break;
        }
    }

    // Request activation — ignored if not in IDLE state
    bool activate() {
        if (_state != PumpState::IDLE) {
            LOG_W("PUMP", "Activation denied. State=%d", (int)_state);
            return false;
        }
        _runStart = millis();
        _state    = PumpState::RUNNING;
        digitalWrite(_pin, LOW);   // Relay active LOW
        LOG_I("PUMP", "Activated (run #%d today)", _dailyRuns + 1);
        return true;
    }

    // External disable — e.g. low battery
    void disable() {
        _deactivate();
        _state = PumpState::OFF;
        LOG_W("PUMP", "Externally disabled");
    }

    void reenable() {
        if (_dailyRuns < PUMP_MAX_DAILY_RUNS) {
            _state = PumpState::IDLE;
        }
    }

    // Reset daily counter — call at midnight or on reboot
    void resetDailyCounter() {
        _dailyRuns = 0;
        if (_state == PumpState::OFF) _state = PumpState::IDLE;
        LOG_I("PUMP", "Daily counter reset");
    }

    PumpState state()    const { return _state;   }
    bool      isActive() const { return _state == PumpState::RUNNING; }
    uint8_t   dailyRuns() const { return _dailyRuns; }

private:
    uint8_t   _pin;
    PumpState _state        = PumpState::IDLE;
    uint32_t  _runStart     = 0;
    uint32_t  _lockoutStart = 0;
    uint8_t   _dailyRuns    = 0;

    void _deactivate() {
        digitalWrite(_pin, HIGH);  // Relay inactive HIGH
    }
};
