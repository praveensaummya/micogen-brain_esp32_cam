#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include "sensor_data.h"

// --- MQTT CONFIGURATION ---
// Configuration for MQTT-based sensor data processing

// Maximum number of MQTT clients
#define MQTT_MAX_CLIENTS 10

// --- MQTT DATA STRUCTURE SIZE ---
const size_t MQTT_DATA_SIZE = sizeof(sensor_data_t);

#endif