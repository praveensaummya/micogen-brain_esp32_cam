#ifndef SENSOR_DATA_H
#define SENSOR_DATA_H

#include <Arduino.h>

// Structure to match incoming sensor data (including LDR)
typedef struct {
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
    // Soil Moisture v2: raw ADC value from the farm node (0-4095 on its
    // 12-bit ESP32 ADC; 0 = dry soil, 4095 = saturated soil - higher is
    // wetter). No percent calibration is applied anymore.
    float soil_moisture_raw;
    float ds18b20_temp;
    uint16_t ens_tvoc;
    uint16_t ens_eco2;
    uint8_t ens_aqi;
    // LDR v2: raw ADC value (0-4095 on the farm node's 12-bit ADC; 0 = bright,
    // 4095 = dark) plus the derived light percentage (0-100%, computed by the
    // farm node). The digital 0/1 field was removed.
    float ldr_light_percentage;    // LDR light intensity percentage (0-100%)
    float ldr_raw_value;           // LDR raw ADC value (0-4095)
    char status[20];
} sensor_data_t;

#endif