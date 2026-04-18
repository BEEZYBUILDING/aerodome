# Aero-Dome Firmware

**Version:** 1.0.0 | **Target:** ESP32 DevKit (30-pin) | **Framework:** Arduino / PlatformIO

> Autonomous, bio-inspired plant microclimate controller. Closed-loop PID temperature regulation, threshold-based irrigation, wind-assisted battery charging, and live Blynk IoT dashboard.

---

## Table of Contents

1. [Project Structure](#project-structure)
2. [Hardware Requirements](#hardware-requirements)
3. [Wiring Reference](#wiring-reference)
4. [First-Time Setup](#first-time-setup)
5. [Sensor Calibration](#sensor-calibration)
6. [PID Tuning Guide](#pid-tuning-guide)
7. [Blynk Dashboard Setup](#blynk-dashboard-setup)
8. [Build & Flash](#build--flash)
9. [Control Logic Reference](#control-logic-reference)
10. [Security Notes](#security-notes)
11. [Troubleshooting](#troubleshooting)
12. [Field Testing Checklist](#field-testing-checklist)

---

## Project Structure

```
aero-dome/
├── include/
│   ├── config.h          ← ALL tunable parameters (pins, thresholds, PID)
│   ├── secrets.h         ← WiFi + Blynk credentials (NOT committed to git)
│   └── types.h           ← Shared structs and enums
├── src/
│   ├── main.cpp          ← setup(), loop(), WDT, tick scheduling
│   ├── utils/
│   │   └── logger.h      ← Levelled serial logger (DEBUG stripped in release)
│   ├── sensors/
│   │   ├── dht22.h/.cpp  ← Temperature + humidity with fault counting
│   │   ├── soil.h/.cpp   ← Capacitive moisture with 8-sample rolling average
│   │   ├── ldr.h         ← Light intensity (informational)
│   │   └── voltage.h     ← Battery voltage divider with smoothing
│   ├── actuators/
│   │   ├── vent.h        ← Servo via LEDC PWM (no jitter, WiFi-safe)
│   │   └── pump.h        ← Relay driver with state machine + safety limits
│   ├── control/
│   │   ├── pid.h         ← PID wrapper (Arduino PID library)
│   │   └── controller.h  ← Priority-based decision engine
│   └── comms/
│       └── blynk_comms.h ← WiFi connect, push, alerts, remote handlers
├── .gitignore            ← secrets.h excluded
└── platformio.ini        ← Release + debug build profiles
```

---

## Hardware Requirements

| Component | Specification | Notes |
|---|---|---|
| ESP32 DevKit | 30-pin, 240 MHz dual-core | Any standard ESP32 DevKit works |
| DHT22 | AM2302 | Pull-up 10kΩ on data line |
| Capacitive soil sensor | v1.2 or v2.0 | Do NOT use resistive — it corrodes |
| LDR + 10kΩ resistor | GL5516 or equivalent | Voltage divider to ADC pin |
| Voltage sensor module | Resistor divider (R1=30kΩ, R2=7.5kΩ) | Ratio = 5.0 — change config if different |
| Servo | SG90 or MG90S | MG90S preferred — metal gears hold position |
| Relay module | 5V single-channel, active LOW | Opto-isolated preferred |
| Water pump | 3–5V mini submersible | Rated current < 500 mA |
| DC motor (turbine) | RF-300 or similar | Used as generator |
| Bridge rectifier | W10M or 4× 1N4007 | Converts turbine AC to DC |
| Electrolytic capacitor | 470 µF 16V | Smooths rectifier output |
| TP4056 module | With protection circuit | Charges LiPo from rectified turbine output |
| LiPo battery | 2S 7.4V, 2000+ mAh | Or 18650 cells in 2S configuration |
| LM2596 buck converter | Adjustable, set to 5.0V | Powers ESP32 + servo from battery |
| 5V regulator | AMS1117-5.0 | For servo separate from ESP32 3.3V rail |

---

## Wiring Reference

### ESP32 Pin Map

```
ESP32 Pin   │ Connected To              │ Notes
────────────┼───────────────────────────┼─────────────────────────────────────
GPIO 4      │ DHT22 data                │ 10kΩ pull-up to 3.3V
GPIO 34     │ LDR voltage divider out   │ ADC input only — no digital output
GPIO 35     │ Soil sensor AOUT          │ ADC input only
GPIO 36     │ Voltage divider out       │ ADC input only (VP pin)
GPIO 13     │ Servo signal              │ 3.3V PWM — servo power from 5V rail
GPIO 12     │ Relay IN                  │ Active LOW — 3.3V logic works
GPIO 2      │ Onboard LED               │ Heartbeat indicator
3.3V / GND  │ DHT22, LDR divider        │
5V  / GND   │ Servo, Relay VCC          │ From buck converter, NOT ESP32 5V pin
```

### LDR Voltage Divider

```
3.3V ──── LDR ──── GPIO34 ──── 10kΩ ──── GND
```

### Voltage Divider (Battery Monitor)

```
Battery+ ──── 30kΩ ──── GPIO36 ──── 7.5kΩ ──── GND
                                ↑
                         Sense point
                    (max 3.3V at full battery)
```

> **Safety:** At BATT_FULL_V = 8.4V, the sense point = 8.4 × 7.5/(30+7.5) = **1.68V** — well within ESP32 ADC range.

### Wind Turbine → Battery Circuit

```
DC Motor (turbine) ──→ Bridge Rectifier ──→ 470µF Cap ──→ TP4056 IN
                                                           TP4056 OUT ──→ Battery
                                                           Battery ──→ LM2596 (5V)
                                                           LM2596 ──→ ESP32 Vin
```

---

## First-Time Setup

### 1. Install PlatformIO

```bash
pip install platformio
# or install the PlatformIO IDE extension for VS Code
```

### 2. Clone and configure credentials

```bash
git clone <your-repo>
cd aero-dome

# Copy the secrets template and fill in your credentials
cp include/secrets.h.template include/secrets.h
nano include/secrets.h
```

Fill in:
```cpp
#define WIFI_SSID       "your_network_name"
#define WIFI_PASSWORD   "your_password"
#define BLYNK_AUTH_TOKEN  "token_from_blynk_console"
```

### 3. Verify secrets are gitignored

```bash
git status   # secrets.h must NOT appear here
```

### 4. Flash

```bash
pio run -e release --target upload
pio device monitor    # View serial logs
```

---

## Sensor Calibration

### Soil Sensor (Critical — do this before first plant test)

The raw ADC values for dry and saturated soil vary by sensor batch and soil type. You must calibrate in-field.

**Procedure:**

1. Flash with debug build: `pio run -e debug --target upload`
2. Open serial monitor at 115200 baud
3. Place sensor in **completely dry** soil — note the raw ADC value printed → set `SOIL_RAW_DRY` in `config.h`
4. Saturate the soil with water, wait 30 seconds — note the raw ADC value → set `SOIL_RAW_WET`
5. Re-flash release build

```
[   1234][INF][SOIL] raw=3150  moisture=0.0%    ← dry value → set SOIL_RAW_DRY 3150
[   2345][INF][SOIL] raw=1380  moisture=100.0%  ← wet value → set SOIL_RAW_WET 1380
```

### Voltage Divider Calibration

1. Measure actual battery voltage with a multimeter
2. Note the voltage reading printed to serial
3. Adjust `VOLTAGE_DIVIDER_RATIO` in `config.h` to match:
   `ratio = measured_real_V / measured_esp_V`

### LDR (Informational Only)

LDR calibration is optional since light data is dashboard-only (no actuator). Adjust `LDR_RAW_DARK` and `LDR_RAW_BRIGHT` if the lux values on the dashboard look wrong.

---

## PID Tuning Guide

The PID controller drives vent angle based on temperature error. Starting values in `config.h` are conservative — tune during field test day.

### Tuning Procedure (Ziegler-Nichols manual method)

1. Set `PID_KI = 0` and `PID_KD = 0`
2. Increase `PID_KP` slowly until the temperature oscillates steadily (note this as `Ku`)
3. Note the oscillation period in seconds (`Tu`)
4. Calculate: `Kp = 0.6 × Ku`, `Ki = 1.2 × Ku / Tu`, `Kd = 0.075 × Ku × Tu`
5. Re-flash and observe — reduce Ki if oscillation persists

### Symptoms and Fixes

| Symptom | Likely cause | Fix |
|---|---|---|
| Vent oscillates rapidly | Kd too high | Halve Kd |
| Temperature drifts above setpoint | Ki too low | Increase Ki slowly |
| Slow response to temperature changes | Kp too low | Increase Kp by 0.5 steps |
| Consistent overshoot | Kp too high | Reduce Kp by 20% |

---

## Blynk Dashboard Setup

### Create a new device in Blynk Console

1. Log in at [blynk.cloud](https://blynk.cloud)
2. New Template → Name: "Aero-Dome" → Hardware: ESP32 → Connection: WiFi
3. Copy the **Template ID** and **Auth Token** into `secrets.h` and `blynk_comms.h`

### Widget Configuration

| Virtual Pin | Widget Type | Label | Range |
|---|---|---|---|
| V0 | Gauge | Temperature °C | 0–60 |
| V1 | Gauge | Humidity % | 0–100 |
| V2 | Level | Soil Moisture % | 0–100 |
| V3 | Gauge | Battery V | 5–9 |
| V4 | LED | Pump Active | — |
| V5 | Slider | Temp Setpoint °C | 15–40 |
| V6 | Button | Manual Pump | SWITCH mode |
| V7 | Gauge | Vent Angle ° | 0–180 |
| V8 | Notification | Alerts | — |

### Automations (Optional but Recommended)

In Blynk Console → Automations:
- **Low moisture alert:** V2 < 25 → Send notification
- **High temp alert:** V0 > 35 → Send notification
- **Low battery alert:** V3 < 6.8 → Send notification

---

## Build & Flash

```bash
# Install dependencies and build (release)
pio run -e release

# Build and flash
pio run -e release --target upload

# Monitor serial output
pio device monitor --baud 115200 --filter esp32_exception_decoder

# Debug build (verbose logging, no optimisation)
pio run -e debug --target upload

# Clean build artifacts
pio run --target clean
```

---

## Control Logic Reference

### Decision Priority (highest → lowest)

```
1. CRITICAL POWER  battery < 6.4V → close vent, disable pump, minimal ops
2. EMERGENCY TEMP  temp > 38°C    → vent fully open, alert
3. CRITICAL SOIL   soil < 15%     → close vent + activate pump (override thermal)
4. NORMAL SOIL     soil < 30%     → activate pump (thermal continues)
5. PID THERMAL     continuous     → vent angle from PID output
6. HUMIDITY NUDGE  on top of PID  → ±15° vent adjustment for humidity
```

### State Machine: SystemState

```
INITIALISING → NORMAL ↔ LOW_POWER ↔ CRITICAL_POWER
                  ↓
               EMERGENCY (temp > 38°C)
                  ↓
               SENSOR_FAULT (persistent read failures)
```

### Pump Safety Limits

- Max single run: **8 seconds**
- Lockout between runs: **5 minutes**
- Max runs per day: **12**
- Disabled automatically on LOW_POWER or CRITICAL_POWER state

---

## Security Notes

1. **`secrets.h` is gitignored** — never commit WiFi credentials or Blynk tokens
2. **Blynk uses TLS** on port 443 by default — all dashboard traffic is encrypted
3. **Remote setpoint is clamped** to [15°C, 40°C] — malformed Blynk writes cannot set unsafe values
4. **Hardware watchdog** reboots the device if the main loop hangs > 10 seconds
5. **Pump daily run ceiling** prevents remote flooding attack via manual trigger
6. **Relay is active LOW** — power loss defaults the relay to OFF (pump off) — fail-safe

---

## Troubleshooting

| Problem | Check |
|---|---|
| DHT22 always returns NaN | 10kΩ pull-up resistor present? Data pin correct? |
| Soil reads 100% when dry | Sensor wired to power — check AOUT vs VCC |
| Servo jitters | Powering servo from ESP32 3.3V? Move to 5V rail |
| WiFi fails to connect | SSID/password correct? 2.4 GHz network? (ESP32 is 2.4 GHz only) |
| Blynk offline after WiFi connects | Auth token correct? BLYNK_TEMPLATE_ID set? |
| Pump activates then immediately stops | PUMP_ON_DURATION_MS too low in config.h |
| Battery voltage reads wrong | Recalibrate voltage divider ratio |
| ESP32 reboots every 10 seconds | Watchdog trigger — likely sensor blocking call in loop |

---

## Field Testing Checklist

### Day 13 (per sprint plan)

- [ ] Serial monitor open, log level INFO visible
- [ ] DHT22: realistic temperature and humidity values
- [ ] Soil sensor: 0% when probe in air, ~100% when submerged
- [ ] LDR: lux increases when torch shined on it
- [ ] Voltage: matches multimeter reading ±0.1V
- [ ] Servo: moves smoothly from 0° to 180° on temp change
- [ ] Pump: activates when soil threshold crossed, respects lockout
- [ ] Blynk dashboard: all 8 widgets updating
- [ ] Blynk alerts: trigger a low-moisture alert manually
- [ ] Manual pump button on dashboard triggers pump
- [ ] Remote setpoint slider changes PID target (check serial log)
- [ ] Simulate low battery: lower `BATT_LOW_V` temporarily and verify pump disables
- [ ] Watchdog: hold a `delay(15000)` in loop temporarily, confirm reboot

---

## License

MIT — free to use, modify, and present. Attribution appreciated.
