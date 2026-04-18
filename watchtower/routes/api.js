/**
 * API Routes — RESTful endpoints for watchtower
 */

const express = require('express');
const router = express.Router();
const logger = require('../config/logger');

module.exports = function(services) {
    // Health check
    router.get('/health', (req, res) => {
        res.json({
            status: 'ok',
            timestamp: new Date().toISOString(),
            wsStats: services.wsManager.getStats()
        });
    });

    // Register new device
    router.post('/devices', async (req, res, next) => {
        try {
            const { id, name, model, mac_address, location, firmware_version } = req.body;
            
            if (!id || !name) {
                return res.status(400).json({ error: 'Missing required fields: id, name' });
            }

            const device = await services.devicesService.registerDevice({
                id,
                name,
                model,
                mac_address,
                location,
                firmware_version
            });

            res.status(201).json(device);
        } catch (err) {
            next(err);
        }
    });

    // Get all devices
    router.get('/devices', async (req, res, next) => {
        try {
            const devices = await services.devicesService.getAllDevices();
            res.json(devices);
        } catch (err) {
            next(err);
        }
    });

    // Get device by ID
    router.get('/devices/:id', async (req, res, next) => {
        try {
            const device = await services.devicesService.getDevice(req.params.id);
            if (!device) {
                return res.status(404).json({ error: 'Device not found' });
            }
            res.json(device);
        } catch (err) {
            next(err);
        }
    });

    // Get device health
    router.get('/devices/:id/health', async (req, res, next) => {
        try {
            const health = await services.devicesService.getDeviceHealth(req.params.id);
            if (!health) {
                return res.status(404).json({ error: 'Device not found' });
            }
            res.json(health);
        } catch (err) {
            next(err);
        }
    });

    // Update device
    router.patch('/devices/:id', async (req, res, next) => {
        try {
            const device = await services.devicesService.updateDevice(req.params.id, req.body);
            res.json(device);
        } catch (err) {
            next(err);
        }
    });

    // Submit sensor reading
    router.post('/devices/:id/readings', async (req, res, next) => {
        try {
            const { temperature, humidity, soil_moisture, light_lux, battery_voltage, sensor_fault } = req.body;
            
            if (temperature === undefined || humidity === undefined) {
                return res.status(400).json({ error: 'Missing required fields: temperature, humidity' });
            }

            const reading = await services.readingsService.processReading(req.params.id, {
                temperature,
                humidity,
                soil_moisture: soil_moisture || null,
                light_lux: light_lux || null,
                battery_voltage: battery_voltage || null,
                sensor_fault: sensor_fault || false
            });

            res.status(201).json(reading);
        } catch (err) {
            next(err);
        }
    });

    // Get latest reading for device
    router.get('/devices/:id/readings/latest', async (req, res, next) => {
        try {
            const reading = await services.readingsService.getLatestReading(req.params.id);
            if (!reading) {
                return res.status(404).json({ error: 'No readings found' });
            }
            res.json(reading);
        } catch (err) {
            next(err);
        }
    });

    // Get readings for device (with range query)
    router.get('/devices/:id/readings', async (req, res, next) => {
        try {
            const hours = parseInt(req.query.hours) || 24;
            const readings = await services.readingsService.getReadings(req.params.id, hours);
            res.json(readings);
        } catch (err) {
            next(err);
        }
    });

    // Get stats for device
    router.get('/devices/:id/stats', async (req, res, next) => {
        try {
            const hours = parseInt(req.query.hours) || 24;
            const stats = await services.readingsService.getStats(req.params.id, hours);
            res.json(stats);
        } catch (err) {
            next(err);
        }
    });

    // Get alerts for device
    router.get('/devices/:id/alerts', async (req, res, next) => {
        try {
            const alerts = await services.alertsService.getActiveAlerts(req.params.id);
            res.json(alerts);
        } catch (err) {
            next(err);
        }
    });

    // Create alert
    router.post('/devices/:id/alerts', async (req, res, next) => {
        try {
            const { alert_type, severity, message } = req.body;
            
            if (!alert_type || !message) {
                return res.status(400).json({ error: 'Missing required fields: alert_type, message' });
            }

            const alert = await services.alertsService.createAlert(req.params.id, {
                alert_type,
                severity,
                message
            });

            res.status(201).json(alert);
        } catch (err) {
            next(err);
        }
    });

    // Resolve alert
    router.patch('/alerts/:id', async (req, res, next) => {
        try {
            await services.alertsService.resolveAlert(req.params.id);
            res.json({ success: true, message: 'Alert resolved' });
        } catch (err) {
            next(err);
        }
    });

    // Set alert threshold
    router.post('/devices/:id/thresholds', async (req, res, next) => {
        try {
            const { metric, min_value, max_value } = req.body;
            
            if (!metric) {
                return res.status(400).json({ error: 'Missing required field: metric' });
            }

            await services.alertsService.setThreshold(req.params.id, metric, min_value, max_value);
            res.status(201).json({ success: true, metric, min_value, max_value });
        } catch (err) {
            next(err);
        }
    });

    // Get thresholds for device
    router.get('/devices/:id/thresholds', async (req, res, next) => {
        try {
            const thresholds = await services.alertsService.getThresholds(req.params.id);
            res.json(thresholds);
        } catch (err) {
            next(err);
        }
    });

    return router;
};
