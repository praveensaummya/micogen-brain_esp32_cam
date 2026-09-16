#include "data_processor.h"
#include "growing_config.h"
#include "sd_card.h"

DataProcessor::DataProcessor() : growingConditionsScore(0.0f) {
}

float DataProcessor::calculateGrowingConditionsScore(const sensor_data_t& data) const {
    float score = 0.0f;
    
    // Temperature contribution (40 points max) - using AHT21 as primary sensor
    // Setpoints are dashboard-configurable (growing_config, persisted in NVS)
    if (data.aht21_valid && data.aht21_temperature >= GrowingConfig::tempMin() && data.aht21_temperature <= GrowingConfig::tempMax()) {
        score += 40.0f;
    }
    
    // Humidity contribution (40 points max) - using AHT21 as primary sensor
    if (data.aht21_valid && data.aht21_humidity >= GrowingConfig::humMin() && data.aht21_humidity <= GrowingConfig::humMax()) {
        score += 40.0f;
    }
    
    // Soil moisture contribution (20 points max) - Soil Moisture v2 reports
    // the raw ADC value (0-4095), compared against the raw-scale setpoints
    if (data.soil_moisture_raw >= GrowingConfig::soilMin() && data.soil_moisture_raw <= GrowingConfig::soilMax()) {
        score += 20.0f;
    }
    
    return score;
}

bool DataProcessor::processData(const sensor_data_t& data) {
    Serial.println("Processing received sensor data...");
    
    // Calculate growing conditions score
    growingConditionsScore = calculateGrowingConditionsScore(data);
    
    Serial.printf("Growing Conditions Score: %.0f/100\n", growingConditionsScore);
    
    // Save data to SD card
    saveDataToSD(data);
    
    return true;
}

float DataProcessor::getGrowingConditionsScore() const {
    return growingConditionsScore;
}

String DataProcessor::getValidationReport(const sensor_data_t& data) const {
    String report = "=== SENSOR DATA REPORT ===\n";
    
    // AHT21 Sensor Data
    report += "AHT21 Temperature: " + String(data.aht21_temperature, 1) + "°C ";
    report += data.aht21_valid ? "OK" : "ERROR";
    report += "\n";
    
    report += "AHT21 Humidity: " + String(data.aht21_humidity, 1) + "% ";
    report += data.aht21_valid ? "OK" : "ERROR";
    report += "\n";
    
    // DHT22 Sensor Data
    report += "DHT22 Temperature: " + String(data.dht22_temperature, 1) + "°C ";
    report += data.dht22_valid ? "OK" : "ERROR";
    report += "\n";
    
    report += "DHT22 Humidity: " + String(data.dht22_humidity, 1) + "% ";
    report += data.dht22_valid ? "OK" : "ERROR";
    report += "\n";
    
    report += "Soil Moisture (raw ADC): " + String((int)data.soil_moisture_raw) + " OK\n";
    report += "LDR Light: " + String(data.ldr_light_percentage, 1) + "% OK\n";
    report += "LDR Raw: " + String(data.ldr_raw_value, 1) + " OK\n";
    
    report += "Growing Conditions Score: " + String(calculateGrowingConditionsScore(data), 0) + "/100\n";
    
    return report;
}