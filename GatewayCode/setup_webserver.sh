#!/bin/bash
# Install and configure the Nginx web server for the LoRa Gateway on Raspberry Pi CM4.

set -e

echo "=========================================================="
echo "   NGINX WEBSERVER SETUP FOR LORAWAN GATEWAY (CM4)       "
echo "=========================================================="

# Require root privileges
if [ "$EUID" -ne 0 ]; then
  echo "[ERROR] Please run this script with sudo: sudo ./setup_webserver.sh"
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# 1. Install Nginx if missing
echo "[1/5] Checking and installing Nginx..."
if ! command -v nginx >/dev/null 2>&1; then
    apt-get update
    apt-get install -y nginx
fi

# 2. Create web root and copy dashboard assets
echo "[2/5] Copying Web Dashboard assets to /var/www/loragw..."
mkdir -p /var/www/loragw
cp -r "${SCRIPT_DIR}/web/"* /var/www/loragw/
chown -R www-data:www-data /var/www/loragw
chmod -R 755 /var/www/loragw

# 3. Install Nginx virtual host configuration
echo "[3/5] Configuring Nginx (Port 80 -> C++ daemon :8080)..."
cp "${SCRIPT_DIR}/nginx/loragw.conf" /etc/nginx/sites-available/loragw.conf

# Disable default Nginx site to avoid port 80 conflict
if [ -f /etc/nginx/sites-enabled/default ]; then
    rm -f /etc/nginx/sites-enabled/default
fi

# Enable loragw site
ln -sf /etc/nginx/sites-available/loragw.conf /etc/nginx/sites-enabled/loragw.conf

# 4. Validate Nginx syntax
echo "[4/5] Testing Nginx configuration..."
nginx -t

# 5. Restart and enable Nginx
echo "[5/5] Restarting Nginx service..."
systemctl restart nginx
systemctl enable nginx

# Resolve current CM4 Wi-Fi IP address
WIFI_IP=$(hostname -I | awk '{print $1}')

echo ""
echo "=========================================================="
echo "   NGINX WEBSERVER SETUP COMPLETED FOR LORA GATEWAY!     "
echo "=========================================================="
echo "  - Port          : 80 (standard HTTP)"
echo "  - Web URL       : http://${WIFI_IP}/"
echo "  - Direct backup : http://${WIFI_IP}:8080/"
echo ""
echo "START THE GATEWAY DAEMON:"
echo "  1. Build gateway : make clean && make"
echo "  2. Run gateway   : sudo ./lora_gw_3ch"
echo "  3. Open a browser on the same Wi-Fi network:"
echo "     ==> Visit: http://${WIFI_IP}/"
echo "=========================================================="
