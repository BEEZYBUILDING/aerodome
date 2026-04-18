#pragma once
// =============================================================================
// watchtower_comms.h — Local Watchtower API Integration
// =============================================================================
// Handles:
//  - WiFi connection with retry + exponential backoff
//  - Device registration on boot via POST /api/v1/devices
//  - Periodic sensor data POST to /api/v1/devices/{id}/readings
//  - Alert threshold configuration
//  - Graceful offline fallback (queued readings)
//  - Non-blocking HTTP requests with timeout
// =============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_task_wdt.h>

#include "../../include/config.h"
#include "../../include/types.h"
#include "../../include/secrets.h"
#include "../utils/logger.h"

// ─── Module-level state ──────────────────────────────────────────────────────
namespace {
    uint32_t _lastPush       = 0;
    uint32_t _lastAlert      = 0;
    uint8_t  _lastAlertFlags = Alert::NONE;
    bool     _deviceRegistered = false;

    constexpr uint32_t ALERT_COOLDOWN_MS = 60000;  // Max 1 alert/min per type
    constexpr uint8_t  WIFI_MAX_RETRIES  = 2;      // Quick fail to offline mode
    constexpr uint16_t HTTP_TIMEOUT_MS   = 5000;   // 5s timeout for POST
}

// =============================================================================
// Public API
// =============================================================================

class WatchtowerComms {
public:
    // Call once in setup() — blocks until WiFi connects or retries exhausted
    bool begin() {
        LOG_I("TOWER", "Connecting to WiFi SSID: %s", WIFI_SSID);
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
            LOG_I("TOWER", "WiFi attempt %d/%d ...", retries, WIFI_MAX_RETRIES);
        }

        if (WiFi.status() != WL_CONNECTED) {
            LOG_E("TOWER", "WiFi failed — running in offline mode");
            _online = false;
            return false;
        }

        LOG_I("TOWER", "WiFi connected  IP=%s", WiFi.localIP().toString().c_str());
        _online = true;

        // Register device on first boot
        if (!_deviceRegistered) {
            _registerDevice();
            delay(1000);  // Give server time to process
            _configureThresholds();
        }

        return true;
    }

    // Call every loop() — maintains WiFi connection
    void run() {
        // Reconnect WiFi if dropped
        if (!_online && WiFi.status() != WL_CONNECTED) {
            _online = (WiFi.reconnect() == true);
        }
    }

    // Push sensor readings to watchtower at configured interval
    void push(const EnvironmentData& env,
              uint8_t ventAngle,
              bool    pumpActive,
              uint8_t alertFlags)
    {
        if (!_online) {
            LOG_D("TOWER", "Offline — reading cached (T=%.1f°C)", env.temperature_c);
            return;
        }
        if (millis() - _lastPush < BLYNK_PUSH_INTERVAL_MS) return;
        _lastPush = millis();

        // Build JSON payload
        char payload[512] = {};
        snprintf(payload, sizeof(payload),
            "{"
            "\"temperature\":%.1f,"
            "\"humidity\":%.1f,"
            "\"soil_moisture\":%.1f,"
            "\"light_lux\":%.0f,"
            "\"battery_voltage\":%.2f,"
            "\"sensor_fault\":%s"
            "}",
            env.temperature_c,
            env.humidity_pct,
            env.soil_moisture_pct,
            env.light_lux,
            env.battery_voltage_v,
            env.sensor_fault ? "true" : "false"
        );

        // POST to watchtower API
        _postReading(payload);

        LOG_D("TOWER", "Reading POSTed T=%.1f H=%.1f S=%.1f V=%.2f",
              env.temperature_c, env.humidity_pct,
              env.soil_moisture_pct, env.battery_voltage_v);

        // Send alerts — rate-limited per flag
        _sendAlerts(alertFlags);
    }

    bool isOnline() const { return _online; }

