#pragma once
// =============================================================================
// config.h — Aero-Dome Master Configuration
// =============================================================================
// All tunable parameters live here. Never hard-code values in .cpp files.
// Credentials are loaded from secrets.h (NOT committed to version control).
// =============================================================================

// ─── Pin Assignments ─────────────────────────────────────────────────────────

#define PIN_DHT22           4     // DHT22 one-wire data
#define PIN_LDR             34    // LDR voltage divider — ADC1 channel 6
#define PIN_SOIL            35    // Capacitive soil sensor — ADC1 channel 7
#define PIN_VOLTAGE         36    // Voltage divider sense — ADC1 channel 0 (VP)
#define PIN_SERVO           13    // Vent servo PWM
#define PIN_RELAY_PUMP      12    // Relay IN — active LOW
#define PIN_STATUS_LED      2     // Onboard LED — heartbeat

// ─── ADC Calibration ─────────────────────────────────────────────────────────
// ESP32 ADC is non-linear. Values below are empirically calibrated.
// Re-run calibration if you change resistor values or board.

#define ADC_VREF_MV         3300  // Reference voltage in millivolts
#define ADC_RESOLUTION      4095  // 12-bit ADC

// Soil: raw ADC range from fully dry to fully saturated (calibrate in-field)
#define SOIL_RAW_DRY        3200
#define SOIL_RAW_WET        1400

// LDR: raw ADC range from total dark to bright sunlight
#define LDR_RAW_DARK        4000
#define LDR_RAW_BRIGHT      300

// Voltage divider ratio: R1=30kΩ, R2=7.5kΩ → ratio = (R1+R2)/R2 = 5.0
// Adjust if you use different resistors: ratio = (R1 + R2) / R2
#define VOLTAGE_DIVIDER_RATIO  5.0f
#define VOLTAGE_SMOOTHING_N    8     // Rolling average samples

// ─── Environmental Setpoints ─────────────────────────────────────────────────

#define TEMP_SETPOINT_C         26.0f   // PID target temperature (°C)
#define TEMP_MIN_C              10.0f   // Sanity floor — reading below = sensor fault
#define TEMP_MAX_C              60.0f   // Sanity ceiling
#define TEMP_CRITICAL_HIGH_C    38.0f   // Emergency vent-full-open threshold

#define HUMIDITY_SETPOINT_PCT   65.0f   // Target relative humidity
#define HUMIDITY_HIGH_PCT       80.0f   // Threshold → open vent to ventilate
#define HUMIDITY_LOW_PCT        40.0f   // Threshold → close vent to retain moisture

#define SOIL_DRY_PCT            30.0f   // Below this → activate pump
#define SOIL_WET_PCT            70.0f   // Above this → stop pump, set lockout
#define SOIL_CRITICAL_DRY_PCT   15.0f   // Below this → override thermal control

#define LIGHT_LOW_LUX           200     // (informational — no actuator yet)
#define LIGHT_HIGH_LUX          10000

// ─── Energy / Battery Thresholds ─────────────────────────────────────────────

#define BATT_NOMINAL_V          7.4f    // 2S LiPo nominal
#define BATT_FULL_V             8.4f    // 2S LiPo full charge
#define BATT_LOW_V              6.8f    // Warn → disable non-essential loads
#define BATT_CRITICAL_V         6.4f    // Critical → disable pump, dim ops

// ─── PID Tuning ──────────────────────────────────────────────────────────────
// Starting values — tune during field test.
// Increase Kp if response is sluggish.
// Reduce Ki if you see steady oscillation.
// Increase Kd if there is overshoot.

#define PID_KP              2.0
#define PID_KI              0.05
#define PID_KD              0.8

// PID output maps to servo angle 0–180°
// Negative output = too hot  → open vent
// Positive output = too cold → close vent
#define PID_OUTPUT_MIN      -100.0
#define PID_OUTPUT_MAX       100.0

// ─── Servo ───────────────────────────────────────────────────────────────────

#define SERVO_CLOSED_DEG    0
#define SERVO_OPEN_DEG      180
#define SERVO_MIN_PULSE_US  500
#define SERVO_MAX_PULSE_US  2400

// ─── Pump Safety ─────────────────────────────────────────────────────────────

#define PUMP_ON_DURATION_MS       8000   // Max single-run duration (8 s)
#define PUMP_LOCKOUT_MS          300000  // Min time between pump runs (5 min)
#define PUMP_MAX_DAILY_RUNS       12     // Hard ceiling on pump activations/day

// ─── Timing ──────────────────────────────────────────────────────────────────

#define SENSOR_READ_INTERVAL_MS   1000   // Sensor polling rate
#define CONTROL_LOOP_INTERVAL_MS  1000   // Controller update rate
#define BLYNK_PUSH_INTERVAL_MS   5000   // Dashboard push rate
#define WATCHDOG_TIMEOUT_MS      10000  // Hardware WDT timeout

// ─── Blynk Virtual Pins ──────────────────────────────────────────────────────

#define VPIN_TEMPERATURE    V0
#define VPIN_HUMIDITY       V1
#define VPIN_SOIL           V2
#define VPIN_VOLTAGE        V3
#define VPIN_PUMP_STATUS    V4
#define VPIN_TEMP_SETPOINT  V5    // Remote setpoint from dashboard
#define VPIN_MANUAL_PUMP    V6    // Manual pump trigger button
#define VPIN_VENT_ANGLE     V7    // Live vent angle display
#define VPIN_ALERT          V8    // Notification stream

// ─── Firmware Metadata ───────────────────────────────────────────────────────

#define FW_VERSION          "1.0.0"
#define FW_BUILD_DATE       __DATE__
#define FW_BUILD_TIME       __TIME__

// Device identification for watchtower registration
#define DEVICE_ID           "AERODOME-001"          // Unique device ID
#define DEVICE_NAME         "Aero-Dome Controller"  // Display name
#define DEVICE_MODEL        "ESP32-DHT22-Agri"      // Hardware model
#define DEVICE_LOCATION     "Lab"                   // Physical location
