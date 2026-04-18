/**
 * Dashboard JavaScript - Real-time monitoring UI
 */

class WatchtowerDashboard {
    constructor() {
        this.apiBase = '/api/v1';
        this.ws = null;
        this.devices = new Map();
        this.selectedDeviceId = null;
        this.chart = null;
        this.init();
    }

    async init() {
        this.connectWebSocket();
        await this.loadDevices();
        this.setupEventListeners();
    }

    connectWebSocket() {
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
        this.ws = new WebSocket(`${protocol}//${window.location.host}`);

        this.ws.onopen = () => {
            this.updateConnectionStatus(true);
            console.log('WebSocket connected');
        };

        this.ws.onmessage = (event) => {
            const message = JSON.parse(event.data);
            this.handleWebSocketMessage(message);
        };

        this.ws.onerror = (error) => {
            console.error('WebSocket error:', error);
            this.notify('WebSocket error', 'error');
        };

        this.ws.onclose = () => {
            this.updateConnectionStatus(false);
            console.log('WebSocket disconnected, reconnecting in 5s...');
            setTimeout(() => this.connectWebSocket(), 5000);
        };
    }

    handleWebSocketMessage(message) {
        switch (message.type) {
            case 'reading':
                this.handleNewReading(message.data);
                break;
            case 'alert':
                this.handleNewAlert(message.data);
                break;
            case 'device_updated':
                this.handleDeviceUpdate(message.data);
                break;
            case 'device_status_changed':
                this.handleStatusChange(message.data);
                break;
        }
    }

    async loadDevices() {
        try {
            const response = await fetch(`${this.apiBase}/devices`);
            const devices = await response.json();
            
            this.devices.clear();
            devices.forEach(device => {
                this.devices.set(device.id, device);
            });

            this.updateDevicesList();
            document.getElementById('deviceCount').textContent = devices.length;

            // Auto-select first device
            if (devices.length > 0 && !this.selectedDeviceId) {
                this.selectDevice(devices[0].id);
            }
        } catch (err) {
            console.error('Failed to load devices:', err);
            this.notify('Failed to load devices', 'error');
        }
    }

    updateDevicesList() {
        const list = document.getElementById('devicesList');
        
        if (this.devices.size === 0) {
            list.innerHTML = '<p class="placeholder">No devices registered</p>';
            return;
        }

        list.innerHTML = Array.from(this.devices.values()).map(device => `
            <div class="device-item ${device.id === this.selectedDeviceId ? 'active' : ''}" 
                 onclick="dashboard.selectDevice('${device.id}')">
                <div class="device-info">
                    <h3>${device.name}</h3>
                    <p>${device.model} • ${device.mac_address}</p>
                </div>
                <div>
                    <span class="device-status ${device.status}"></span>
                    ${device.status}
                </div>
            </div>
        `).join('');

        // Update chart device dropdown
        const select = document.getElementById('chartDevice');
        select.innerHTML = Array.from(this.devices.values()).map(device => `
            <option value="${device.id}">${device.name}</option>
        `).join('');
    }

    async selectDevice(deviceId) {
        this.selectedDeviceId = deviceId;
        this.updateDevicesList();

        // Subscribe to device readings on WebSocket
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            this.ws.send(JSON.stringify({
                type: 'subscribe',
                deviceId: deviceId
            }));
        }

        // Load latest reading
        await this.loadLatestReading(deviceId);
        await this.loadAlerts(deviceId);
        
