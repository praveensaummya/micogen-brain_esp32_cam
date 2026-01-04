# ESP32 Brain Camera Project - Source Code Structure

## Directory Organization

The source code has been reorganized into a logical directory structure:

```
src/
├── main.cpp                     # Entry point - system initialization and main loop
├── communication/               # Communication-related modules
│   ├── espnow_handler.cpp      # ESP-NOW communication handling
│   └── serial_handler.cpp      # Serial command interface
├── storage/                     # Storage and data persistence modules
│   ├── sd_card.cpp             # SD card operations and data logging
│   └── ESP32FtpServer_MMC.cpp  # FTP server implementation
├── processing/                  # Data processing modules
│   └── data_processor.cpp      # Sensor data validation and processing
└── tests/                       # Test files (separate from main source)
    ├── ftp_server_test.cpp     # FTP server functionality tests
    └── sd_card_test.cpp        # SD card operation tests
```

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
- **espnow_handler.cpp**: Manages ESP-NOW communication, peer management, and data reception
- **serial_handler.cpp**: Provides serial command interface for system monitoring and control

### Storage (`storage/`)
- **sd_card.cpp**: Handles SD card initialization, data logging, and file management
- **ESP32FtpServer_MMC.cpp**: Implements FTP server for file access and download

### Processing (`processing/`)
- **data_processor.cpp**: Validates sensor data and calculates growing conditions scores

### Tests (`tests/`)
- **ftp_server_test.cpp**: Comprehensive FTP server functionality tests
- **sd_card_test.cpp**: SD card operation and performance tests