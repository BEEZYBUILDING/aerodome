#pragma once
// =============================================================================
// types.h — Aero-Dome Shared Data Types
// =============================================================================

#include <Arduino.h>
#include <stdint.h>

// ─── Sensor Data Snapshot ────────────────────────────────────────────────────
// Populated once per SENSOR_READ_INTERVAL_MS. Passed by const-ref to controller.

struct EnvironmentData {
    float   temperature_c;      // °C  — DHT22
    float   humidity_pct;       // %RH — DHT22
    float   soil_moisture_pct;  // %   — 0 = dry, 100 = saturated
    uint16_t light_lux;         // lux — LDR (estimated)
    float   battery_voltage_v;  // V   — voltage divider
    bool    sensor_fault;       // true if ANY sensor read failed this cycle
    uint32_t timestamp_ms;      // millis() at time of read
};

// ─── System State ─────────────────────────────────────────────────────────────

enum class SystemState : uint8_t {
    INITIALISING,
    NORMAL,
    LOW_POWER,     // Battery below BATT_LOW_V
    CRITICAL_POWER,// Battery below BATT_CRITICAL_V
    SENSOR_FAULT,  // Persistent sensor failure
    EMERGENCY      // Temp > TEMP_CRITICAL_HIGH_C
};

// ─── Actuator Commands ────────────────────────────────────────────────────────

struct ActuatorCommand {
    uint8_t vent_angle_deg;   // 0–180
    bool    pump_active;
    bool    override_active;  // true = dashboard manual command in effect
};

// ─── Pump State Machine ───────────────────────────────────────────────────────

enum class PumpState : uint8_t {
    IDLE,
    RUNNING,
    LOCKOUT,
    OFF   // Low power or max-daily-runs reached
};

// ─── Alert Flags (bitmask) ────────────────────────────────────────────────────

namespace Alert {
    constexpr uint8_t NONE          = 0x00;
    constexpr uint8_t LOW_MOISTURE  = 0x01;
    constexpr uint8_t HIGH_TEMP     = 0x02;
    constexpr uint8_t LOW_BATTERY   = 0x04;
    constexpr uint8_t SENSOR_FAIL   = 0x08;
    constexpr uint8_t PUMP_FAULT    = 0x10;
}
