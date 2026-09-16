# ESP32 Brain Camera + MQTT Broker System

A comprehensive IoT solution for mushroom farm monitoring and control using ESP32. This system integrates MQTT broker, FTP server, SD card data logging, and multi-sensor data processing.

## Features

- **MQTT Broker** - PicoMQTT-based broker for sensor data collection and relay control
- **FTP Server** - SD_MMC-based file server for data access and download
- **Multi-Sensor Support** - AHT21, DHT22, DS18B20, ENS160 (TVOC/eCO2/AQI), LDR, Soil Moisture
- **Data Logging** - CSV-formatted sensor data stored on SD card with automatic file rotation
- **Relay Control** - 8-relay control via serial commands and MQTT
- **Growing Conditions Analysis** - Automated scoring system for optimal mushroom cultivation

## Hardware Requirements

- ESP32 Dev Module
- MicroSD Card (SD_MMC interface)
- Sensors: AHT21, DHT22, DS18B20, ENS160, LDR, Soil Moisture Sensor
- 8-Channel Relay Module

## Software Dependencies

- **PicoMQTT** - Lightweight MQTT implementation
- **ArduinoJson** - JSON parsing and serialization

## Project Structure

```
brain_esp32_cam/
├── include/                    # Header files
│   ├── config.h              # Main configuration
│   ├── mqtt_config.h         # MQTT broker settings
│   ├── mqtt_broker_pico.h    # MQTT broker class
│   ├── sensor_data.h         # Sensor data structure
│   ├── sd_card.h             # SD card operations
│   ├── relay_command.h       # Relay control structures
│   ├── data_processor.h      # Data processing class
│   ├── serial_handler.h      # Serial interface
│   ├── wifi_ap_config.h      # WiFi configuration
│   ├── ESP32FtpServer_MMC.h  # FTP server
│   └── ftp_server_config.h   # FTP settings
├── src/                      # Source files
│   ├── main.cpp              # Entry point
│   ├── communication/        # Communication modules
│   │   ├── mqtt_broker_pico.cpp
│   │   └── serial_handler.cpp
│   ├── storage/              # Storage modules
│   │   ├── sd_card.cpp
│   │   └── ESP32FtpServer_MMC.cpp
│   └── processing/           # Processing modules
│       └── data_processor.cpp
├── lib/                      # External libraries
│   └── ArduinoJson-7.x/
├── doc/                      # Documentation
├── platformio.ini           # PlatformIO configuration
└── README.md                # This file
```

## Configuration

### MQTT Settings

| Parameter | Value | Description |
|-----------|-------|-------------|
| Broker Port | 1883 | Default MQTT port |
| Client ID | mushroom_farm_main | Main ESP32 identifier |
| Username | mushroom | MQTT authentication |
| Password | farm123 | MQTT authentication |

### WiFi Configuration

| Mode | SSID | Password |
|------|------|----------|
| AP (Broker) | MushroomFarm_AP | mushroom123 |
| STA (Internet) | Chandana_Fiber | #Paveen0000 |

### MQTT Topics

| Topic | Purpose |
|-------|---------|
| mushroom_farm/sensors/data | Incoming sensor data |
| mushroom_farm/sensors/status | Sensor status updates |
| mushroom_farm/relays/control | Relay control commands |
| mushroom_farm/relays/status | Relay status feedback |
| mushroom_farm/system/status | System status |
| mushroom_farm/system/commands | System commands |

### Optimal Growing Conditions

| Parameter | Minimum | Maximum | Weight |
|-----------|---------|---------|--------|
| Temperature | 18°C | 24°C | 40 points |
| Humidity | 60% | 80% | 40 points |
| Soil Moisture (raw ADC) | 1600 | 2900 | 20 points |

Soil values are raw 12-bit ADC counts from the Soil Moisture v2 sensor
(0 = dry, 4095 = saturated, higher = wetter) - no percent calibration.

## Building and Flashing

```bash
# Build the project
pio run

# Upload to ESP32
pio run -t upload

# Monitor serial output
pio device monitor
```

## Serial Commands

| Command | Description |
|---------|-------------|
| `RELAY ON <0-7>` | Turn on specific relay |
| `RELAY OFF <0-7>` | Turn off specific relay |
| `RELAY PULSE <0-7> <ms>` | Pulse relay for duration |
| `RELAY ALL ON` | Turn on all relays |
| `RELAY ALL OFF` | Turn off all relays |
| `STATUS` | Show system status |
| `HELP` | Show available commands |

## FTP Server

Access logged sensor data via FTP:

| Parameter | Value |
|-----------|-------|
| Host | ESP32 IP address |
| Port | 21 |
| Username | esp32 |
| Password | esp32 |

## Supported Sensors

### Temperature & Humidity
- **AHT21** - High-precision temperature and humidity sensor
- **DHT22** - Secondary temperature and humidity sensor

### Environmental
- **DS18B20** - Waterproof temperature sensor
- **ENS160** - Air quality sensor (TVOC, eCO2, AQI)
- **LDR** - Light dependent resistor (raw ADC + light %)

### Agriculture
- **Soil Moisture v2** - Capacitive soil moisture sensor (raw ADC 0-4095)

## Data Logging Format

CSV files are stored on SD card with the following columns:

```
Timestamp, AHT21_Temp, AHT21_Humidity, AHT21_Valid, DHT22_Temp, DHT22_Humidity,
DHT22_Valid, Soil_Moisture_Raw, DS18B20_Temp, ENS_TVOC, ENS_ECO2, ENS_AQI,
LDR_Light_Percent, LDR_Raw_Value, Status
```

Files are automatically rotated every 5 minutes.

## License

This project is open source and available under the GNU General Public License.
