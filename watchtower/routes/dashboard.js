/**
 * Dashboard Routes — Serve dashboard HTML and utilities
 */

const express = require('express');
const path = require('path');
const router = express.Router();
const logger = require('../config/logger');

module.exports = function(services) {
    // Serve main dashboard
    router.get('/', (req, res) => {
        res.sendFile(path.join(__dirname, '../public/index.html'));
    });

    // Serve static files (CSS, JS, images)
    router.use(express.static(path.join(__dirname, '../public')));

    return router;
};
