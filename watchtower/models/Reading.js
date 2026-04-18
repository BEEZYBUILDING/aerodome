/**
 * Reading Model — Database operations for sensor readings
 */

const db = require('../config/database');
const logger = require('../config/logger');

class Reading {
    static async create(deviceId, readingData) {
        const {
            temperature,
            humidity,
            soil_moisture,
            light_lux,
            battery_voltage,
            sensor_fault
        } = readingData;
        
        try {
            const database = db.getDb();
            const result = await database.run(
                `INSERT INTO readings (device_id, temperature, humidity, soil_moisture, light_lux, battery_voltage, sensor_fault)
                 VALUES (?, ?, ?, ?, ?, ?, ?)`,
                [deviceId, temperature, humidity, soil_moisture, light_lux, battery_voltage, sensor_fault ? 1 : 0]
            );
            
            return {
                id: result.lastID,
                device_id: deviceId,
                ...readingData,
                timestamp: new Date().toISOString()
            };
        } catch (err) {
            logger.error('Failed to create reading', { error: err.message, deviceId });
            throw err;
        }
    }

    static async getLatest(deviceId) {
        try {
            const database = db.getDb();
            const reading = await database.get(
                `SELECT * FROM readings WHERE device_id = ? ORDER BY timestamp DESC LIMIT 1`,
                [deviceId]
            );
            return reading || null;
        } catch (err) {
            logger.error('Failed to fetch latest reading', { error: err.message, deviceId });
            throw err;
        }
    }

    static async getRange(deviceId, hours = 24) {
        try {
            const database = db.getDb();
            const readings = await database.all(
                `SELECT * FROM readings 
                 WHERE device_id = ? AND timestamp > datetime('now', ? || ' hours')
                 ORDER BY timestamp ASC`,
                [deviceId, -hours]
            );
            return readings || [];
        } catch (err) {
            logger.error('Failed to fetch reading range', { error: err.message, deviceId, hours });
            throw err;
        }
    }

    static async getStats(deviceId, hours = 24) {
        try {
            const database = db.getDb();
            const stats = await database.get(
                `SELECT 
                    AVG(temperature) as avg_temp,
                    MIN(temperature) as min_temp,
                    MAX(temperature) as max_temp,
                    AVG(humidity) as avg_humidity,
                    AVG(soil_moisture) as avg_soil,
                    AVG(battery_voltage) as avg_battery,
                    COUNT(*) as reading_count
                 FROM readings 
                 WHERE device_id = ? AND timestamp > datetime('now', ? || ' hours')`,
                [deviceId, -hours]
            );
            return stats || {};
        } catch (err) {
            logger.error('Failed to fetch stats', { error: err.message, deviceId, hours });
            throw err;
        }
    }

    static async deleteOldReadings(daysOld) {
        try {
            const database = db.getDb();
            const result = await database.run(
                `DELETE FROM readings WHERE timestamp < datetime('now', ? || ' days')`,
                [-daysOld]
            );
            logger.info(`Deleted old readings older than ${daysOld} days`, { deletedCount: result.changes });
            return result.changes;
        } catch (err) {
            logger.error('Failed to delete old readings', { error: err.message, daysOld });
            throw err;
        }
    }
}

module.exports = Reading;
