#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include "sensor_data.h"

// Global variables
static sensor_data_t receivedData;
static bool dataReceived = false;
static unsigned long lastReceiveTime = 0;

// Callback function for receiving ESP-NOW data
void onDataReceived(const uint8_t * mac, const uint8_t *incomingData, int len) {
    // Check data size
    if (len != sizeof(sensor_data_t)) {
        Serial.printf("ERROR: Invalid data size: expected %d, got %d\n", 
                     sizeof(sensor_data_t), len);
        return;
    }
    
    // Copy received data
    memcpy(&receivedData, incomingData, sizeof(receivedData));
    dataReceived = true;
    lastReceiveTime = millis();
    
    // Print received sensor data
    Serial.println("Sensor Data Received:");
    
    // AHT21 Sensor Data
    Serial.println("AHT21 Sensor:");
    Serial.printf("  Temperature: %.1f°C %s\n", receivedData.aht21_temperature, 
                  receivedData.aht21_valid ? "OK" : "ERROR");
    Serial.printf("  Humidity: %.1f%% %s\n", receivedData.aht21_humidity,
                  receivedData.aht21_valid ? "OK" : "ERROR");
    
    // DHT22 Sensor Data
    Serial.println("DHT22 Sensor:");
    Serial.printf("  Temperature: %.1f°C %s\n", receivedData.dht22_temperature,
                  receivedData.dht22_valid ? "OK" : "ERROR");
    Serial.printf("  Humidity: %.1f%% %s\n", receivedData.dht22_humidity,
                  receivedData.dht22_valid ? "OK" : "ERROR");
    
    // Other Sensors
    Serial.println("Other Sensors:");
    Serial.printf("  Soil Moisture: %.1f%%\n", receivedData.soil_moisture);
    Serial.printf("  DS18B20 Temp: %.1f°C\n", receivedData.ds18b20_temp);
    Serial.printf("  ENS160 TVOC: %d\n", receivedData.ens_tvoc);
    Serial.printf("  ENS160 eCO2: %d\n", receivedData.ens_eco2);
    Serial.printf("  ENS160 AQI: %d\n", receivedData.ens_aqi);
    Serial.printf("  LDR Light: %.1f%% (Raw: %d, Digital: %d)\n", 
                  receivedData.ldr_light_percentage, 
                  receivedData.ldr_raw_value, 
                  receivedData.ldr_digital_value);
    Serial.printf("  Status: %s\n", receivedData.status);
    Serial.printf("  Timestamp: %lu\n", receivedData.timestamp);
    Serial.println("----------------------------------------");
}

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    Serial.println("Minimal ESP-NOW Sensor Receiver");
    Serial.println("=====================================");
    
    // Set WiFi mode for ESP-NOW
    WiFi.mode(WIFI_STA);
    
    // Small delay to ensure WiFi interface is properly initialized
    delay(100);
    
    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("ERROR: Error initializing ESP-NOW");
        return;
    }
    
    Serial.println("ESP-NOW initialized");
    
    // Register receive callback
    esp_now_register_recv_cb(onDataReceived);
    
    // Print receiver info
    Serial.print("Receiver MAC: ");
    Serial.println(WiFi.macAddress());
    Serial.printf("Expected data size: %d bytes\n", sizeof(sensor_data_t));
    Serial.println("Waiting for sensor data...");
}

void loop() {
    // Check if we received data
    if (dataReceived) {
        dataReceived = false;  // Reset flag
        // Data was already printed in callback
    }
    
    // Small delay to prevent excessive CPU usage
    delay(100);
}