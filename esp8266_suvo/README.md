# ESP8266 Suvo ESP-NOW Relay Controller

This project implements an ESP8266-based relay controller that receives relay control commands via ESP-NOW wireless communication protocol.

## Overview

The ESP8266 Suvo acts as a relay controller that listens for ESP-NOW commands from an ESP32 transmitter and controls up to 8 relays accordingly.

## Hardware Configuration

### Relay Pin Mapping (NodeMCU ESP8266)
- Relay 0: GPIO5 (D1)
- Relay 1: GPIO4 (D2)
- Relay 2: GPIO0 (D3)
- Relay 3: GPIO2 (D4)
- Relay 4: GPIO14 (D5)
- Relay 5: GPIO12 (D6)
- Relay 6: GPIO13 (D7)
- Relay 7: GPIO15 (D8)

**Note:** Relays are active LOW (HIGH = OFF, LOW = ON)

## Files

### Source Files

#### `src/main.cpp`
- Initializes relay pins as outputs
- Initializes ESP-NOW communication
- Registers relay command callback
- Handles relay pulse timers in main loop

#### `src/espnow_relay.cpp`
Implements the ESPNowRelayHandler class with the following functionality:

**Key Methods:**

1. `initialize()` - Auto-detect ESP32_RECEIVER channel and initialize ESP-NOW
2. `initialize(uint8_t channel)` - Initialize ESP-NOW with specific channel
3. `scanForESP32Receiver()` - Scans WiFi networks to find ESP32_RECEIVER AP and get its channel
4. `setCallback(RelayCommandCallback)` - Register callback for received relay commands
5. `setTargetMac(const uint8_t* mac)` - Set target ESP32 MAC address
6. `addPeer(const uint8_t* mac)` - Add ESP-NOW peer for communication
7. `isReady()` - Check if ESP-NOW is initialized
8. `getChannel()` - Get current WiFi channel
9. `printStatus()` - Print debug status information

### Header Files

#### `include/espnow_relay.h`
Defines the ESPNowRelayHandler class with:
- Static callback `onDataRecv()` for ESP-NOW receive events
- Instance pointer pattern for static callback to access class members
- RelayCommandCallback typedef for command handling

#### `include/relay_command.h`
Defines the RelayCommand structure with:
- `uint8_t magic` - Magic byte for validation (0xAB)
- `uint8_t relayIndex` - Relay index (0-7 or 255 for all)
- `uint32_t durationMs` - Pulse duration in milliseconds
- `uint8_t command` - Command type (CMD_OFF, CMD_ON, CMD_PULSE)
- `uint8_t checksum` - XOR checksum for validation

Command types:
- `CMD_OFF = 0x01` - Turn relay off
- `CMD_ON = 0x02` - Turn relay on
- `CMD_PULSE = 0x03` - Turn relay on for specified duration

## ESP-NOW Protocol

### Message Format
| Field | Size | Description |
|-------|------|-------------|
| Magic | 1 byte | Validation magic (0xAB) |
| Relay Index | 1 byte | 0-7 for single relay, 255 for all |
| Duration | 4 bytes | Pulse duration in milliseconds |
| Command | 1 byte | CMD_OFF, CMD_ON, or CMD_PULSE |
| Checksum | 1 byte | XOR of all bytes |

Total: 8 bytes

### ESP8266 vs ESP32 ESP-NOW Differences

This implementation uses ESP8266-compatible ESP-NOW API:
- No `esp_now_peer_info_t` struct - uses simpler API
- `esp_now_set_self_role()` instead of ESP32 style
- `esp_now_add_peer(mac, role, channel, key, key_len)` - different signature
- `esp_now_is_peer_exist()` uses `u8*` instead of `const uint8_t*`
- Uses `ERR_OK` instead of `ESP_OK`
- No promiscuous mode needed

## Usage

### Basic Setup

```cpp
#include "espnow_relay.h"

ESPNowRelayHandler espNowRelayHandler;

void setup() {
    Serial.begin(115200);
    
    // Initialize ESP-NOW
    if (!espNowRelayHandler.initialize()) {
        Serial.println("ESP-NOW init failed!");
        return;
    }
    
    // Set command callback
    espNowRelayHandler.setCallback(handleRelayCommand);
    
    // Print status
    espNowRelayHandler.printStatus();
}

void handleRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    // Handle relay commands
    // relayIndex: 0-7 or 255 for all relays
    // durationMs: pulse duration (0 = no timeout)
    // command: CMD_OFF, CMD_ON, or CMD_PULSE
}
```

### Sending Commands from ESP32

```cpp
// On ESP32 sender
RelayCommand cmd;
cmd.magic = RELAY_MAGIC;
cmd.relayIndex = 0;  // Relay 0
cmd.durationMs = 1000;  // 1 second
cmd.command = CMD_PULSE;
cmd.checksum = calculateRelayCommandChecksum(&cmd);

esp_now_send(targetMac, (uint8_t*)&cmd, sizeof(cmd));
```

## WiFi Channel Configuration

The ESP8266 automatically scans for "ESP32_RECEIVER" AP to determine the correct channel. If not found, it defaults to channel 1.

## Error Handling

- ESP-NOW initialization failures are logged to serial
- Invalid relay commands (bad checksum/magic) are rejected
- Peer addition errors are logged with error codes

## Serial Output

On successful initialization:
```
=== ESP8266 Suvo Relay Controller ===
Initializing ESP-NOW...
Scanning for ESP32_RECEIVER AP...
Found 5 networks
  1: MyNetwork (ch:6, rssi:-45)
  2: ESP32_RECEIVER (ch:6, rssi:-60)
Found ESP32_RECEIVER on channel 6
ESP-NOW initialized successfully
=== ESP-NOW Relay Status ===
  Initialized: Yes
  Channel: 6
  Has Target MAC: No
  Callback set: Yes
=== Setup Complete ===
```

On command received:
```
ESP-NOW data received
Valid relay command: index=0, duration=1000ms, cmd=3
Relay command: index=0, duration=1000ms, cmd=3
Relay 0: ON
Pulse relay 0 for 1000 ms
```

## Build Configuration

### PlatformIO Environment

Add to `platformio.ini`:
```ini
[env:nodemcuv2]
platform = espressif8266
board = nodemcuv2
framework = arduino
monitor_speed = 115200
```

## Limitations

- Maximum 8 relays supported
- ESP-NOW payloads limited to ~250 bytes (we use 8 bytes)
- Single peer supported (can be extended)
- No encryption enabled by default

## Dependencies

- ESP8266 Arduino Core
- ESP8266 ESP-NOW library (built-in)
- Relay command structure (relay_command.h)
