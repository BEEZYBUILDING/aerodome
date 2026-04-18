// =============================================================================
// main.cpp — Aero-Dome Firmware Entry Point
// =============================================================================
// Version:   1.0.0
// Target:    ESP32 DevKit (30-pin)
// Framework: Arduino via PlatformIO
//
// Architecture:
//   Non-blocking tick-based loop. Each subsystem runs on its own interval.
//   Hardware watchdog reboots the system on any 10-second hang.
//   All credentials loaded from secrets.h (not committed to VCS).
// =============================================================================

#include <Arduino.h>
#include <esp_task_wdt.h>   // Hardware watchdog

// ── Config & Types ────────────────────────────────────────────────────────────
#include "../include/config.h"
#include "../include/types.h"

// ── Utilities ─────────────────────────────────────────────────────────────────
#include "utils/logger.h"

// ── Sensors ───────────────────────────────────────────────────────────────────
#include "sensors/dht22.h"
#include "sensors/soil.h"
#include "sensors/ldr.h"
#include "sensors/voltage.h"

// ── Actuators ─────────────────────────────────────────────────────────────────
#include "actuators/vent.h"
#include "actuators/pump.h"

// ── Control ───────────────────────────────────────────────────────────────────
#include "control/pid.h"
#include "control/controller.h"

// ── Communication ─────────────────────────────────────────────────────────────
#include "comms/watchtower_comms.h"

// =============================================================================
// Object Instantiation
// =============================================================================

DHT22Sensor   dht(PIN_DHT22);
SoilSensor    soil(PIN_SOIL);
LDRSensor     ldr(PIN_LDR);
VoltageSensor voltage(PIN_VOLTAGE);

VentServo     vent(PIN_SERVO, /*ledc channel=*/ 0);
PumpActuator  pump(PIN_RELAY_PUMP);

PIDController pid;
Controller    controller(vent, pump, pid);
WatchtowerComms watchtower;

// =============================================================================
// State
// =============================================================================

EnvironmentData envData = {};

// Tick timestamps — millis() based, no blocking delays in loop()
static uint32_t tSensor  = 0;
static uint32_t tControl = 0;
static uint32_t tWatchtower = 0;
static uint32_t tLED     = 0;

// Heartbeat LED state
static bool ledState = false;

// =============================================================================
// Note: Watchtower doesn't use callback handlers (it's HTTP-based, not Blynk)
// Manual overrides can be implemented via future API endpoints
// =============================================================================

// =============================================================================
// Helpers
// =============================================================================

// Read all sensors into envData — returns true if all sensors healthy
static bool readAllSensors() {
    bool dhtOk  = dht.read();
    bool soilOk = (soil.readPercent() >= 0.0f);

    if (dhtOk) {
        envData.temperature_c     = dht.temperature();
        envData.humidity_pct      = dht.humidity();
    }

    envData.soil_moisture_pct = soil.readPercent();
    envData.light_lux         = ldr.readLux();
    envData.battery_voltage_v = voltage.readVolts();
    envData.timestamp_ms      = millis();

    // Mark fault only if DHT fails (primary sensor) OR soil is unreadable
    envData.sensor_fault = (!dhtOk || !soilOk);

    if (envData.sensor_fault) {
        LOG_W("MAIN", "Sensor fault — dht=%d soil=%d", dhtOk, soilOk);
    }

    // === SENSOR DATA (JSON) — for serial bridge consumption ===
    LOG_I("SENSOR", "JSON|{\"temp\":%.1f,\"hum\":%.1f,\"soil\":%.1f,\"light\":%.0f,\"batt\":%.2f,\"ts\":%lu}",
        envData.temperature_c,
        envData.humidity_pct,
        envData.soil_moisture_pct,
        envData.light_lux,
        envData.battery_voltage_v,
        envData.timestamp_ms
    );

    return !envData.sensor_fault;
}

static void heartbeat() {
    if (millis() - tLED < 500) return;
    tLED    = millis();
    ledState = !ledState;
    digitalWrite(PIN_STATUS_LED, ledState);
}

// =============================================================================
// setup()
// =============================================================================

void setup() {
    // ── Serial ────────────────────────────────────────────────────────────────
    Logger::begin(115200);
    LOG_I("MAIN", "=== Aero-Dome %s (%s %s) ===", FW_VERSION, FW_BUILD_DATE, FW_BUILD_TIME);
    LOG_I("MAIN", "Device: %s", DEVICE_ID);

    // ── Hardware Watchdog ─────────────────────────────────────────────────────
    // Reboots ESP32 if loop() hangs > WATCHDOG_TIMEOUT_MS
    esp_task_wdt_init(WATCHDOG_TIMEOUT_MS / 1000, true);
    esp_task_wdt_add(NULL);   // Register current (main) task
    LOG_I("MAIN", "Watchdog armed (%d s)", WATCHDOG_TIMEOUT_MS / 1000);

    // ── GPIO ──────────────────────────────────────────────────────────────────
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    // ── Sensors ───────────────────────────────────────────────────────────────
    dht.begin();
    soil.begin();
    ldr.begin();
    voltage.begin();

    // DHT22 needs 2 s after power-on before first reliable read
    LOG_I("MAIN", "Waiting for DHT22 stabilisation...");
    delay(2000);
    esp_task_wdt_reset();

    // ── Actuators ─────────────────────────────────────────────────────────────
    vent.begin();
    pump.begin();

    // ── Controller ────────────────────────────────────────────────────────────
    controller.begin();

    // ── Connectivity ──────────────────────────────────────────────────────────
    bool connected = watchtower.begin();
    if (!connected) {
        LOG_W("MAIN", "Running in offline mode — readings will be cached");
    }

    // ── Initial Sensor Read ───────────────────────────────────────────────────
    readAllSensors();

    LOG_I("MAIN", "Setup complete. Entering main loop.");
    esp_task_wdt_reset();
}

// =============================================================================
// loop()
// =============================================================================

void loop() {
    // Always reset WDT first — proves loop is alive
    esp_task_wdt_reset();

    uint32_t now = millis();

    // ── Heartbeat LED ─────────────────────────────────────────────────────────
    heartbeat();

    // ── Sensor read tick ──────────────────────────────────────────────────────
    if (now - tSensor >= SENSOR_READ_INTERVAL_MS) {
        tSensor = now;
        readAllSensors();
    }

    // ── Control loop tick ─────────────────────────────────────────────────────
    if (now - tControl >= CONTROL_LOOP_INTERVAL_MS) {
        tControl = now;
        controller.update(envData);
    }

    // ── Watchtower comms tick ────────────────────────────────────────────────
    watchtower.run();   // WiFi keepalive
    if (now - tWatchtower >= BLYNK_PUSH_INTERVAL_MS) {
        tWatchtower = now;
        watchtower.push(
            envData,
            vent.currentAngle(),
            pump.isActive(),
            controller.alertFlags()
        );
    }

    // ── Daily pump counter reset (simple 24 h rollover) ───────────────────────
    // millis() overflows every ~49 days — acceptable for this use case.
    static uint32_t tDailyReset = 0;
    if (now - tDailyReset >= 86400000UL) {   // 24 h in ms
        tDailyReset = now;
        pump.resetDailyCounter();
        LOG_I("MAIN", "Daily counters reset");
    }
}
