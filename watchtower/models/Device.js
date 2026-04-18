 /**
 * Device Model — Database operations for IoT devices
 */

const db = require('../config/database');
const logger = require('../config/logger');

class Device {
    static async create(deviceData) {
        const { id, name, model, mac_address, location, firmware_version } = deviceData;
        
        try {
            const database = db.getDb();
            const result = await database.run(
                `INSERT INTO devices (id, name, model, mac_address, location, firmware_version, status)
                 VALUES (?, ?, ?, ?, ?, ?, ?)`,
                [id, name, model, mac_address, location, firmware_version, 'online']
            );
            
            logger.info(`Device created: ${id}`);
            return { id, ...deviceData, status: 'online' };
        } catch (err) {
            logger.error('Failed to create device', { error: err.message, deviceId: id });
            throw err;
        }
    }

    static async findById(deviceId) {
        try {
            const database = db.getDb();
            const device = await database.get(
                'SELECT * FROM devices WHERE id = ?',
                [deviceId]
            );
            return device || null;
        } catch (err) {
            logger.error('Failed to fetch device', { error: err.message, deviceId });
            throw err;
        }
    }

    static async findAll() {
        try {
            const database = db.getDb();
            const devices = await database.all('SELECT * FROM devices ORDER BY created_at DESC');
            return devices || [];
        } catch (err) {
            logger.error('Failed to fetch devices', { error: err.message });
            throw err;
        }
    }

    static async update(deviceId, updateData) {
        try {
            const database = db.getDb();
            const fields = [];
            const values = [];
            
            for (const [key, value] of Object.entries(updateData)) {
                fields.push(`${key} = ?`);
                values.push(value);
            }
            
            fields.push('updated_at = CURRENT_TIMESTAMP');
            values.push(deviceId);
            
            await database.run(
                `UPDATE devices SET ${fields.join(', ')} WHERE id = ?`,
                values
            );
            
            logger.info(`Device updated: ${deviceId}`, { updateData });
            return this.findById(deviceId);
        } catch (err) {
            logger.error('Failed to update device', { error: err.message, deviceId });
            throw err;
        }
    }

    static async updateStatus(deviceId, status) {
        return this.update(deviceId, {
            status,
            last_seen: new Date().toISOString()
        });
    }

    static async delete(deviceId) {
        try {
            const database = db.getDb();
            await database.run('DELETE FROM devices WHERE id = ?', [deviceId]);
            logger.info(`Device deleted: ${deviceId}`);
        } catch (err) {
            logger.error('Failed to delete device', { error: err.message, deviceId });
            throw err;
        }
    }
}

module.exports = Device;
