#pragma once
// =============================================================================
// logger.h — Structured Serial Logger
// =============================================================================
// Provides levelled logging with timestamps.
// In release builds, DEBUG level is compiled out entirely (zero overhead).
// =============================================================================

#include <Arduino.h>

enum class LogLevel : uint8_t {
    DEBUG = 0,
    INFO  = 1,
    WARN  = 2,
    ERROR = 3
};

class Logger {
public:
    static void begin(uint32_t baud = 115200) {
        Serial.begin(baud);
        while (!Serial && millis() < 3000) delay(10);
    }

    static void log(LogLevel level, const char* tag, const char* msg) {
#ifdef RELEASE_BUILD
        if (level == LogLevel::DEBUG) return;  // stripped in release
#endif
        Serial.printf("[%8lu][%s][%s] %s\n",
            millis(), levelStr(level), tag, msg);
    }

    // Printf-style overload — uses stack-allocated buffer (no heap alloc)
    static void logf(LogLevel level, const char* tag, const char* fmt, ...) {
#ifdef RELEASE_BUILD
        if (level == LogLevel::DEBUG) return;
#endif
        char buf[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        log(level, tag, buf);
    }

private:
    static const char* levelStr(LogLevel l) {
        switch (l) {
            case LogLevel::DEBUG: return "DBG";
            case LogLevel::INFO:  return "INF";
            case LogLevel::WARN:  return "WRN";
            case LogLevel::ERROR: return "ERR";
            default:              return "???";
        }
    }
};

// Convenience macros — tag is the calling module name
#define LOG_D(tag, ...)  Logger::logf(LogLevel::DEBUG, tag, __VA_ARGS__)
#define LOG_I(tag, ...)  Logger::logf(LogLevel::INFO,  tag, __VA_ARGS__)
#define LOG_W(tag, ...)  Logger::logf(LogLevel::WARN,  tag, __VA_ARGS__)
#define LOG_E(tag, ...)  Logger::logf(LogLevel::ERROR, tag, __VA_ARGS__)
