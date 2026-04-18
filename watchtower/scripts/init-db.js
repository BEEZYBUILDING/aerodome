/**
 * Database Initialization Utility
 * Run with: node scripts/init-db.js
 */

const path = require('path');
const db = require('../config/database');
const logger = require('../config/logger');

async function initializeDatabase() {
    try {
        console.log('🗄️  Initializing Aero-Dome Watchtower database...\n');

        await db.initialize();

        logger.info('✅ Database initialized successfully');
        console.log('✅ Database initialized successfully');
        console.log('   Location: ' + path.resolve(__dirname, '../watchtower.db'));
        console.log('\n📊 Tables created:');
        console.log('   - devices');
        console.log('   - readings');
        console.log('   - alerts');
        console.log('   - alert_thresholds');
        console.log('   - commands');
        console.log('   - operations\n');

        await db.close();
        process.exit(0);
    } catch (err) {
        console.error('❌ Error: ' + err.message);
        logger.error('Failed to initialize database', { error: err.message });
        process.exit(1);
    }
}

initializeDatabase();
