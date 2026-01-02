#ifndef WIFI_CONFIG_H
#define WIFI_CONFIG_H

#include <Arduino.h>

// WiFi Configuration
// Replace these with your actual WiFi credentials
#define WIFI_SSID "Chandana_Fiber"          // Your WiFi network name
#define WIFI_PASSWORD "#Praveen0000"   // Your WiFi password

// NTP/Time Configuration
#define NTP_SERVER "pool.ntp.org"           // NTP server for time sync
#define GMT_OFFSET 19800                    // GMT+5:30 for Sri Lanka (5.5 hours = 19800 seconds)
#define DAYLIGHT_OFFSET 0                   // No daylight saving time

#endif // WIFI_CONFIG_H