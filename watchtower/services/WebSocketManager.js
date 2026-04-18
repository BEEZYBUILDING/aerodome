/**
 * WebSocket Manager — Real-time sensor data broadcasting
 */

const WebSocket = require('ws');
const logger = require('../config/logger');

class WebSocketManager {
    constructor(server) {
        this.wss = new WebSocket.Server({ server });
        this.clients = new Set();
        this.subscriptions = new Map(); // deviceId -> Set<ws>
        this.messageQueue = [];
        this.maxQueueSize = 1000;
        
        this.wss.on('connection', this.handleConnection.bind(this));
        logger.info('WebSocket server initialized');
    }

    handleConnection(ws) {
        logger.info('Client connected', { clientCount: this.clients.size + 1 });
        this.clients.add(ws);

        // Send buffered messages
        this.messageQueue.forEach(msg => {
            try {
                ws.send(JSON.stringify(msg));
            } catch (err) {
                logger.warn('Failed to send buffered message', { error: err.message });
            }
        });

        ws.on('message', this.handleMessage.bind(this, ws));
        ws.on('close', this.handleDisconnect.bind(this, ws));
        ws.on('error', (err) => {
            logger.error('WebSocket error', { error: err.message });
        });

        // Ping/pong keep-alive
        ws.isAlive = true;
        ws.on('pong', () => { ws.isAlive = true; });
    }

    handleMessage(ws, data) {
        try {
            const message = JSON.parse(data);
            
            if (message.type === 'subscribe') {
                this.subscribe(ws, message.deviceId);
            } else if (message.type === 'unsubscribe') {
                this.unsubscribe(ws, message.deviceId);
            }
        } catch (err) {
            logger.warn('Invalid WebSocket message', { error: err.message });
        }
    }

    subscribe(ws, deviceId) {
        if (!this.subscriptions.has(deviceId)) {
            this.subscriptions.set(deviceId, new Set());
        }
        this.subscriptions.get(deviceId).add(ws);
        logger.debug(`Client subscribed to ${deviceId}`);
    }

    unsubscribe(ws, deviceId) {
        const subs = this.subscriptions.get(deviceId);
        if (subs) {
            subs.delete(ws);
        }
    }

    broadcast(type, data) {
        const message = {
            type,
            data,
            timestamp: new Date().toISOString()
        };

        // Add to queue
        this.messageQueue.push(message);
        if (this.messageQueue.length > this.maxQueueSize) {
            this.messageQueue.shift();
        }

        // Send to subscribed clients
        if (data.device_id && this.subscriptions.has(data.device_id)) {
            const clients = this.subscriptions.get(data.device_id);
            const messageStr = JSON.stringify(message);
            
            clients.forEach(client => {
                if (client.readyState === WebSocket.OPEN) {
                    client.send(messageStr);
                }
            });
        } else {
            // Broadcast to all
            const messageStr = JSON.stringify(message);
            this.clients.forEach(client => {
                if (client.readyState === WebSocket.OPEN) {
                    client.send(messageStr);
                }
            });
        }
    }

    handleDisconnect(ws) {
        this.clients.delete(ws);
        
        // Remove from all subscriptions
        this.subscriptions.forEach(clients => {
            clients.delete(ws);
        });
        
        logger.info('Client disconnected', { clientCount: this.clients.size });
    }

    // Periodic health check
    startHealthCheck(interval = 30000) {
        setInterval(() => {
            this.clients.forEach(ws => {
                if (!ws.isAlive) {
                    ws.terminate();
                    return;
                }
                ws.isAlive = false;
                ws.ping();
            });
        }, interval);
    }

    getStats() {
        return {
            connectedClients: this.clients.size,
            subscriptions: this.subscriptions.size,
            queuedMessages: this.messageQueue.length
        };
    }
}

module.exports = WebSocketManager;
