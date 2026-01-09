#ifndef ESPNOW_COMM_H
#define ESPNOW_COMM_H

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "config.h"

// Structure to match the data format expected by ESP32#2
typedef struct sensor_data_struct {
    unsigned long timestamp;
    // AHT21 sensor data
    float aht21_temperature;
    float aht21_humidity;
    bool aht21_valid;
    // DHT22 sensor data
    float dht22_temperature;
    float dht22_humidity;
    bool dht22_valid;
    // Other sensors
    float soil_moisture;
    float ds18b20_temp;
    uint16_t ens_tvoc;
    uint16_t ens_eco2;
    uint8_t ens_aqi;
    float ldr_light_percentage;    // LDR light intensity percentage (0-100%)
    int ldr_raw_value;             // LDR raw ADC value (0-4095)
    int ldr_digital_value;         // LDR digital output (0/1)
    char status[20]; // Status message
} sensor_data_t;

class ESPNOWComm {
private:
    uint8_t _broadcastAddress[6];
    bool _initialized;
    bool _errorLogged; // Track if initialization error was already logged
    uint8_t _currentChannel; // Current WiFi channel for ESP-NOW
    
    // Callback function for sending data
    static void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status);

public:
    ESPNOWComm();
    
    // Initialize ESP-NOW communication
    bool initialize();
    
    // Initialize ESP-NOW on a specific channel
    bool initializeOnChannel(uint8_t channel);
    
    // Send sensor data via ESP-NOW (direct binary transmission)
    bool sendSensorData(const sensor_data_t& sensorData);
    
    // Switch to a different channel and reconfigure peer
    bool switchChannel(uint8_t newChannel);
    
    // Check if ESP-NOW is initialized
    bool isInitialized() const { return _initialized; }
    
    // Get current channel
    uint8_t getCurrentChannel() const { return _currentChannel; }
    
    // Get peer information
    void printPeerInfo();
    
    // Get WiFi channel for a specific SSID
    static int32_t getWiFiChannel(const char* ssid);
};

#endif // ESPNOW_COMM_H