        // Load and update chart
        await this.loadChartData(deviceId);
    }

    async loadLatestReading(deviceId) {
        try {
            const response = await fetch(`${this.apiBase}/devices/${deviceId}/readings/latest`);
            if (!response.ok) {
                document.getElementById('readingsPanel').innerHTML = 
                    '<p class="placeholder">No readings yet</p>';
                return;
            }

            const reading = await response.json();
            this.updateReadingsPanel(reading);
        } catch (err) {
            console.error('Failed to load latest reading:', err);
        }
    }

    updateReadingsPanel(reading) {
        const panel = document.getElementById('readingsPanel');
        const cards = [];

        if (reading.temperature !== null && reading.temperature !== undefined) {
            cards.push(`
                <div class="reading-card">
                    <div class="label">Temperature</div>
                    <div class="value">${reading.temperature.toFixed(1)}<span class="unit">°C</span></div>
                </div>
            `);
        }

        if (reading.humidity !== null && reading.humidity !== undefined) {
            cards.push(`
                <div class="reading-card">
                    <div class="label">Humidity</div>
                    <div class="value">${reading.humidity.toFixed(1)}<span class="unit">%</span></div>
                </div>
            `);
        }

        if (reading.soil_moisture !== null && reading.soil_moisture !== undefined) {
            cards.push(`
                <div class="reading-card">
                    <div class="label">Soil Moisture</div>
                    <div class="value">${reading.soil_moisture.toFixed(1)}<span class="unit">%</span></div>
                </div>
            `);
        }

        if (reading.light_lux !== null && reading.light_lux !== undefined) {
            cards.push(`
                <div class="reading-card">
                    <div class="label">Light</div>
                    <div class="value">${reading.light_lux.toFixed(0)}<span class="unit">lux</span></div>
                </div>
            `);
        }

        if (reading.battery_voltage !== null && reading.battery_voltage !== undefined) {
            cards.push(`
                <div class="reading-card">
                    <div class="label">Battery</div>
                    <div class="value">${reading.battery_voltage.toFixed(2)}<span class="unit">V</span></div>
                </div>
            `);
        }

        panel.innerHTML = cards.length > 0 ? cards.join('') : '<p class="placeholder">No data available</p>';
    }

    async loadAlerts(deviceId) {
        try {
            const response = await fetch(`${this.apiBase}/devices/${deviceId}/alerts`);
            const alerts = await response.json();
            this.updateAlertsPanel(alerts);
        } catch (err) {
            console.error('Failed to load alerts:', err);
        }
    }

    updateAlertsPanel(alerts) {
        const panel = document.getElementById('alertsList');
        
        if (!alerts || alerts.length === 0) {
            panel.innerHTML = '<p class="placeholder">No active alerts</p>';
            document.getElementById('alertCount').textContent = '0';
            return;
        }

        document.getElementById('alertCount').textContent = alerts.length;

        panel.innerHTML = alerts.map(alert => {
            const time = new Date(alert.created_at).toLocaleString();
            return `
                <div class="alert-item ${alert.severity === 'warning' ? 'warning' : ''}">
                    <div class="alert-info">
                        <h4>${alert.alert_type}</h4>
                        <p>${alert.message}</p>
                        <div class="alert-time">${time}</div>
                    </div>
                    <span class="alert-severity ${alert.severity === 'warning' ? 'warning' : ''}">
                        ${alert.severity || 'warning'}
                    </span>
                </div>
            `;
        }).join('');
    }

    async loadChartData(deviceId) {
        try {
            const response = await fetch(`${this.apiBase}/devices/${deviceId}/readings?hours=24`);
            const readings = await response.json();
            this.updateChart(readings);
        } catch (err) {
            console.error('Failed to load chart data:', err);
        }
    }

    updateChart(readings) {
        const metric = document.getElementById('chartMetric').value;
        const canvas = document.getElementById('trendsChart');
        const ctx = canvas.getContext('2d');

        // Destroy existing chart
        if (this.chart) {
            this.chart.destroy();
        }

        // Process data
        const labels = readings.map(r => {
            const date = new Date(r.timestamp);
            return date.toLocaleTimeString();
        });

        const data = readings.map(r => r[metric] || 0);

        // Create chart
        this.chart = new Chart(ctx, {
            type: 'line',
            data: {
                labels: labels,
                datasets: [{
                    label: metric.replace('_', ' ').toUpperCase(),
                    data: data,
                    borderColor: '#2196F3',
                    backgroundColor: 'rgba(33, 150, 243, 0.1)',
                    borderWidth: 2,
                    fill: true,
                    tension: 0.3,
                    pointRadius: 3,
                    pointBackgroundColor: '#2196F3'
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: true,
                plugins: {
                    legend: {
                        display: true,
                        position: 'top'
                    }
                },
                scales: {
                    y: {
                        beginAtZero: false
                    }
                }
            }
        });
    }

    handleNewReading(data) {
        if (data.device_id === this.selectedDeviceId) {
            this.updateReadingsPanel(data);
            if (this.chart) {
                this.loadChartData(this.selectedDeviceId);
            }
        }
    }

    handleNewAlert(data) {
        this.notify(`Alert: ${data.alert_type}`, 'error');
        if (data.device_id === this.selectedDeviceId) {
            this.loadAlerts(this.selectedDeviceId);
        }
    }

    handleDeviceUpdate(device) {
        this.devices.set(device.id, device);
        this.updateDevicesList();
    }

    handleStatusChange(data) {
        const device = this.devices.get(data.device_id);
        if (device) {
            device.status = data.status;
            this.devices.set(data.device_id, device);
            this.updateDevicesList();
        }
    }

    setupEventListeners() {
        document.getElementById('chartMetric').addEventListener('change', () => {
            if (this.selectedDeviceId) {
                this.loadChartData(this.selectedDeviceId);
            }
        });

        document.getElementById('chartDevice').addEventListener('change', (e) => {
            if (e.target.value) {
                this.selectDevice(e.target.value);
            }
        });
    }

    updateConnectionStatus(connected) {
        const status = document.getElementById('connectionStatus');
        if (connected) {
            status.classList.remove('disconnected');
            status.classList.add('connected');
            status.textContent = '🟢 Connected';
        } else {
            status.classList.remove('connected');
            status.classList.add('disconnected');
            status.textContent = '🔴 Disconnected';
        }
    }

    notify(message, type = 'success') {
        const notif = document.getElementById('notification');
        notif.textContent = message;
        notif.className = `notification show ${type}`;
        setTimeout(() => notif.classList.remove('show'), 3000);
    }
}

// Initialize on page load
let dashboard;
document.addEventListener('DOMContentLoaded', () => {
    dashboard = new WatchtowerDashboard();
});
