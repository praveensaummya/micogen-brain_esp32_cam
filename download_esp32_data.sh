#!/bin/bash
# download_esp32_data.sh - Automated ESP32 Data Download Script

# Configuration
ESP32_IP="192.168.1.24"
USERNAME="esp32"
PASSWORD="esp32"
BASE_DIR="$HOME/Downloads/esp32_data"
DATE_FOLDER=$(date +%Y-%m-%d)
FULL_PATH="$BASE_DIR/$DATE_FOLDER"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}================================================${NC}"
echo -e "${BLUE}    ESP32 Data Download Script${NC}"
echo -e "${BLUE}================================================${NC}"

# Create download directory
echo -e "${YELLOW}Creating download directory...${NC}"
mkdir -p "$FULL_PATH"
cd "$FULL_PATH"

echo -e "${GREEN}Download location: $(pwd)${NC}"

# Check if FTP is available
echo -e "${YELLOW}Testing connection to ESP32...${NC}"
if ! ping -c 1 -W 3 "$ESP32_IP" > /dev/null 2>&1; then
    echo -e "${RED}❌ Cannot reach ESP32 at $ESP32_IP${NC}"
    echo -e "${YELLOW}Please check:${NC}"
    echo "  1. ESP32 is powered on"
    echo "  2. ESP32 IP address is correct"
    echo "  3. Computer and ESP32 are on same network"
    exit 1
fi

echo -e "${GREEN}✅ ESP32 is reachable${NC}"

# Download files
echo -e "${YELLOW}Starting download from ESP32...${NC}"
echo -e "${YELLOW}IP: $ESP32_IP${NC}"
echo -e "${YELLOW}Files will be saved to: $FULL_PATH${NC}"

ftp -n "$ESP32_IP" << EOF
user $USERNAME $PASSWORD
binary
prompt off
verbose
mget sensor_data_*.csv
mget se_data_*.csv
quit
EOF

# Check download results
DOWNLOADED_FILES=$(ls -1 *.csv 2>/dev/null | wc -l)

echo -e "${BLUE}================================================${NC}"
echo -e "${GREEN}Download Complete!${NC}"
echo -e "${BLUE}================================================${NC}"

if [ "$DOWNLOADED_FILES" -gt 0 ]; then
    echo -e "${GREEN}✅ Downloaded $DOWNLOADED_FILES files${NC}"
    echo -e "${YELLOW}Downloaded files:${NC}"
    ls -lh *.csv | awk '{print "  " $9 " (" $5 ")"}'
    
    # Show file sizes
    TOTAL_SIZE=$(du -sh . | cut -f1)
    echo -e "${YELLOW}Total size: $TOTAL_SIZE${NC}"
    
    # Show first few lines of first file
    FIRST_FILE=$(ls -1 *.csv | head -1)
    if [ -n "$FIRST_FILE" ]; then
        echo -e "${YELLOW}Preview of $FIRST_FILE:${NC}"
        head -3 "$FIRST_FILE" | sed 's/^/  /'
    fi
else
    echo -e "${RED}❌ No CSV files downloaded${NC}"
    echo -e "${YELLOW}This could mean:${NC}"
    echo "  1. No sensor data files exist on ESP32"
    echo "  2. Files are in a different location"
    echo "  3. FTP connection failed"
fi

echo -e "${BLUE}================================================${NC}"
echo -e "${GREEN}All files saved to:${NC}"
echo -e "${BLUE}$FULL_PATH${NC}"
echo -e "${BLUE}================================================${NC}"

# Optional: Open the folder (uncomment for your OS)
# xdg-open "$FULL_PATH"  # Linux
# open "$FULL_PATH"       # macOS
# start "$FULL_PATH"      # Windows (if using WSL)

echo -e "${GREEN}Script completed!${NC}"