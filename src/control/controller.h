#pragma once
// =============================================================================
// controller.h — Aero-Dome Priority-Based Control Engine
// =============================================================================
// Decision hierarchy (highest → lowest priority):
//   1. Power safety  — disable loads if battery critical
//   2. Emergency     — open vent fully if temp is dangerously high
//   3. Plant survival — irrigate if soil is critically dry
//   4. PID thermal   — regulate temperature via vent angle
//   5. Humidity      — threshold-based vent adjustment on top of PID
// =============================================================================

#include <Arduino.h>
#include "../../include/config.h"
#include "../../include/types.h"
#include "../actuators/vent.h"
#include "../actuators/pump.h"
#include "../utils/logger.h"
#include "pid.h"

class Controller {
public:
    Controller(VentServo& vent, PumpActuator& pump, PIDController& pid)
        : _vent(vent), _pump(pump), _pid(pid) {}

    void begin() {
        _pid.begin(TEMP_SETPOINT_C);
        _systemState = SystemState::INITIALISING;
        LOG_I("CTRL", "Controller ready");
    }

    // Call every CONTROL_LOOP_INTERVAL_MS
    void update(const EnvironmentData& env) {
        _alertFlags = Alert::NONE;

        // ── Step 0: propagate pump state machine ────────────────────────────
        _pump.update();

        // ── Step 1: power safety ─────────────────────────────────────────────
        if (env.battery_voltage_v < BATT_CRITICAL_V) {
            _handleCriticalPower();
            return;   // Skip all other control — preserve power
        }
        if (env.battery_voltage_v < BATT_LOW_V) {
            _handleLowPower();
            // Do NOT return — continue with degraded thermal control
        } else {
            _pump.reenable();
            _systemState = SystemState::NORMAL;
        }

        // ── Step 2: sensor fault guard ───────────────────────────────────────
        if (env.sensor_fault) {
            _alertFlags |= Alert::SENSOR_FAIL;
            LOG_W("CTRL", "Sensor fault — holding last actuator state");
            // Don't update actuators on bad data — hold last known-good state
            return;
        }

        // ── Step 3: emergency thermal ────────────────────────────────────────
        if (env.temperature_c >= TEMP_CRITICAL_HIGH_C) {
            _systemState = SystemState::EMERGENCY;
            _vent.open();
            _alertFlags |= Alert::HIGH_TEMP;
            LOG_E("CTRL", "EMERGENCY: Temp=%.1f°C — vent fully open!", env.temperature_c);
            return;
        }

        // ── Step 4: plant survival — critical soil moisture ──────────────────
        if (env.soil_moisture_pct <= SOIL_CRITICAL_DRY_PCT) {
            _vent.close();   // Close vent to reduce evaporation
            if (!_pump.isActive()) _pump.activate();
            _alertFlags |= Alert::LOW_MOISTURE;
            LOG_W("CTRL", "Critical dry soil=%.1f%% — pump + close vent", env.soil_moisture_pct);
            return;   // Override thermal control
        }

        // ── Step 5: normal soil moisture threshold ───────────────────────────
        if (env.soil_moisture_pct <= SOIL_DRY_PCT && !_pump.isActive()) {
            _pump.activate();
            _alertFlags |= Alert::LOW_MOISTURE;
            LOG_I("CTRL", "Dry soil=%.1f%% — activating pump", env.soil_moisture_pct);
        }

        // ── Step 6: PID thermal regulation → vent angle ─────────────────────
        if (!_manualOverride) {
            float pidOut   = _pid.compute(env.temperature_c);
            // PID output: negative = too hot → open more; positive = too cold → close more
            // Map [-100, 100] to vent angle [0°, 180°]
            uint8_t angle  = static_cast<uint8_t>(
                map(pidOut, PID_OUTPUT_MIN, PID_OUTPUT_MAX,
                    SERVO_OPEN_DEG, SERVO_CLOSED_DEG)
            );

            // ── Step 7: humidity modifier on top of PID ──────────────────────
            // Nudge vent open/closed by up to 15° based on humidity error
            if (env.humidity_pct > HUMIDITY_HIGH_PCT) {
                angle = constrain(static_cast<int>(angle) - 15, 0, 180);
            } else if (env.humidity_pct < HUMIDITY_LOW_PCT) {
                angle = constrain(static_cast<int>(angle) + 15, 0, 180);
            }

            _vent.setAngle(angle);
            LOG_D("CTRL", "PID out=%.1f  vent=%d°  T=%.1f H=%.1f",
                  pidOut, angle, env.temperature_c, env.humidity_pct);
        }
    }

    // Called from Blynk handler for manual pump/vent override
    void setManualOverride(bool active) {
        _manualOverride = active;
        if (!active) LOG_I("CTRL", "Manual override released");
    }

    void manualPumpTrigger() {
        if (_pump.state() == PumpState::IDLE) {
            _pump.activate();
            LOG_I("CTRL", "Manual pump trigger via dashboard");
        }
    }

    void setTemperatureSetpoint(float sp) {
        _pid.setSetpoint(sp);
    }

    SystemState systemState() const { return _systemState; }
    uint8_t     alertFlags()  const { return _alertFlags;  }

private:
    VentServo&    _vent;
    PumpActuator& _pump;
    PIDController& _pid;

    SystemState _systemState  = SystemState::INITIALISING;
    uint8_t     _alertFlags   = Alert::NONE;
    bool        _manualOverride = false;

    void _handleCriticalPower() {
        _systemState = SystemState::CRITICAL_POWER;
        _pump.disable();
        _vent.close();   // Conserve — close dome
        _alertFlags |= Alert::LOW_BATTERY;
        LOG_E("CTRL", "CRITICAL POWER %.2fV — all loads off",
              BATT_CRITICAL_V);
    }

    void _handleLowPower() {
        _systemState = SystemState::LOW_POWER;
        _pump.disable();   // Disable non-essential load
        _alertFlags |= Alert::LOW_BATTERY;
        LOG_W("CTRL", "Low power — pump disabled");
    }
};
