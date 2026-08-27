# ESP32 Brain Camera Project - Source Code Structure

## Directory Organization

The source code has been reorganized into a logical directory structure:

```
src/
├── main.cpp                     # Entry point - system initialization and main loop
├── communication/               # Communication-related modules
│   ├── mqtt_broker_pico.cpp    # PicoMQTT broker: subscriptions & publishing
│   ├── wifi_manager.cpp        # Single-owner Wi-Fi lifecycle (AP_STA farm AP + STA uplink)
│   └── serial_handler.cpp      # Serial command interface
├── storage/                     # Storage and data persistence modules
│   ├── sd_card.cpp             # SD card operations and data logging
│   └── ESP32FtpServer_MMC.cpp  # FTP server implementation
└── processing/                  # Data processing modules
    └── data_processor.cpp      # Sensor data validation and processing

Test files live in `test/`:
├── ftp_server_test.cpp         # FTP server functionality tests
└── sd_card_test.cpp            # SD card operation tests
```

## Wi-Fi Ownership Rule

`wifi_manager` is the **only** place in the firmware that calls `WiFi.mode()`.
The hub hosts the farm softAP (`MushroomFarm_AP`, the MQTT broker network at
`192.168.4.1`) in `WIFI_AP_STA` mode, started once at the very beginning of
`setup()` — before SD card init, the MQTT broker, or the FTP server touch
Wi-Fi. No other module may call `WiFi.mode()`; use `FarmWiFi::ensureStaConnected()`
to wait for the router uplink without ever downgrading the mode.

## Key Design Principles

1. **Separation of Concerns**: Each directory contains modules with related functionality
2. **Clear Dependencies**: Headers remain in `include/` for easy access across modules
3. **Test Isolation**: Test files are separated to avoid compilation in production builds
4. **PlatformIO Compatibility**: Updated `platformio.ini` with proper include paths

## Include Paths

The project uses these include directories (configured in `platformio.ini`):
- `include/` - Project header files
- `src/communication/` - Communication module headers
- `src/storage/` - Storage module headers  
- `src/processing/` - Processing module headers

## Building

The project can be built with:
```bash
pio run
```

To run tests, switch to test files in `test/` directory and compile separately.

## Module Responsibilities

### Communication (`communication/`)
- **mqtt_broker_pico.cpp**: Runs the PicoMQTT broker, subscribes to sensor/relay/fan/time topics, publishes commands
- **wifi_manager.cpp**: Single-owner Wi-Fi lifecycle - farm softAP (WIFI_AP_STA) + home-router uplink
- **serial_handler.cpp**: Provides serial command interface for system monitoring and control

### Storage (`storage/`)
- **sd_card.cpp**: Handles SD card initialization, data logging, and file management
- **ESP32FtpServer_MMC.cpp**: Implements FTP server for file access and download

### Processing (`processing/`)
- **data_processor.cpp**: Validates sensor data and calculates growing conditions scores

### Tests (`tests/`)
- **ftp_server_test.cpp**: Comprehensive FTP server functionality tests
- **sd_card_test.cpp**: SD card operation and performance tests