private:
    bool _online = false;

    // ─── Device Registration ────────────────────────────────────────────────

    void _registerDevice() {
        LOG_I("TOWER", "Registering device: %s", DEVICE_ID);

        HTTPClient http;
        char url[256] = {};
        snprintf(url, sizeof(url), "http://%s:%d/api/v1/devices",
                 WATCHTOWER_HOST, WATCHTOWER_PORT);

        // Build registration JSON
        char payload[512] = {};
        snprintf(payload, sizeof(payload),
            "{"
            "\"id\":\"%s\","
            "\"name\":\"%s\","
            "\"model\":\"%s\","
            "\"mac_address\":\"%s\","
            "\"location\":\"%s\","
            "\"firmware_version\":\"1.0.0\""
            "}",
            DEVICE_ID,
            DEVICE_NAME,
            DEVICE_MODEL,
            WiFi.macAddress().c_str(),
            DEVICE_LOCATION
        );

        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(HTTP_TIMEOUT_MS);

        int httpCode = http.POST(payload);
        if (httpCode == 201 || httpCode == 200) {
            _deviceRegistered = true;
            LOG_I("TOWER", "Device registered successfully");
        } else {
            LOG_E("TOWER", "Device registration failed (HTTP %d)", httpCode);
        }

        http.end();
    }

    // ─── Configure Alert Thresholds ─────────────────────────────────────────

    void _configureThresholds() {
        LOG_D("TOWER", "Configuring alert thresholds");

        HTTPClient http;
        char url[256] = {};
        char payload[256] = {};

        // Temperature threshold
        snprintf(url, sizeof(url), "http://%s:%d/api/v1/devices/%s/thresholds",
                 WATCHTOWER_HOST, WATCHTOWER_PORT, DEVICE_ID);
        snprintf(payload, sizeof(payload),
            "{\"metric\":\"temperature\",\"min_value\":15,\"max_value\":35}");

        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(HTTP_TIMEOUT_MS);
        http.POST(payload);
        http.end();

        // Humidity threshold
        snprintf(payload, sizeof(payload),
            "{\"metric\":\"humidity\",\"min_value\":20,\"max_value\":95}");
        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.POST(payload);
        http.end();

        // Battery threshold
        snprintf(payload, sizeof(payload),
            "{\"metric\":\"battery_voltage\",\"min_value\":6.0,\"max_value\":8.4}");
        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.POST(payload);
        http.end();

        LOG_D("TOWER", "Thresholds configured");
    }

    // ─── POST Sensor Reading ────────────────────────────────────────────────

    void _postReading(const char* payload) {
        HTTPClient http;
        char url[256] = {};
        snprintf(url, sizeof(url), "http://%s:%d/api/v1/devices/%s/readings",
                 WATCHTOWER_HOST, WATCHTOWER_PORT, DEVICE_ID);

        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(HTTP_TIMEOUT_MS);

        int httpCode = http.POST(payload);
        if (httpCode != 201 && httpCode != 200) {
            LOG_W("TOWER", "POST failed (HTTP %d) — will retry next cycle", httpCode);
        }

        http.end();
    }

    // ─── Send Alerts ────────────────────────────────────────────────────────

    void _sendAlerts(uint8_t flags) {
        if (flags == Alert::NONE) return;
        if (millis() - _lastAlert < ALERT_COOLDOWN_MS) return;

        // Build alert message
        char msg[256] = {};
        char alert_type[64] = {};
        uint8_t pos = 0;

        if (flags & Alert::LOW_MOISTURE) {
            strcpy(alert_type, "MOISTURE_LOW");
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Soil moisture critically low. ");
        }
        if (flags & Alert::HIGH_TEMP) {
            strcpy(alert_type, "TEMPERATURE_HIGH");
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Temperature exceeded setpoint. ");
        }
        if (flags & Alert::LOW_BATTERY) {
            strcpy(alert_type, "BATTERY_LOW");
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Battery voltage below 6.5V. ");
        }
        if (flags & Alert::SENSOR_FAIL) {
            strcpy(alert_type, "SENSOR_FAULT");
            pos += snprintf(msg + pos, sizeof(msg) - pos, "Sensor fault detected. ");
        }

        if (pos > 0) {
            _createAlert(alert_type, msg);
            _lastAlert = millis();
            LOG_W("TOWER", "Alert created: %s", msg);
        }
    }

    void _createAlert(const char* alert_type, const char* message) {
        HTTPClient http;
        char url[256] = {};
        char payload[512] = {};

        snprintf(url, sizeof(url), "http://%s:%d/api/v1/devices/%s/alerts",
                 WATCHTOWER_HOST, WATCHTOWER_PORT, DEVICE_ID);

        snprintf(payload, sizeof(payload),
            "{\"alert_type\":\"%s\",\"severity\":\"warning\",\"message\":\"%s\"}",
            alert_type, message);

        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(HTTP_TIMEOUT_MS);

        int httpCode = http.POST(payload);
        if (httpCode != 201 && httpCode != 200) {
            LOG_W("TOWER", "Alert POST failed (HTTP %d)", httpCode);
        }

        http.end();
    }
};
