#include <AHTxx.h>
#include <DHT.h>
#include <Arduino.h>

// --- EXTERN DECLARATIONS ---
extern AHTxx aht20;
extern DHT dht22;

// --- DATA STRUCTURES ---
struct DhtData {
  float aht_temp, aht_humidity;  // AHT21 temperature and humidity
  float dht22_temp, dht22_humidity; // DHT22 temperature and humidity (for comparison)
  uint16_t ens_tvoc;             // Total Volatile Organic Compounds
  uint16_t ens_eco2;             // Equivalent CO2
  uint8_t ens_aqi;               // Air Quality Index
};

DhtData readDhtData(bool isSetup) {
  DhtData data = {0, 0, 0, 0, 0, 0, 0};

  if (isSetup) {
    // Initialize AHT20 sensor during setup
    if (!aht20.begin()) {
      Serial.println(F("AHT20 initialization failed"));
    }
    
    // Start DHT22 for comparison
    dht22.begin();
    return data;
  }

  // Read AHT21 temperature and humidity
  data.aht_humidity = aht20.readHumidity();
  data.aht_temp = aht20.readTemperature();
  
  // ENS160 air quality data - return zero values as sensor handled in main.cpp
  data.ens_tvoc = 0;
  data.ens_eco2 = 0;
  data.ens_aqi = 0; // AQI not available in current library version

  // Read DHT22 for comparison
  data.dht22_humidity = dht22.readHumidity();
  data.dht22_temp = dht22.readTemperature();

  return data;
}