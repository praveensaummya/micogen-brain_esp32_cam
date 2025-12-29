#ifndef WIFI_AP_CONFIG_H
#define WIFI_AP_CONFIG_H

#include <Arduino.h>

// Station Configuration for Internet
#define STA_SSID "s_a15"             // Your WiFi network name
#define STA_PASSWORD "12345678"     // Your WiFi password

// WiFi Mode Configuration
// AP mode enabled for ESP-NOW channel synchronization with sender
// STA mode enabled for internet connectivity
// Both modes work simultaneously on same channel
#define ENABLE_AP_MODE true
#define ENABLE_STA_MODE true

// ESP-NOW Configuration
#define AP_SSID "ESP32_RECEIVER"    // SSID for sender to sync with
#define AP_PASSWORD "password123"   // Password for AP (optional)

#endif // WIFI_AP_CONFIG_H