/**
 * Database Configuration & Connection
 */

const sqlite3 = require('sqlite3').verbose();
const sqlite = require('sqlite');
const path = require('path');
const logger = require('./logger');

let db = null;

const dbConfig = {
    filename: process.env.DB_PATH || path.join(__dirname, '../data/watchtower.db'),
    driver: sqlite3.Database
};

const initialize = async () => {
    try {
        db = await sqlite.open(dbConfig);
        
        // Enable foreign keys
        await db.exec('PRAGMA foreign_keys = ON');
        
        // Create tables
        await createTables();
        
        logger.info('Database connection established');
        return db;
    } catch (err) {
        logger.error('Database initialization failed', { error: err.message });
        throw err;
    }
};

const createTables = async () => {
    if (!db) throw new Error('Database not initialized');

    // Devices table
    await db.exec(`
        CREATE TABLE IF NOT EXISTS devices (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            model TEXT,
            mac_address TEXT UNIQUE,
            location TEXT,
            firmware_version TEXT,
            last_seen DATETIME,
            status TEXT DEFAULT 'offline',
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            updated_at DATETIME DEFAULT CURRENT_TIMESTAMP
        )
    `);

    // Sensor readings table
    await db.exec(`
        CREATE TABLE IF NOT EXISTS readings (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            device_id TEXT NOT NULL,
            temperature REAL,
            humidity REAL,
            soil_moisture REAL,
            light_lux INTEGER,
            battery_voltage REAL,
            sensor_fault BOOLEAN DEFAULT 0,
            timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (device_id) REFERENCES devices(id) ON DELETE CASCADE
        )
    `);

    // Create index for faster queries
    await db.exec(`
        CREATE INDEX IF NOT EXISTS idx_readings_device_timestamp 
        ON readings(device_id, timestamp DESC)
    `);

    // Alerts table
    await db.exec(`
        CREATE TABLE IF NOT EXISTS alerts (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            device_id TEXT NOT NULL,
            alert_type TEXT NOT NULL,
            severity TEXT DEFAULT 'warning',
            message TEXT,
            is_active BOOLEAN DEFAULT 1,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            resolved_at DATETIME,
            FOREIGN KEY (device_id) REFERENCES devices(id) ON DELETE CASCADE
        )
    `);

    // Alert thresholds table
    await db.exec(`
        CREATE TABLE IF NOT EXISTS alert_thresholds (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            device_id TEXT NOT NULL,
            metric TEXT NOT NULL,
            min_value REAL,
            max_value REAL,
            enabled BOOLEAN DEFAULT 1,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (device_id) REFERENCES devices(id) ON DELETE CASCADE,
            UNIQUE(device_id, metric)
        )
    `);

    // Control commands table
    await db.exec(`
        CREATE TABLE IF NOT EXISTS commands (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            device_id TEXT NOT NULL,
            command_type TEXT NOT NULL,
            parameters TEXT,
            status TEXT DEFAULT 'pending',
            executed_at DATETIME,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (device_id) REFERENCES devices(id) ON DELETE CASCADE
        )
    `);

    logger.info('Database tables created/verified');
};

const getDb = () => {
    if (!db) {
        throw new Error('Database not initialized. Call initialize() first.');
    }
    return db;
};

const close = async () => {
    if (db) {
        await db.close();
        db = null;
        logger.info('Database connection closed');
    }
};

module.exports = {
    initialize,
    getDb,
    close,
    dbConfig
};
