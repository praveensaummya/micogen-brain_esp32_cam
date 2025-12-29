# SD Card Data Logging System

This refactored SD card logging system saves sensor data with timestamps in 5-minute intervals, making it easy to manage and search through collected data.

## Features

- **Dual WiFi Architecture**: Access Point for sensors + Station for internet
- **Automatic Data Collection**: Collects sensor data every 5 seconds
- **5-Minute File Rotation**: Creates new timestamped files every 5 minutes
- **WiFi Connectivity**: Connects to WiFi for NTP time synchronization
- **Buffered Writing**: Efficiently buffers data before writing to SD card
- **CSV Format**: Exports data in CSV format for easy analysis
- **Fallback System**: Works without WiFi using system time
- **Reduced Logging**: Smart logging to prevent console spam

## Configuration

### Dual-Mode WiFi Architecture

The receiver now operates in **Access Point + Station mode**, creating a robust network:

**Network Topology:**
```
[Internet] ←→ [Receiver ESP32#2] ←→ [Sensor ESP32#1]
                ↓
            WiFi Router         Local AP (192.168.4.1)
```

### WiFi Configuration

**1. Access Point (for sensors)** - Edit `include/wifi_ap_config.h`:
```cpp
#define AP_SSID "ESP32_Sensor_Network"    // AP name sensors will see
#define AP_PASSWORD "sensor123"            // AP password (optional)
#define AP_CHANNEL 1                       // AP channel
#define AP_MAX_CONNECTIONS 4               // Max sensor connections
```

**2. Station (for internet)** - Edit `include/wifi_config.h`:
```cpp
#define WIFI_SSID "your_actual_wifi_ssid"        // Your router name
#define WIFI_PASSWORD "your_actual_wifi_password" // Your router password
```

### Time Configuration

The system is configured for Sri Lanka time zone (GMT+5:30). To change the timezone, modify:

```cpp
#define GMT_OFFSET 19800    // For Sri Lanka (GMT+5:30 = 5.5 hours = 19800 seconds)
```

### Data Collection Parameters

You can modify collection intervals in `src/sd_card.cpp`:

```cpp
#define COLLECTION_INTERVAL_MS 5000    // Collect data every 5 seconds
#define FILE_DURATION_MS 300000        // 5 minutes = 300,000 ms
#define MAX_BUFFER_SIZE 60             // Maximum readings in buffer
```

## File Structure

### Generated Files

Files are saved in CSV format with timestamps:
- **Format**: `sensor_data_YYYYMMDD_HHMM.csv`
- **Example**: `sensor_data_20241228_1130.csv`
- **Location**: Root directory of SD card

### CSV Headers

```
Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,LDR_Digital_Value,Status
```

## Usage

### Initialization

```cpp
// Call this once in setup()
initMicroSDCard();
```

### Data Saving

```cpp
// Call this whenever you have new sensor data
saveDataToSD(receivedData);
```

### Utility Functions

```cpp
// Get current file name
String currentFile = getCurrentFileName();

// Manually flush buffer (emergency use)
forceFlushBuffer();

// Check WiFi connection status
bool wifiStatus = isWiFiStatusConnected();
```

## Data Flow

1. **Data Collection**: System collects sensor data every 5 seconds
2. **Buffering**: Data is stored in memory buffer (max 60 readings)
3. **Automatic Flushing**: 
   - Buffer full (60 readings)
   - 5-minute interval reached
   - System shutdown
4. **File Rotation**: New file created every 5 minutes
5. **Timestamping**: Each reading gets accurate timestamp

## Example Output

```
2024-12-28 11:30:00,24.50,65.20,1,25.10,62.80,1,45.30,24.80,150,400,2,75.50,2048,1,Normal
2024-12-28 11:30:05,24.52,65.18,1,25.12,62.75,1,45.25,24.82,152,398,2,75.45,2050,1,Normal
...
```

## Error Handling

- **SD Card Not Found**: System continues without logging
- **WiFi Connection Failed**: Uses system time instead of NTP
- **Buffer Overflow**: Automatically flushes to prevent data loss
- **File Write Errors**: Logs error but continues operation

## Serial Monitor Output

