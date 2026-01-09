#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include "sensor_data.h"


// --- ESPNOW RECEIVER CONFIGURATION ---
// ESP32 #2 will receive data from ESP32 #1
// Define the MAC address of the sender ESP32 here
// Format: uint8_t array (6 bytes)
// Actual sender MAC address provided by user
#define ENABLE_ESPNOW_PEER true

// Static const array for sender MAC address
static const uint8_t SENDER_MAC_ARRAY[6] = {0x68, 0x25, 0xDD, 0x33, 0xA0, 0xC4};

// Helper function to get sender MAC address pointer
inline const uint8_t* getSenderMacAddress() {
    return SENDER_MAC_ARRAY;
}

// --- ESP8266 SUVO RELAY CONTROLLER MAC ADDRESS ---
// MAC address of the esp8266_suvo relay controller
// Replace with actual MAC address after first run (check serial output)
#define ESPNOW_SUVO_BROADCAST true
static const uint8_t SUVO_MAC_ARRAY[6] = {0x08, 0x3A, 0x8D, 0xD1, 0xB5, 0xB4};

// Helper function to get esp8266_suvo MAC address pointer
inline const uint8_t* getSuvoMacAddress() {
    return SUVO_MAC_ARRAY;
}

// Maximum number of ESP-NOW peers
#define ESPNOW_MAX_PEERS 20

// --- DATA PROCESSING CONFIGURATION ---
const unsigned long DATA_TIMEOUT_MS = 60000; // 1 minute timeout for no data
const unsigned long SERIAL_STATUS_INTERVAL = 30000; // Status update every 30 seconds

// --- SENSOR DATA VALIDATION RANGES ---
const float TEMP_MIN = -40.0;
const float TEMP_MAX = 85.0;
const float HUMIDITY_MIN = 0.0;
const float HUMIDITY_MAX = 100.0;
const float SOIL_MIN = 0.0;
const float SOIL_MAX = 100.0;
const float LDR_LIGHT_MIN = 0.0;
const float LDR_LIGHT_MAX = 100.0;
const int LDR_RAW_MIN = 0;
const int LDR_RAW_MAX = 4095;
const int LDR_DIGITAL_MIN = 0;
const int LDR_DIGITAL_MAX = 1;

// --- OPTIMAL GROWING CONDITIONS ---
const float OPTIMAL_TEMP_MIN = 18.0;
const float OPTIMAL_TEMP_MAX = 24.0;
const float OPTIMAL_HUMIDITY_MIN = 60.0;
const float OPTIMAL_HUMIDITY_MAX = 80.0;
const float OPTIMAL_SOIL_MIN = 40.0;
const float OPTIMAL_SOIL_MAX = 70.0;

// --- ESPNOW DATA STRUCTURE SIZE ---
const size_t ESPNOW_DATA_SIZE = sizeof(sensor_data_t);

#endif