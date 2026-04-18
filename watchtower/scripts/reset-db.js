/**
 * Database Reset Utility - DANGEROUS
 * Clears all data and recreates schema
 * Run with: node scripts/reset-db.js
 */

const path = require('path');
const fs = require('fs');
const db = require('../config/database');
const logger = require('../config/logger');

async function resetDatabase() {
    const dbPath = path.resolve(__dirname, '../watchtower.db');

    try {
        console.log('⚠️  WARNING: This will delete all data!\n');
        console.log('Database file: ' + dbPath);

        if (fs.existsSync(dbPath)) {
            // Backup database first
            const backupPath = dbPath + '.backup-' + Date.now();
            fs.copyFileSync(dbPath, backupPath);
            console.log('💾 Backup created: ' + backupPath);

            // Delete original
            fs.unlinkSync(dbPath);
            console.log('🗑️  Database file deleted\n');
        }

        // Reinitialize
        console.log('🗄️  Reinitializing database...\n');
        await db.initialize();

        logger.info('✅ Database reset successfully');
        console.log('✅ Database reset successfully');
        console.log('   All data cleared, schema recreated\n');

        await db.close();
        process.exit(0);
    } catch (err) {
        console.error('❌ Error: ' + err.message);
        logger.error('Failed to reset database', { error: err.message });
        process.exit(1);
    }
}

// Safety confirmation
const args = process.argv.slice(2);
if (!args.includes('--confirm')) {
    console.log('\n⚠️  To confirm, run: node scripts/reset-db.js --confirm\n');
    process.exit(0);
}

resetDatabase();