```
ESP-NOW Sensor Receiver with SD Card Logging
===============================================
Mounting MicroSD Card...
MicroSD Card mounted successfully! Type: 3
ESP-NOW initialized
Receiver MAC: 80:F3:DA:5E:86:B4
Adding sender as ESP-NOW peer...
Peer added successfully: 68:25:DD:33:A0:C4
Expected data size: 76 bytes
Initializing WiFi after ESP-NOW setup...
WiFi mode: Access Point + Station
Starting Access Point: ESP32_Sensor_Network
AP started! IP: 192.168.4.1
Connecting to WiFi: YourRouterName
WiFi connected! IP: 192.168.82.229
Current WiFi channel: 6
WiFi and ESP-NOW channel synchronization successful
System ready - Waiting for sensor data...

Data received from ESP32 #1: 76 bytes
Sensor data successfully received & saved!
  Timestamp: 180
  AHT21 Temperature: 31.6°C OK
  AHT21 Humidity: 65.5% OK
✓ Data processing complete

=== System Status Check ===
ESP-NOW Status:
  Initialized: Yes
  WiFi Mode: 3
  MAC Address: 80:F3:DA:5E:86:B4
  Total Peers: 1
AP: Active (IP: 192.168.4.1)
STA: Connected (IP: 192.168.82.229)
============================
```

## Memory Management

- **Buffer Size**: Maximum 60 readings (5 minutes × 12 readings/minute)
- **Automatic Cleanup**: Buffer is cleared after successful write
- **Emergency Flush**: Manual flush available for critical situations

## Troubleshooting

### Common Issues

1. **ESP-NOW Not Receiving Data When WiFi is Connected**
   - **SOLUTION**: The system now properly initializes ESP-NOW first, then WiFi
   - Ensure ESP-NOW sender is on the same WiFi channel (usually automatic)
   - Check MAC address configuration in sender
   - Verify both devices are on the same 2.4GHz WiFi network

2. **WiFi Connection Fails**
   - Check SSID and password in `wifi_config.h`
   - Verify WiFi network is 2.4GHz (ESP32 limitation)
   - System will continue with system time

3. **SD Card Not Detected**
   - Ensure SD card is properly inserted
   - Check card format (FAT32 recommended)
   - Verify SD card is not write-protected

4. **Files Not Created**
   - Check SD card write permissions
   - Ensure sufficient free space
   - Monitor serial output for error messages

5. **Time Stamp Issues**
   - Verify timezone offset in `wifi_config.h`
   - Check NTP server connectivity
   - System falls back to system time if NTP fails

### ESP-NOW Configuration Fix

**The main issue was that the receiver wasn't configured to receive from the sender.** This has been fixed with:

1. **Proper ESPNowHandler Usage**: Now using the full ESP-NOW handler instead of simple implementation
2. **Automatic Peer Configuration**: Receiver automatically adds sender as ESP-NOW peer
3. **Integrated Data Saving**: Data is saved to SD card immediately upon reception
4. **Status Monitoring**: Better debugging and status information

### ESP-NOW and WiFi Coexistence

The system properly handles both ESP-NOW and WiFi simultaneously:

1. **Initialization Order**: ESP-NOW is initialized first, then WiFi
2. **Channel Synchronization**: Both protocols use the same WiFi channel automatically
3. **Mode Management**: Both use WiFi Station mode for compatibility
4. **No Conflicts**: Proper coexistence without interference

**Expected Serial Output:**
```
ESP-NOW Sensor Receiver with SD Card Logging
===============================================
Mounting MicroSD Card...
MicroSD Card mounted successfully! Type: 3
Initializing ESP-NOW...
ESP-NOW initialized successfully
Receive callback registered
ESP32 MAC Address: 80:F3:DA:5E:86:B4
Adding sender as ESP-NOW peer...
Peer added successfully: 68:25:DD:33:A0:C4
Receiver MAC: 80:F3:DA:5E:86:B4
Expected data size: 76 bytes
Initializing WiFi after ESP-NOW setup...
WiFi connected! IP: 192.168.82.229
System ready - Waiting for sensor data...
Data received from ESP32 #1: 76 bytes
Sensor data successfully received & saved!
```

## Performance Notes

- **Write Efficiency**: Data is buffered to minimize SD card writes
- **Memory Usage**: Fixed buffer size prevents memory fragmentation
- **File Size**: Approximately 1-2KB per 5-minute file
- **Battery Impact**: WiFi usage increases power consumption

## Future Enhancements

- JSON export option
- Compressed file storage
- Remote data synchronization
- Configurable collection intervals
- Data validation and filtering