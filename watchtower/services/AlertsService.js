/**
 * Alerts Service — Business logic for alert management
 */

const Alert = require('../models/Alert');
const Device = require('../models/Device');
const logger = require('../config/logger');

class AlertsService {
    constructor(wsManager) {
        this.wsManager = wsManager;
    }

    async createAlert(deviceId, alertData) {
        try {
            const alert = await Alert.create(deviceId, alertData);

            // Broadcast alert to WebSocket clients
            this.wsManager.broadcast('alert', {
                device_id: deviceId,
                ...alert
            });

            return alert;
        } catch (err) {
            logger.error('Failed to create alert', { error: err.message, deviceId });
            throw err;
        }
    }

    async getActiveAlerts(deviceId) {
        try {
            return await Alert.getActive(deviceId);
        } catch (err) {
            logger.error('Failed to get active alerts', { error: err.message, deviceId });
            throw err;
        }
    }

    async resolveAlert(alertId) {
        try {
            await Alert.resolve(alertId);
            logger.info(`Alert resolved: ${alertId}`);
        } catch (err) {
            logger.error('Failed to resolve alert', { error: err.message, alertId });
            throw err;
        }
    }

    async setThreshold(deviceId, metric, minValue, maxValue) {
        try {
            await Alert.setThreshold(deviceId, metric, minValue, maxValue);
            logger.info(`Threshold configured for ${deviceId}/${metric}`);
            
            // Broadcast threshold change
            this.wsManager.broadcast('threshold_updated', {
                device_id: deviceId,
                metric,
                min_value: minValue,
                max_value: maxValue
            });
        } catch (err) {
            logger.error('Failed to set threshold', { error: err.message, deviceId, metric });
            throw err;
        }
    }

    async getThresholds(deviceId) {
        try {
            return await Alert.getThresholds(deviceId);
        } catch (err) {
            logger.error('Failed to get thresholds', { error: err.message, deviceId });
            throw err;
        }
    }
}

module.exports = AlertsService;
