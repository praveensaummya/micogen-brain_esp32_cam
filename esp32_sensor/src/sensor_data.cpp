#include "data_payload.h"
#include "config.h"
#include <AHTxx.h>
#include <WiFi.h>
#include <DHT.h>
// --- EXTERN DECLARATIONS ---
extern AHTxx aht20;
extern DHT dht22;

// Global sensor availability flags
bool aht21Available = false;

// --- SENSOR READING FUNCTIONS ---

AHT21Data readAHT21() {
    AHT21Data data = {0.0, 0.0, false};
    
    if (!aht21Available) {
        return data;
    }
    
    float temperature = aht20.readTemperature();
    float humidity = aht20.readHumidity();
    
    if (temperature != AHTXX_ERROR && humidity != AHTXX_ERROR &&
        !isnan(temperature) && !isnan(humidity)) {
        data.temperature = temperature;
        data.humidity = humidity;
        data.valid = true;
    }
    
    return data;
}

ENS160Data readENS160() {
    ENS160Data data = {0.0, 0.0, 0, false};
    
    // ENS160 is handled directly in main.cpp to avoid multiple definitions
    // This function returns empty data
    // The actual ENS160 reading is done in main.cpp loop
    
    return data;
}

SensorData readAllSensors() {
    SensorData data;
    
    data.timestamp = millis();
    data.aht21 = readAHT21();
    data.ens160 = readENS160();
    
    // For ESP32, we don't have battery reading capability, use estimated value
    data.batteryLevel = 85; // Fixed value for ESP32
    
    // Get WiFi signal strength
    data.signalStrength = WiFi.RSSI();
    
    return data;
}

bool validateSensorData(const SensorData& data) {
    // Basic validation - at least one sensor must be valid
    return data.aht21.valid || data.ens160.valid;
}

void printSensorData(const SensorData& data) {
    Serial.println("\n========================================");
    Serial.println(" SENSOR READINGS");
    Serial.println("========================================");
    
    Serial.print("Timestamp: ");
    Serial.print(data.timestamp);
    Serial.println(" ms");
    
    Serial.print("Battery: ");
    Serial.print(data.batteryLevel);
    Serial.println("% (estimated for ESP32)");
    
    Serial.print("WiFi Signal: ");
    Serial.print(data.signalStrength);
    Serial.println(" dBm");
    
    // AHT21 data
    if (data.aht21.valid) {
        Serial.println("\nAHT21 Temperature & Humidity:");
        Serial.print("  Temperature: ");
        Serial.print(data.aht21.temperature, 2);
        Serial.println(" °C");
        Serial.print("  Humidity: ");
        Serial.print(data.aht21.humidity, 2);
        Serial.println(" %");
    } else {
        Serial.println("\nAHT21: No valid data");
    }
    
    // ENS160 data
    if (data.ens160.valid) {
        Serial.println("\nENS160 Air Quality:");
        Serial.print("  TVOC: ");
        Serial.print(data.ens160.tvoc, 0);
        Serial.println(" ppb");
        Serial.print("  eCO2: ");
        Serial.print(data.ens160.eco2, 0);
        Serial.println(" ppm");
        Serial.print("  AQI: ");
        Serial.print(data.ens160.airQuality);
        
        if (data.ens160.airQuality <= 50) {
            Serial.println(" (Good)");
        } else if (data.ens160.airQuality <= 100) {
            Serial.println(" (Moderate)");
        } else {
            Serial.println(" (Unhealthy)");
        }
    } else {
        Serial.println("\nENS160: No valid data");
    }
    
    Serial.println("========================================\n");
}
