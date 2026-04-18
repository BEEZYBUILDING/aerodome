/**
 * Environment Variables & Constants
 */

const path = require('path');

module.exports = {
    // Server
    PORT: process.env.PORT || 3000,
    NODE_ENV: process.env.NODE_ENV || 'development',
    
    // Database
    DB_PATH: process.env.DB_PATH || path.join(__dirname, '../data/watchtower.db'),
    
    // Logging
    LOG_LEVEL: process.env.LOG_LEVEL || 'info',
    LOG_DIR: path.join(__dirname, '../logs'),
    DATA_DIR: path.join(__dirname, '../data'),
    
    // Alert  
    ALERT_CHECK_INTERVAL_MS: 30000, // Check alerts every 30s
    ALERT_HISTORY_DAYS: 30,
    
    // Sensor thresholds (defaults)
    DEFAULT_THRESHOLDS: {
        temperature: { min: 5, max: 45 },
        humidity: { min: 0, max: 100 },
        soil_moisture: { min: 0, max: 100 },
        light_lux: { min: 0, max: 100000 },
        battery_voltage: { min: 3.0, max: 8.4 }
    },
    
    // Data retention
    READINGS_RETENTION_DAYS: 90,
    READINGS_CLEANUP_INTERVAL_MS: 3600000, // Every hour
    
    // WebSocket
    WS_PING_INTERVAL_MS: 30000,
    WS_MESSAGE_QUEUE_SIZE: 1000,
    
    // API
    API_RATE_LIMIT_WINDOW_MS: 15 * 60 * 1000,
    API_RATE_LIMIT_MAX_REQUESTS: 100,
    
    // Device
    DEVICE_OFFLINE_TIMEOUT_MS: 5 * 60 * 1000, // 5 minutes
    DEVICE_CLEANUP_INTERVAL_MS: 3600000 // Every hour
};
