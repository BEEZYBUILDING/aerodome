/**
 * Aero-Dome Watchtower — Real-time IoT Monitoring Server
 * Main application entry point
 */

require('dotenv').config();
const express = require('express');
const http = require('http');
const cors = require('cors');
const compression = require('compression');
const helmet = require('helmet');
const rateLimit = require('express-rate-limit');
const logger = require('./config/logger');
const db = require('./config/database');

// Routes
const apiRoutes = require('./routes/api');
const dashboardRoutes = require('./routes/dashboard');

// Services
const WebSocketManager = require('./services/WebSocketManager');
const ReadingsService = require('./services/ReadingsService');
const AlertsService = require('./services/AlertsService');
const DevicesService = require('./services/DevicesService');
const SerialBridge = require('./services/SerialBridge');

const app = express();
const server = http.createServer(app);

// ─── Middleware ────────────────────────────────────────────────────────────
app.use(helmet());
app.use(compression());
app.use(cors());
app.use(express.json({ limit: '10mb' }));
app.use(express.urlencoded({ limit: '10mb', extended: true }));

// Rate limiting
const limiter = rateLimit({
    windowMs: 15 * 60 * 1000, // 15 minutes
    max: 100 // limit each IP to 100 requests per windowMs
});
app.use('/api/', limiter);

// Request logging
app.use((req, res, next) => {
    logger.info(`${req.method} ${req.path}`, {
        ip: req.ip,
        userAgent: req.get('user-agent')
    });
    next();
});

// ─── Routes ────────────────────────────────────────────────────────────────
// Routes will be mounted after service initialization in initializeApp()

// ─── Health check (before routes, no auth needed)
app.get('/health', (req, res) => {
    res.json({
        status: 'ok',
        timestamp: new Date().toISOString(),
        uptime: process.uptime()
    });
});

// ─── Static Files ──────────────────────────────────────────────────────────
app.use(express.static('public'));

// ─── WebSocket Manager ─────────────────────────────────────────────────────
let wsManager;
let serialBridge;

// ─── Error Handling (must come after routes) ────────────────────────────────
// Will be added during initializeApp after routes are mounted

// ─── Database Initialization ──────────────────────────────────────────────
async function initializeApp() {
    try {
        await db.initialize();
        logger.info('Database initialized successfully');

        // Initialize WebSocket manager
        wsManager = new WebSocketManager(server);
        wsManager.startHealthCheck();

        // Initialize Serial Bridge (for USB-connected ESP32)
        serialBridge = new SerialBridge({
            serialPath: process.env.SERIAL_PATH || '/dev/ttyUSB0',
            serialBaud: parseInt(process.env.SERIAL_BAUD || '115200'),
            deviceId: process.env.DEVICE_ID || 'AERODOME-001',
            watchtowerUrl: `http://localhost:${process.env.PORT || 3000}`
        });
        await serialBridge.connect();
        logger.info('SerialBridge initialized');

        // Initialize services
        const readingsService = new ReadingsService(wsManager);
        const alertsService = new AlertsService(wsManager);
        const devicesService = new DevicesService(wsManager);

        const services = {
            wsManager,
            readingsService,
            alertsService,
            devicesService
        };

        // Mount routes with services
        app.use('/api/v1', apiRoutes(services));
        app.use('/dashboard', dashboardRoutes(services));

        // Error handling middleware (must come AFTER all routes)
        app.use((err, req, res, next) => {
            logger.error('Unhandled error', {
                message: err.message,
                stack: err.stack,
                path: req.path
            });
            res.status(err.status || 500).json({
                error: err.message || 'Internal Server Error',
                status: err.status || 500
            });
        });

        // 404 handler (must come LAST)
        app.use((req, res) => {
            res.status(404).json({ error: 'Not Found' });
        });

        const PORT = process.env.PORT || 3000;
        server.listen(PORT, () => {
            logger.info(`Watchtower listening on port ${PORT}`);
            console.log(`\n🌍 Aero-Dome Watchtower running on http://localhost:${PORT}`);
            console.log(`📊 Dashboard: http://localhost:${PORT}/dashboard`);
            console.log(`🔌 WebSocket: ws://localhost:${PORT}`);
        });
    } catch (err) {
        logger.error('Failed to start application', { error: err.message });
        process.exit(1);
    }
}

// ─── Graceful Shutdown ────────────────────────────────────────────────────
process.on('SIGINT', async () => {
    logger.info('SIGINT received, shutting down gracefully');
    if (serialBridge) await serialBridge.disconnect();
    await db.close();
    process.exit(0);
});

initializeApp();

module.exports = app;
