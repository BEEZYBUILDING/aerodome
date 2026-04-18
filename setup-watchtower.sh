#!/bin/bash
# =============================================================================
# setup-watchtower.sh — Quick setup script for Aero-Dome + Watchtower
# =============================================================================
# Usage: bash setup-watchtower.sh
#
# This script will:
#  1. Detect your local IP address
#  2. Configure ESP32 firmware for Watchtower
#  3. Install Node.js dependencies
#  4. Start Watchtower server
# =============================================================================

set -e

echo "🌍 Aero-Dome Watchtower Quick-Start Setup"
echo "========================================"
echo ""

# Detect local IP
echo "🔍 Detecting local IP address..."
LOCAL_IP=$(hostname -I | awk '{print $1}')
if [ -z "$LOCAL_IP" ]; then
    echo "❌ Could not detect IP. Please set WATCHTOWER_HOST in include/secrets.h manually"
    exit 1
fi
echo "✓ Local IP: $LOCAL_IP"
echo ""

# Update secrets.h
echo "📝 Updating ESP32 firmware configuration..."
SECRETS_FILE="include/secrets.h"
if [ ! -f "$SECRETS_FILE" ]; then
    echo "❌ $SECRETS_FILE not found. Make sure you're in the aero-dome directory."
    exit 1
fi

# Replace WATCHTOWER_HOST IP
sed -i "s|#define WATCHTOWER_HOST.*|#define WATCHTOWER_HOST   \"$LOCAL_IP\"|" "$SECRETS_FILE"
echo "✓ Updated $SECRETS_FILE with IP: $LOCAL_IP"
echo ""

# Check if watchtower directory exists
if [ ! -d "watchtower" ]; then
    echo "❌ watchtower/ directory not found. Make sure it's in the aero-dome folder."
    exit 1
fi

# Install dependencies
echo "📦 Installing Watchtower dependencies..."
cd watchtower
npm install
echo "✓ Dependencies installed"
echo ""

# Start watchtower
echo "🚀 Starting Watchtower server..."
echo ""
echo "=========================================="
echo "🌍 Aero-Dome Watchtower Configuration Summary"
echo "=========================================="
echo ""
echo "ESP32 Firmware:"
echo "  WATCHTOWER_HOST: $LOCAL_IP"
echo "  WATCHTOWER_PORT: 3000"
echo "  DEVICE_ID: AERODOME-001"
echo ""
echo "Next Steps:"
echo "  1. Update include/secrets.h WiFi credentials if needed"
echo "  2. Compile: pio run -e release"
echo "  3. Upload:  pio run -e release --target upload"
echo "  4. Monitor: pio device monitor --baud 115200"
echo "  5. Dashboard: http://localhost:3000/dashboard"
echo ""
echo "=========================================="
echo ""

npm start
