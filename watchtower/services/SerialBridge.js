/**
 * SerialBridge.js
 * 
 * Listens to ESP32 serial output, parses sensor JSON, and POSTs to watchtower API.
 * This allows the device to populate the dashboard even when WiFi is unavailable.
 * 
 * Expected format from ESP32:
 * [    1234][INF][SENSOR] JSON|{"temp":22.5,"hum":65.3,"soil":42.1,"light":1200.0,"batt":7.45,"ts":1234}
 */

const { SerialPort } = require('serialport');
const { ReadlineParser } = require('@serialport/parser-readline');
const axios = require('axios');
const logger = require('../config/logger');

class SerialBridge {
  constructor(config = {}) {
    this.port = null;
    this.isConnected = false;
    this.deviceId = config.deviceId || 'AERODOME-001';
    this.serialPath = config.serialPath || '/dev/ttyUSB0';
    this.serialBaud = config.serialBaud || 115200;
    this.watchtowerUrl = config.watchtowerUrl || 'http://localhost:3000';
    this.reconnectInterval = config.reconnectInterval || 5000;
    this.parser = null;
    this.reconnectTimer = null;
  }

  async connect() {
    try {
      this.port = new SerialPort({
        path: this.serialPath,
        baudRate: this.serialBaud,
        autoOpen: false,
      });

      await this.port.open();
      logger.info('SerialBridge', `Connected to ${this.serialPath} @ ${this.serialBaud} baud`);
      this.isConnected = true;

      // Setup line parser
      this.parser = this.port.pipe(new ReadlineParser({ delimiter: '\n' }));
      this.parser.on('data', (line) => this._handleLine(line));

      // Handle disconnections
      this.port.on('close', () => {
        logger.warn('SerialBridge', 'Serial port closed, attempting reconnect...');
        this.isConnected = false;
        this._scheduleReconnect();
      });

      this.port.on('error', (err) => {
        logger.error('SerialBridge', `Serial port error: ${err.message}`);
        this.isConnected = false;
        this._scheduleReconnect();
      });

      return true;
    } catch (error) {
      logger.error('SerialBridge', `Failed to connect: ${error.message}`);
      this._scheduleReconnect();
      return false;
    }
  }

  _scheduleReconnect() {
    if (this.reconnectTimer) clearTimeout(this.reconnectTimer);
    this.reconnectTimer = setTimeout(() => this.connect(), this.reconnectInterval);
  }

  _handleLine(line) {
    try {
      // Look for sensor JSON lines: [xxxx][INF][SENSOR] JSON|{...}
      const match = line.match(/\[SENSOR\]\s+JSON\|(\{.*\})/);
      if (!match) return;

      const jsonStr = match[1];
      const data = JSON.parse(jsonStr);

      // Extract values (measurements from ESP32)
      const reading = {
        device_id: this.deviceId,
        temperature: parseFloat(data.temp) || 0,
        humidity: parseFloat(data.hum) || 0,
        soil_moisture: parseFloat(data.soil) || 0,
        light_level: parseFloat(data.light) || 0,
        battery_voltage: parseFloat(data.batt) || 0,
        timestamp: new Date(parseInt(data.ts)).toISOString(),
      };

      // POST to watchtower API
      this._postReading(reading);
    } catch (error) {
      if (process.env.DEBUG_SERIAL) {
        logger.debug('SerialBridge', `Parse error on line: ${line.substring(0, 80)}`);
      }
    }
  }

  async _postReading(reading) {
    try {
      const url = `${this.watchtowerUrl}/api/v1/devices/${reading.device_id}/readings`;
      const response = await axios.post(url, reading, { timeout: 5000 });
      
      if (response.status === 201) {
        logger.debug('SerialBridge', 
          `Posted: temp=${reading.temperature.toFixed(1)}°C hum=${reading.humidity.toFixed(0)}% soil=${reading.soil_moisture.toFixed(0)}%`);
      }
    } catch (error) {
      logger.warn('SerialBridge', `Failed to post reading: ${error.message}`);
    }
  }

  async disconnect() {
    return new Promise((resolve) => {
      if (this.reconnectTimer) clearTimeout(this.reconnectTimer);
      if (!this.port || !this.isConnected) {
        resolve();
        return;
      }

      this.port.close((err) => {
        if (err) logger.error('SerialBridge', `Close error: ${err.message}`);
        this.isConnected = false;
        resolve();
      });
    });
  }

  getStatus() {
    return {
      connected: this.isConnected,
      serialPath: this.serialPath,
      serialBaud: this.serialBaud,
      deviceId: this.deviceId,
    };
  }
}

module.exports = SerialBridge;
