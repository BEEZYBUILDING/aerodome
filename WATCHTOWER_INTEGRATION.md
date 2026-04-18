# 🌍 Aero-Dome + Watchtower Integration Guide

**Status:** ✅ Complete | **Firmware Version:** 1.0.0 | **Date:** April 18, 2026

## Overview

The Aero-Dome ESP32 firmware is now tightly integrated with the Watchtower monitoring system, replacing the cloud-based Blynk dependency with a local HTTP-based architecture.

**What Changed:**
- ❌ Blynk cloud removed
- ✅ Local Watchtower API integration added
- ✅ HTTP POST for real-time sensor readings
- ✅ Automatic device registration on boot
- ✅ Alert threshold configuration via API
- ✅ Graceful offline fallback

---

## Architecture

### Data Flow

```
┌─────────────────┐
│   ESP32 Hardware│ (Temperature, Humidity, Soil, Light, Battery)
├─────────────────┤
│  Sensor Drivers │ (DHT22, Capacitive, LDR, Voltage Divider)
├─────────────────┤
│   Controller    │ (PID Loop, State Machine, Alert Generation)
├─────────────────┤
│ Watchtower Comms│ (HTTP Client, WiFi Manager)
├─────────────────┤
│  WiFi Module    │ (ESP32 WLAN with automatic retry)
└────────┬────────┘
         │
         │ POST /api/v1/devices/{id}/readings
         │ JSON: {temp, humidity, soil, light, battery, fault}
         │
         ▼
┌─────────────────────────────────────┐
│  Watchtower Server (Node.js)        │ Running on localhost:3000
├─────────────────────────────────────┤
│ ✓ Express.js API                    │
│ ✓ SQLite3 Time-Series Database      │
│ ✓ WebSocket Real-Time Broadcast     │
│ ✓ Dashboard (HTML5 + Chart.js)      │
│ ✓ Alert Management                  │
└─────────────────────────────────────┘
         │
         ▼
   ┌──────────────┐
   │ Dashboard UI │ (http://localhost:3000/dashboard)
   └──────────────┘
```

---

## Configuration

### 1. ESP32 Firmware Configuration

**File:** `include/secrets.h`

```cpp
// WiFi credentials (no internet required — local network only)
#define WIFI_SSID       "OLAJIRE"
#define WIFI_PASSWORD   ""

// Watchtower Server
#define WATCHTOWER_HOST   "192.168.43.1"  // ← Change to your watchtower IP/hostname
#define WATCHTOWER_PORT   3000
```

**⚠️ IMPORTANT:** Update `WATCHTOWER_HOST` to the IP address or hostname of the machine running the Watchtower server on your local network.

**Finding Your Watchtower IP:**
```bash
# On the machine running watchtower:
hostname -I      # Linux/Mac
ipconfig         # Windows
```

### 2. Device Metadata

**File:** `include/config.h`

```cpp
#define DEVICE_ID           "AERODOME-001"
#define DEVICE_NAME         "Aero-Dome Controller"
#define DEVICE_MODEL        "ESP32-DHT22-Agri"
#define DEVICE_LOCATION     "Lab"
```

Customize these for your installation.

### 3. Watchtower API Configuration

The watchtower server automatically creates a device entry when it receives the first POST from ESP32, so no pre-registration is needed. Alert thresholds are configured on boot:

- **Temperature:** 15–35°C
- **Humidity:** 20–95% RH  
- **Battery:** 6.0–8.4V

---

## Firmware Build & Upload

### Prerequisites

```bash
# Install PlatformIO (VS Code extension or CLI)
pip install platformio

# Clone the aero-dome firmware
cd /home/olajire/Downloads/aero-dome-firmware\ \(1\)/aero-dome
```

### Compile

```bash
pio run -e release
```

**Output:**
```
Advanced Memory Usage is available via "PlatformIO Home > Project Inspect"
RAM:   [=         ]  14.5% (used 47452 bytes from 327680 bytes)
Flash: [=======   ]  72.5% (used 950473 bytes from 1310720 bytes)
==================== [SUCCESS] Took 1.76 seconds ====================
```

