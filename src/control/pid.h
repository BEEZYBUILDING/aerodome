#pragma once
// =============================================================================
// pid.h — PID Controller Wrapper
// =============================================================================
// Thin, type-safe wrapper around the Arduino PID library.
// Provides clamped output, windup guard, and runtime setpoint update.
// =============================================================================

#include <Arduino.h>
// Library: br3ttb/PID (PlatformIO registry ID)
// GitHub fallback: https://github.com/br3ttb/Arduino-PID-Library
// Header ships as PID_v1.h regardless of registry display name
#include <PID_v1.h>
#include "../../include/config.h"
#include "../utils/logger.h"

class PIDController {
public:
    PIDController()
        : _pid(&_input, &_output, &_setpoint,
               PID_KP, PID_KI, PID_KD, REVERSE)
    {}

    void begin(float setpoint) {
        _setpoint = setpoint;
        _pid.SetOutputLimits(PID_OUTPUT_MIN, PID_OUTPUT_MAX);
        _pid.SetSampleTime(CONTROL_LOOP_INTERVAL_MS);
        _pid.SetMode(AUTOMATIC);
        LOG_I("PID", "Started  SP=%.1f  Kp=%.2f Ki=%.2f Kd=%.2f",
              setpoint, PID_KP, PID_KI, PID_KD);
    }

    // Feed current temperature, returns output in [PID_OUTPUT_MIN, PID_OUTPUT_MAX]
    float compute(float currentTemp) {
        _input = currentTemp;
        _pid.Compute();
        LOG_D("PID", "in=%.2f  sp=%.2f  out=%.2f", _input, _setpoint, _output);
        return static_cast<float>(_output);
    }

    void setSetpoint(float sp) {
        _setpoint = constrain(sp, TEMP_MIN_C, TEMP_MAX_C);
        LOG_I("PID", "Setpoint updated → %.1f°C", _setpoint);
    }

    float setpoint() const { return static_cast<float>(_setpoint); }
    float output()   const { return static_cast<float>(_output);   }

    // Retune at runtime (useful for remote dashboard control)
    void retune(double kp, double ki, double kd) {
        _pid.SetTunings(kp, ki, kd);
        LOG_I("PID", "Retuned Kp=%.2f Ki=%.2f Kd=%.2f", kp, ki, kd);
    }

private:
    double _input    = 25.0;
    double _output   = 0.0;
    double _setpoint = TEMP_SETPOINT_C;
    PID    _pid;
    // REVERSE: output goes negative when temp is above setpoint
    // (negative output → open vent to cool)
};
