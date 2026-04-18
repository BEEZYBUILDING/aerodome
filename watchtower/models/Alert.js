/**
 * Alert Model — Database operations for alerts and thresholds
 */

const db = require('../config/database');
const logger = require('../config/logger');

class Alert {
    static async create(deviceId, alertData) {
        const { alert_type, severity, message } = alertData;
        
        try {
            const database = db.getDb();
            const result = await database.run(
                `INSERT INTO alerts (device_id, alert_type, severity, message, is_active)
                 VALUES (?, ?, ?, ?, ?)`,
                [deviceId, alert_type, severity || 'warning', message, 1]
            );
            
            logger.warn(`Alert created for ${deviceId}`, { alert_type, severity, message });
            return { id: result.lastID, device_id: deviceId, ...alertData };
        } catch (err) {
            logger.error('Failed to create alert', { error: err.message, deviceId });
            throw err;
        }
    }

    static async getActive(deviceId) {
        try {
            const database = db.getDb();
            const alerts = await database.all(
                `SELECT * FROM alerts WHERE device_id = ? AND is_active = 1 ORDER BY created_at DESC`,
                [deviceId]
            );
            return alerts || [];
        } catch (err) {
            logger.error('Failed to fetch active alerts', { error: err.message, deviceId });
            throw err;
        }
    }

    static async resolve(alertId) {
        try {
            const database = db.getDb();
            await database.run(
                `UPDATE alerts SET is_active = 0, resolved_at = CURRENT_TIMESTAMP WHERE id = ?`,
                [alertId]
            );
            logger.info(`Alert resolved: ${alertId}`);
        } catch (err) {
            logger.error('Failed to resolve alert', { error: err.message, alertId });
            throw err;
        }
    }

    static async setThreshold(deviceId, metric, minValue, maxValue) {
        try {
            const database = db.getDb();
            await database.run(
                `INSERT OR REPLACE INTO alert_thresholds (device_id, metric, min_value, max_value, enabled)
                 VALUES (?, ?, ?, ?, 1)`,
                [deviceId, metric, minValue, maxValue]
            );
            logger.info(`Threshold set for ${deviceId}/${metric}`, { minValue, maxValue });
        } catch (err) {
            logger.error('Failed to set threshold', { error: err.message, deviceId, metric });
            throw err;
        }
    }

    static async getThresholds(deviceId) {
        try {
            const database = db.getDb();
            const thresholds = await database.all(
                `SELECT * FROM alert_thresholds WHERE device_id = ? AND enabled = 1`,
                [deviceId]
            );
            return thresholds || [];
        } catch (err) {
            logger.error('Failed to fetch thresholds', { error: err.message, deviceId });
            throw err;
        }
    }

    static async checkThresholds(deviceId, reading) {
        try {
            const thresholds = await this.getThresholds(deviceId);
            const alerts = [];

            for (const threshold of thresholds) {
                const metric = threshold.metric;
                const value = reading[metric.toLowerCase().replace('_', '')];

                if (value !== undefined && value !== null) {
                    if ((threshold.min_value !== null && value < threshold.min_value) ||
                        (threshold.max_value !== null && value > threshold.max_value)) {
                        
                        const severity = Math.abs(value - (threshold.min_value || threshold.max_value)) > 5 
                            ? 'critical' 
                            : 'warning';
                        
                        alerts.push({
                            alert_type: `THRESHOLD_${metric}`,
                            severity,
                            message: `${metric} value ${value} exceeds threshold (min: ${threshold.min_value}, max: ${threshold.max_value})`
                        });
                    }
                }
            }

            return alerts;
        } catch (err) {
            logger.error('Failed to check thresholds', { error: err.message, deviceId });
            return [];
        }
    }
}

module.exports = Alert;