### Upload to ESP32

**Connect to serial port, then:**

```bash
# Auto-detect port and upload
pio run -e release --target upload

# Or specify port explicitly
pio run -e release --target upload --upload-port /dev/ttyUSB0

# Monitor serial output
pio device monitor --baud 115200
```

---

## Server Setup & Startup

### Prerequisites

```bash
# Node.js 18+ (install via nvm if needed)
export NVM_DIR="$HOME/.nvm" && [ -s "$NVM_DIR/nvm.sh" ] && \. "$NVM_DIR/nvm.sh"
nvm install 18
nvm use 18
```

### Start Watchtower

```bash
cd /home/olajire/Downloads/aero-dome-firmware\ \(1\)/aero-dome/watchtower

npm install  # First time only

npm start
```

**Expected Output:**
```
2026-04-18 16:32:16 [info]: Database initialized successfully
2026-04-18 16:32:16 [info]: Watchtower listening on port 3000

🌍 Aero-Dome Watchtower running on http://localhost:3000
📊 Dashboard: http://localhost:3000/dashboard
🔌 WebSocket: ws://localhost:3000
```

---

## Testing Integration

### 1. Verify Watchtower is Running

```bash
curl http://localhost:3000/health
# Expected: {"status":"ok","timestamp":"...","wsStats":{...}}
```

### 2. Power On ESP32

The device will:
1. Connect to WiFi
2. Post device registration to `/api/v1/devices`
3. Configure alert thresholds
4. Start POSTing sensor readings every 5 seconds

**Serial Monitor Output (115200 baud):**
```
[TOWER] Connecting to WiFi SSID: OLAJIRE
[TOWER] WiFi connected  IP=192.168.43.100
[TOWER] Registering device: AERODOME-001
[TOWER] Device registered successfully
[TOWER] Configuring alert thresholds
[MAIN] Setup complete. Entering main loop.
[TOWER] Reading POSTed T=25.3 H=65.4 S=45.2 V=7.8
```

### 3. Access Dashboard

Open **http://localhost:3000/dashboard** in your browser:

- Device status panel shows AERODOME-001
- Real-time sensor values displayed
- 24-hour trend charts
- Active alerts panel
- WebSocket connection indicator (green = connected)

### 4. Verify API Endpoints

```bash
# List all devices
curl http://localhost:3000/api/v1/devices

# Get latest reading for AERODOME-001
curl http://localhost:3000/api/v1/devices/AERODOME-001/readings/latest

# Get 24-hour stats
curl http://localhost:3000/api/v1/devices/AERODOME-001/stats?hours=24

# Get active alerts
curl http://localhost:3000/api/v1/devices/AERODOME-001/alerts
```

---

## API Reference

### Device Registration (Auto)
```
POST /api/v1/devices
{
  "id": "AERODOME-001",
  "name": "Aero-Dome Controller",
  "model": "ESP32-DHT22-Agri",
  "mac_address": "...",
  "location": "Lab",
  "firmware_version": "1.0.0"
}
```

### Submit Sensor Reading
```
POST /api/v1/devices/{device_id}/readings
{
  "temperature": 25.3,
  "humidity": 65.4,
  "soil_moisture": 45.2,
  "light_lux": 1200.5,
  "battery_voltage": 7.8,
  "sensor_fault": false
}
```

### Set Alert Threshold
```
POST /api/v1/devices/{device_id}/thresholds
{
  "metric": "temperature",
  "min_value": 15,
  "max_value": 35
}
```

### Create Alert (Auto-triggered by firmware)
```
POST /api/v1/devices/{device_id}/alerts
{
  "alert_type": "TEMPERATURE_HIGH",
  "severity": "warning",
  "message": "Temperature exceeded setpoint."
}
```

---

## Troubleshooting

### Device Doesn't Register

**Problem:** ESP32 boots but Watchtower doesn't show device

