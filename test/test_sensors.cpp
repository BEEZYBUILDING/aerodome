// =============================================================================
// test_sensors.cpp — Unit Tests (PlatformIO Unity framework)
// =============================================================================
// Run with: pio test -e debug
// Tests sensor data validation logic without requiring live hardware.
// =============================================================================

#include <unity.h>
#include <Arduino.h>

// ── Test: Soil percent mapping ────────────────────────────────────────────────

void test_soil_dry_maps_to_zero() {
    // Simulate dry raw ADC value
    float raw = 3200.0f;
    float pct = constrain(
        map(raw, 3200, 1400, 0.0f, 100.0f), 0.0f, 100.0f
    );
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 0.0f, pct);
}

void test_soil_wet_maps_to_hundred() {
    float raw = 1400.0f;
    float pct = constrain(
        map(raw, 3200, 1400, 0.0f, 100.0f), 0.0f, 100.0f
    );
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 100.0f, pct);
}

void test_soil_midpoint() {
    float raw = 2300.0f;
    float pct = constrain(
        map(raw, 3200, 1400, 0.0f, 100.0f), 0.0f, 100.0f
    );
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 50.0f, pct);
}

// ── Test: Voltage divider calculation ─────────────────────────────────────────

void test_voltage_divider_at_full_charge() {
    // 8.4V battery → ADC should read 8.4 / 5.0 = 1.68V → raw ~2093
    float ratio    = 5.0f;
    uint16_t raw   = 2093;
    float adcVolts = (raw / 4095.0f) * 3.3f;
    float batt     = adcVolts * ratio;
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 8.4f, batt);
}

void test_voltage_divider_at_critical() {
    // 6.4V battery → ADC = 6.4 / 5.0 = 1.28V → raw ~1590
    float ratio    = 5.0f;
    uint16_t raw   = 1590;
    float adcVolts = (raw / 4095.0f) * 3.3f;
    float batt     = adcVolts * ratio;
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 6.4f, batt);
}

// ── Test: Temperature sanity bounds ───────────────────────────────────────────

void test_temp_valid_range() {
    float t = 25.0f;
    bool valid = (t >= 10.0f && t <= 60.0f);
    TEST_ASSERT_TRUE(valid);
}

void test_temp_invalid_below_floor() {
    float t = -5.0f;
    bool valid = (t >= 10.0f && t <= 60.0f);
    TEST_ASSERT_FALSE(valid);
}

void test_temp_invalid_above_ceiling() {
    float t = 85.0f;
    bool valid = (t >= 10.0f && t <= 60.0f);
    TEST_ASSERT_FALSE(valid);
}

// ── Test: PID output → servo angle mapping ────────────────────────────────────

void test_pid_max_cooling_maps_to_open() {
    // PID output at minimum (too hot) → vent should be fully open
    float pidOut = -100.0f;
    uint8_t angle = (uint8_t)map(pidOut, -100.0f, 100.0f, 180, 0);
    TEST_ASSERT_EQUAL_UINT8(180, angle);
}

void test_pid_max_heating_maps_to_closed() {
    float pidOut = 100.0f;
    uint8_t angle = (uint8_t)map(pidOut, -100.0f, 100.0f, 180, 0);
    TEST_ASSERT_EQUAL_UINT8(0, angle);
}

void test_pid_neutral_maps_to_mid() {
    float pidOut = 0.0f;
    uint8_t angle = (uint8_t)map(pidOut, -100.0f, 100.0f, 180, 0);
    TEST_ASSERT_UINT8_WITHIN(5, 90, angle);
}

// ── Test: Alert bitmask logic ─────────────────────────────────────────────────

void test_alert_flags_combine_correctly() {
    uint8_t flags = 0x00;
    flags |= 0x01;  // LOW_MOISTURE
    flags |= 0x04;  // LOW_BATTERY
    TEST_ASSERT_TRUE(flags & 0x01);
    TEST_ASSERT_TRUE(flags & 0x04);
    TEST_ASSERT_FALSE(flags & 0x02);  // HIGH_TEMP not set
}

// =============================================================================
// Test Runner
// =============================================================================

void setup() {
    delay(2000);
    UNITY_BEGIN();

    RUN_TEST(test_soil_dry_maps_to_zero);
    RUN_TEST(test_soil_wet_maps_to_hundred);
    RUN_TEST(test_soil_midpoint);

    RUN_TEST(test_voltage_divider_at_full_charge);
    RUN_TEST(test_voltage_divider_at_critical);

    RUN_TEST(test_temp_valid_range);
    RUN_TEST(test_temp_invalid_below_floor);
    RUN_TEST(test_temp_invalid_above_ceiling);

    RUN_TEST(test_pid_max_cooling_maps_to_open);
    RUN_TEST(test_pid_max_heating_maps_to_closed);
    RUN_TEST(test_pid_neutral_maps_to_mid);

    RUN_TEST(test_alert_flags_combine_correctly);

    UNITY_END();
}

void loop() {}
