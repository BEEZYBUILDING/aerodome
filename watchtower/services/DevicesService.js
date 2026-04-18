/**
 * Devices Service — Business logic for device management
 */

const Device = require('../models/Device');
const logger = require('../config/logger');

class DevicesService {
    constructor(wsManager) {
        this.wsManager = wsManager;
    }

    async registerDevice(deviceData) {
        try {
            const device = await Device.create(deviceData);
            
            // Broadcast device registration
            this.wsManager.broadcast('device_registered', device);
            
            logger.info(`Device registered: ${device.id}`);
            return device;
        } catch (err) {
            logger.error('Failed to register device', { error: err.message });
            throw err;
        }
    }

    async getDevice(deviceId) {
        try {
            return await Device.findById(deviceId);
        } catch (err) {
            logger.error('Failed to get device', { error: err.message, deviceId });
            throw err;
        }
    }

    async getAllDevices() {
        try {
            return await Device.findAll();
        } catch (err) {
            logger.error('Failed to get devices', { error: err.message });
            throw err;
        }
    }

    async updateDevice(deviceId, updateData) {
        try {
            const device = await Device.update(deviceId, updateData);
            
            // Broadcast device update
            this.wsManager.broadcast('device_updated', device);
            
            return device;
        } catch (err) {
            logger.error('Failed to update device', { error: err.message, deviceId });
            throw err;
        }
    }

    async updateStatus(deviceId, status) {
        try {
            const device = await Device.updateStatus(deviceId, status);
            
            // Broadcast status change
            this.wsManager.broadcast('device_status_changed', {
                device_id: deviceId,
                status
            });
            
            return device;
        } catch (err) {
            logger.error('Failed to update status', { error: err.message, deviceId, status });
            throw err;
        }
    }

    async deleteDevice(deviceId) {
        try {
            await Device.delete(deviceId);
            
            // Broadcast device deletion
            this.wsManager.broadcast('device_deleted', { device_id: deviceId });
            
            logger.info(`Device deleted: ${deviceId}`);
        } catch (err) {
            logger.error('Failed to delete device', { error: err.message, deviceId });
            throw err;
        }
    }

    async getDeviceHealth(deviceId, hoursWindow = 24) {
        try {
            const device = await Device.findById(deviceId);
            if (!device) return null;

            const lastSeen = new Date(device.last_seen);
            const now = new Date();
            const minutesSinceUpdate = (now - lastSeen) / 60000;

            return {
                device_id: deviceId,
                status: device.status,
                last_seen: device.last_seen,
                minutes_since_update: Math.round(minutesSinceUpdate),
                is_responsive: minutesSinceUpdate < 5 // Consider responsive if updated within 5 min
            };
        } catch (err) {
            logger.error('Failed to get device health', { error: err.message, deviceId });
            throw err;
        }
    }
}

module.exports = DevicesService;
