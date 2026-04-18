#pragma once
// =============================================================================
// blynk_comms.h — Blynk IoT Dashboard Communication
// =============================================================================
// Handles:
//  - WiFi connection with retry + exponential backoff
//  - Blynk connection with reconnect guard
//  - Periodic sensor data push (non-blocking)
//  - Inbound virtual pin handlers (setpoint, manual pump, alert ack)
//  - Notification rate-limiting (prevents alert spam)
// =============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <esp_task_wdt.h>

// Blynk must be configured BEFORE its header is included
#define BLYNK_TEMPLATE_ID   "TMPL_AERODOME"   // Replace from Blynk console
#define BLYNK_TEMPLATE_NAME "Aero-Dome"
#define BLYNK_PRINT         Serial

#include <BlynkSimpleEsp32.h>
#include "../../include/config.h"
#include "../../include/types.h"
#include "../../include/secrets.h"
#include "../utils/logger.h"

// Forward declarations — implemented by main.cpp callback registrations
extern void onRemoteSetpoint(float value);
extern void onManualPump(bool active);

// ─── Module-level state (file scope — not exposed globally) ──────────────────
namespace {
    uint32_t _lastPush       = 0;
    uint32_t _lastAlert      = 0;
    uint8_t  _lastAlertFlags = Alert::NONE;

    constexpr uint32_t ALERT_COOLDOWN_MS = 60000;  // Max 1 alert/min per type
    constexpr uint8_t  WIFI_MAX_RETRIES  = 2;     // Quick fail to offline mode (hardware issue)
}

// ─── Blynk virtual pin handlers ──────────────────────────────────────────────

BLYNK_WRITE(VPIN_TEMP_SETPOINT) {
    float sp = param.asFloat();
    sp = constrain(sp, 15.0f, 40.0f);  // Guard against absurd remote values
    LOG_I("BLYNK", "Remote setpoint → %.1f°C", sp);
    onRemoteSetpoint(sp);
}

BLYNK_WRITE(VPIN_MANUAL_PUMP) {
    bool pressed = (param.asInt() == 1);
    LOG_I("BLYNK", "Manual pump button → %s", pressed ? "ON" : "OFF");
    onManualPump(pressed);
}

BLYNK_CONNECTED() {
    LOG_I("BLYNK", "Connected to Blynk cloud");
    // Sync remote widget state on reconnect
    Blynk.syncVirtual(VPIN_TEMP_SETPOINT);
}

// ─── Public API ──────────────────────────────────────────────────────────────

class BlynkComms {
public:
    // Call once in setup() — blocks until WiFi connects or retries exhausted
    bool begin() {
        LOG_I("BLYNK", "Connecting to WiFi SSID: %s", WIFI_SSID);
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

        uint8_t  retries = 0;
        uint32_t delay_ms = 500;

        while (WiFi.status() != WL_CONNECTED && retries < WIFI_MAX_RETRIES) {
            // Split delay into 100ms chunks to allow watchdog resets
            uint32_t end_time = millis() + delay_ms;
            while (millis() < end_time) {
                delay(100);
                esp_task_wdt_reset();  // Reset watchdog during WiFi connection
            }
            delay_ms = min(delay_ms * 2, (uint32_t)8000);  // Exponential backoff
            retries++;
            LOG_I("BLYNK", "WiFi attempt %d/%d ...", retries, WIFI_MAX_RETRIES);
        }

        if (WiFi.status() != WL_CONNECTED) {
            LOG_E("BLYNK", "WiFi failed — running in offline mode");
            _online = false;
            return false;
        }

        LOG_I("BLYNK", "WiFi connected  IP=%s", WiFi.localIP().toString().c_str());

        Blynk.config(BLYNK_AUTH_TOKEN, BLYNK_SERVER, BLYNK_PORT);
        Blynk.connect(5000);  // 5 s timeout
        _online = Blynk.connected();

        LOG_I("BLYNK", "Blynk %s", _online ? "connected" : "offline");
        return _online;
    }

    // Call every loop() — handles keepalive and message processing
    void run() {
        if (_online) Blynk.run();
    }

    // Push sensor readings to dashboard at configured interval
    void push(const EnvironmentData& env,
              uint8_t ventAngle,
              bool    pumpActive,
              uint8_t alertFlags)
    {
        if (!_online) return;
        if (millis() - _lastPush < BLYNK_PUSH_INTERVAL_MS) return;
        _lastPush = millis();

        Blynk.virtualWrite(VPIN_TEMPERATURE, env.temperature_c);
        Blynk.virtualWrite(VPIN_HUMIDITY,    env.humidity_pct);
        Blynk.virtualWrite(VPIN_SOIL,        env.soil_moisture_pct);
        Blynk.virtualWrite(VPIN_VOLTAGE,     env.battery_voltage_v);
        Blynk.virtualWrite(VPIN_VENT_ANGLE,  ventAngle);
        Blynk.virtualWrite(VPIN_PUMP_STATUS, pumpActive ? 1 : 0);

        LOG_D("BLYNK", "Dashboard pushed T=%.1f H=%.1f S=%.1f V=%.2f",
              env.temperature_c, env.humidity_pct,
              env.soil_moisture_pct, env.battery_voltage_v);

        // Send alert notification — rate-limited per flag
        _sendAlerts(alertFlags);
    }

    bool isOnline() const { return _online; }

private:
    bool _online = false;

    void _sendAlerts(uint8_t flags) {
        if (flags == Alert::NONE) return;
        if (millis() - _lastAlert < ALERT_COOLDOWN_MS) return;

        // Build a single composite alert string
        char msg[128] = {};
        uint8_t pos = 0;

        if (flags & Alert::LOW_MOISTURE) {
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Low soil moisture! ");
        }
        if (flags & Alert::HIGH_TEMP) {
            pos += snprintf(msg + pos, sizeof(msg) - pos, "High temperature! ");
        }
        if (flags & Alert::LOW_BATTERY) {
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Low battery! ");
        }
        if (flags & Alert::SENSOR_FAIL) {
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Sensor fault detected.");
        }

        if (pos > 0) {
            Blynk.logEvent("dome_alert", msg);
            _lastAlert = millis();
            LOG_W("BLYNK", "Alert sent: %s", msg);
        }
    }
};