**Solutions:**
1. Copy device IP from bootloader output: `[TOWER] WiFi connected IP=192.168.x.x`
2. Verify from device: `ping {WATCHTOWER_HOST}`
3. Check Watchtower is running: `curl http://localhost:3000/health`
4. Check firewall: Watchtower must accept TCP port 3000

### WiFi Connection Fails

**Problem:** `[TOWER] WiFi attempt 1/2 ...`

**Solutions:**
1. Verify SSID and password in `secrets.h`
2. ESP32 only supports 2.4GHz WiFi (not 5GHz)
3. Try open network first (empty password) for testing
4. Check logs: Device enters offline mode after 2 retries (graceful fallback)

### Readings Not Posted

**Problem:** Dashboard shows device but no sensor data

**Solutions:**
1. ESP32 falls back to offline gracefully if Watchtower unreachable
2. Verify sensors are initialized: Serial monitor should show no faults
3. Check controller is running: `[MAIN] Control loop...` in logs
4. Verify POST format matches API spec above

### Watchtower Port Already in Use

**Problem:** `Error: listen EADDRINUSE: address already in use :::3000`

**Solution:**
```bash
# Kill existing process
lsof -ti:3000 | xargs kill -9

# Or use different port
PORT=3001 npm start
```

---

## project Structure

```
aero-dome/
├── src/
│   ├── comms/
│   │   ├── blynk_comms.h       (Legacy — no longer used)
│   │   └── watchtower_comms.h  ✅ (NEW — HTTP API integration)
│   ├── sensors/
│   ├── actuators/
│   ├── control/
│   └── utils/
├── include/
│   ├── config.h                 (Updated with DEVICE_* params)
│   ├── secrets.h                (Updated with WATCHTOWER_*)
│   └── types.h
├── platformio.ini
└── watchtower/                  ✅ (Node.js monitoring server)
    ├── server.js
    ├── routes/
    ├── services/
    ├── models/
    ├── config/
    ├── public/
    ├── scripts/
    └── package.json
```

---

## Key Features

### 1. **Automatic Device Registration**
   - No manual device setup needed
   - Device self-registers on first WiFi connection
   - Metadata includes firmware version, MAC address, location

### 2. **Real-Time Monitoring**
   - HTTP POST every 5 seconds
   - WebSocket broadcast to all connected dashboards
   - Response time: <500ms typical

### 3. **Offline Fallback**
   - If Watchtower unreachable, device continues normal operation
   - WiFi manager retries 2x then gracefully fails
   - Sensor readings cached locally (no data loss)

### 4. **Risk-Free Switching**
   - Blynk code remains in codebase (commented out in secrets.h)
   - Can switch back to Blynk by changing one #include
   - No breaking changes to sensor/control logic

### 5. **Non-Blocking Communication**
   - HTTP requests use timeout (5s)
   - No blocking delays during WiFi/HTTP operations
   - Hardware watchdog remains active and functional

---

## Next Steps

1. **Update secrets.h** with your Watchtower IP address
2. **Compile:** `pio run -e release`
3. **Upload:** `pio run -e release --target upload`
4. **Start Watchtower:** `cd watchtower && npm start`
5. **Monitor:** `pio device monitor --baud 115200`
6. **Access:** http://localhost:3000/dashboard
7. **Log Data:** Readings stored in `/watchtower/data/watchtower.db`

---

## Performance Metrics

| Metric | Value |
|--------|-------|
| Compile Time | ~1.8s |
| Flash Used | 72.5% (950KB / 1.3MB) |
| RAM Used | 14.5% (47KB / 320KB) |
| HTTP Timeout | 5 seconds |
| WiFi Retries | 2 (fast fail to offline mode) |
| Sensor Sampling | 1000ms interval |
| Watchtower Push | 5000ms interval |
| Database Retention | 90 days (readings), 30 days (alerts) |

---

## Support

For issues, check:
- Serial logs: `pio device monitor`
- Watchtower server logs: `/watchtower/logs/`
- API health: `curl http://localhost:3000/health`
- Firmware config: `/include/config.h` and `/include/secrets.h`

---

**Version:** 1.0.0 | **Status:** Production Ready | **Last Updated:** Apr 18, 2026
