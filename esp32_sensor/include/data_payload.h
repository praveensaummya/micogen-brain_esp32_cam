#ifndef DATA_PAYLOAD_H
#define DATA_PAYLOAD_H

#include <Arduino.h>

// Improved sensor data structures matching sample file
struct AHT21Data {
  float temperature;
  float humidity;
  bool valid;
};

struct ENS160Data {
  float tvoc;
  float eco2;
  uint8_t airQuality;
  bool valid;
};

struct SensorData {
  AHT21Data aht21;
  ENS160Data ens160;
  unsigned long timestamp;
  int batteryLevel;
  int signalStrength;
};

// Legacy DhtData for backward compatibility
struct DhtData {
  float aht_temp, aht_humidity;  // AHT21 temperature and humidity
  float dht22_temp, dht22_humidity; // DHT22 temperature and humidity (for comparison)
  uint16_t ens_tvoc;             // Total Volatile Organic Compounds
  uint16_t ens_eco2;             // Equivalent CO2
  uint8_t ens_aqi;               // Air Quality Index
  float ldr_light_percentage;    // LDR light intensity percentage (0-100%)
  int ldr_raw_value;             // LDR raw ADC value (0-4095)
  int ldr_digital_value;         // LDR digital output (0/1)
};

// New sensor reading functions
AHT21Data readAHT21();
ENS160Data readENS160();
SensorData readAllSensors();
bool validateSensorData(const SensorData& data);
void printSensorData(const SensorData& data);

// Legacy function for backward compatibility
String createDataPayload(
    const DhtData& dht,
    float ds_temp,
    int soil_moisture,
    unsigned long timestamp
);

#endif