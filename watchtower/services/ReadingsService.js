/**
 * Readings Service — Business logic for sensor data processing
 */

const Reading = require('../models/Reading');
const Alert = require('../models/Alert');
const Device = require('../models/Device');
const logger = require('../config/logger');

class ReadingsService {
    constructor(wsManager) {
        this.wsManager = wsManager;
    }

    async processReading(deviceId, readingData) {
        try {
            // Save reading to database
            const reading = await Reading.create(deviceId, readingData);

            // Update device last_seen
            await Device.updateStatus(deviceId, 'online');

            // Check alert thresholds
            const alerts = await Alert.checkThresholds(deviceId, readingData);
            for (const alertData of alerts) {
                await Alert.create(deviceId, alertData);
            }

            // Broadcast to WebSocket clients
            this.wsManager.broadcast('reading', {
                device_id: deviceId,
                ...reading
            });

            logger.info(`Reading processed for ${deviceId}`, { 
                temperature: readingData.temperature,
                battery_voltage: readingData.battery_voltage
            });

            return reading;
        } catch (err) {
            logger.error('Failed to process reading', { error: err.message, deviceId });
            throw err;
        }
    }

    async getLatestReading(deviceId) {
        try {
            return await Reading.getLatest(deviceId);
        } catch (err) {
            logger.error('Failed to get latest reading', { error: err.message, deviceId });
            throw err;
        }
    }

    async getReadings(deviceId, hours = 24) {
        try {
            return await Reading.getRange(deviceId, hours);
        } catch (err) {
            logger.error('Failed to get readings', { error: err.message, deviceId, hours });
            throw err;
        }
    }

    async getStats(deviceId, hours = 24) {
        try {
            return await Reading.getStats(deviceId, hours);
        } catch (err) {
            logger.error('Failed to get stats', { error: err.message, deviceId, hours });
            throw err;
        }
    }

    async cleanupOldReadings(daysOld = 90) {
        try {
            const count = await Reading.deleteOldReadings(daysOld);
            logger.info(`Cleaned up ${count} old readings`);
            return count;
        } catch (err) {
            logger.error('Failed to cleanup readings', { error: err.message, daysOld });
            throw err;
        }
    }
}

module.exports = ReadingsService;
