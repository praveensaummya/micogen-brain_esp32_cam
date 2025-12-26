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
    float soil_moisture;
    float ds18b20_temp;
    uint16_t ens_tvoc;
    uint16_t ens_eco2;
    uint8_t ens_aqi;
    float ldr_light_percentage;    // LDR light intensity percentage (0-100%)
    int ldr_raw_value;             // LDR raw ADC value (0-4095)
    int ldr_digital_value;         // LDR digital output (0/1)
    char status[20];
} sensor_data_t;

#endif