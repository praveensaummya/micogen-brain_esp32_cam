#include "data_processor.h"

DataProcessor::DataProcessor() : growingConditionsScore(0.0f) {
}

bool DataProcessor::validateTemperature(float temp) const {
    return (temp >= TEMP_MIN && temp <= TEMP_MAX);
}

bool DataProcessor::validateHumidity(float humidity) const {
    return (humidity >= HUMIDITY_MIN && humidity <= HUMIDITY_MAX);
}

bool DataProcessor::validateSoilMoisture(float soil) const {
    return (soil >= SOIL_MIN && soil <= SOIL_MAX);
}

bool DataProcessor::validateLDRLight(float ldrLight) const {
    return (ldrLight >= LDR_LIGHT_MIN && ldrLight <= LDR_LIGHT_MAX);
}

bool DataProcessor::validateLDRRaw(int ldrRaw) const {
    return (ldrRaw >= LDR_RAW_MIN && ldrRaw <= LDR_RAW_MAX);
}

bool DataProcessor::validateLDRDigital(int ldrDigital) const {
    return (ldrDigital >= LDR_DIGITAL_MIN && ldrDigital <= LDR_DIGITAL_MAX);
}

float DataProcessor::calculateGrowingConditionsScore(const sensor_data_t& data) const {
    float score = 0.0f;
    
    // Temperature contribution (40 points max) - using AHT21 as primary sensor
    if (data.aht21_valid && data.aht21_temperature >= OPTIMAL_TEMP_MIN && data.aht21_temperature <= OPTIMAL_TEMP_MAX) {
        score += 40.0f;
    }
    
    // Humidity contribution (40 points max) - using AHT21 as primary sensor
    if (data.aht21_valid && data.aht21_humidity >= OPTIMAL_HUMIDITY_MIN && data.aht21_humidity <= OPTIMAL_HUMIDITY_MAX) {
        score += 40.0f;
    }
    
    // Soil moisture contribution (20 points max)
    if (data.soil_moisture >= OPTIMAL_SOIL_MIN && data.soil_moisture <= OPTIMAL_SOIL_MAX) {
        score += 20.0f;
    }
    
    return score;
}

bool DataProcessor::processData(const sensor_data_t& data) {
    Serial.println("Processing received sensor data...");
    
    // Validate all sensor values
    if (!validateData(data)) {
        Serial.println("ERROR: Data validation failed");
        return false;
    }
    
    // Calculate growing conditions score
    growingConditionsScore = calculateGrowingConditionsScore(data);
    
    Serial.printf("Growing Conditions Score: %.0f/100\n", growingConditionsScore);
    
    return true;
}

bool DataProcessor::validateData(const sensor_data_t& data) const {
    bool allValid = true;
    
    // AHT21 Temperature validation
    if (data.aht21_valid && !validateTemperature(data.aht21_temperature)) {
        Serial.println("WARNING: AHT21 Temperature reading seems invalid");
        allValid = false;
    }
    
    // AHT21 Humidity validation
    if (data.aht21_valid && !validateHumidity(data.aht21_humidity)) {
        Serial.println("WARNING: AHT21 Humidity reading seems invalid");
        allValid = false;
    }
    
    // DHT22 Temperature validation
    if (data.dht22_valid && !validateTemperature(data.dht22_temperature)) {
        Serial.println("WARNING: DHT22 Temperature reading seems invalid");
        allValid = false;
    }
    
    // DHT22 Humidity validation
    if (data.dht22_valid && !validateHumidity(data.dht22_humidity)) {
        Serial.println("WARNING: DHT22 Humidity reading seems invalid");
        allValid = false;
    }
    
    // Soil moisture validation
    if (!validateSoilMoisture(data.soil_moisture)) {
        Serial.println("WARNING: Soil moisture reading seems invalid");
        allValid = false;
    }
    
    // LDR light validation
    if (!validateLDRLight(data.ldr_light_percentage)) {
        Serial.println("WARNING: LDR light percentage seems invalid");
        allValid = false;
    }
    
    // LDR raw value validation
    if (!validateLDRRaw(data.ldr_raw_value)) {
        Serial.println("WARNING: LDR raw value seems invalid (should be 0-4095)");
        allValid = false;
    }
    
    // LDR digital value validation
    if (!validateLDRDigital(data.ldr_digital_value)) {
        Serial.println("WARNING: LDR digital value seems invalid");
        allValid = false;
    }
    
    return allValid;
}

float DataProcessor::getGrowingConditionsScore() const {
    return growingConditionsScore;
}

bool DataProcessor::isTemperatureOptimal(float temp) const {
    return (temp >= OPTIMAL_TEMP_MIN && temp <= OPTIMAL_TEMP_MAX);
}

bool DataProcessor::isHumidityOptimal(float humidity) const {
    return (humidity >= OPTIMAL_HUMIDITY_MIN && humidity <= OPTIMAL_HUMIDITY_MAX);
}

bool DataProcessor::isSoilMoistureOptimal(float soil) const {
    return (soil >= OPTIMAL_SOIL_MIN && soil <= OPTIMAL_SOIL_MAX);
}

String DataProcessor::getValidationReport(const sensor_data_t& data) const {
    String report = "=== SENSOR DATA VALIDATION REPORT ===\n";
    
    // AHT21 Sensor Data
    report += "AHT21 Temperature: " + String(data.aht21_temperature, 1) + "°C ";
    report += (data.aht21_valid && validateTemperature(data.aht21_temperature)) ? "OK" : "ERROR";
    report += (data.aht21_valid && isTemperatureOptimal(data.aht21_temperature)) ? " (Optimal)" : " (Suboptimal)";
    report += "\n";
    
    report += "AHT21 Humidity: " + String(data.aht21_humidity, 1) + "% ";
    report += (data.aht21_valid && validateHumidity(data.aht21_humidity)) ? "OK" : "ERROR";
    report += (data.aht21_valid && isHumidityOptimal(data.aht21_humidity)) ? " (Optimal)" : " (Suboptimal)";
    report += "\n";
    
    // DHT22 Sensor Data
    report += "DHT22 Temperature: " + String(data.dht22_temperature, 1) + "°C ";
    report += (data.dht22_valid && validateTemperature(data.dht22_temperature)) ? "OK" : "ERROR";
    report += (data.dht22_valid && isTemperatureOptimal(data.dht22_temperature)) ? " (Optimal)" : " (Suboptimal)";
    report += "\n";
    
    report += "DHT22 Humidity: " + String(data.dht22_humidity, 1) + "% ";
    report += (data.dht22_valid && validateHumidity(data.dht22_humidity)) ? "OK" : "ERROR";
    report += (data.dht22_valid && isHumidityOptimal(data.dht22_humidity)) ? " (Optimal)" : " (Suboptimal)";
    report += "\n";
    
    report += "Soil Moisture: " + String(data.soil_moisture, 1) + "% ";
    report += validateSoilMoisture(data.soil_moisture) ? "OK" : "ERROR";
    report += isSoilMoistureOptimal(data.soil_moisture) ? " (Optimal)" : " (Suboptimal)";
    report += "\n";
    
    report += "LDR Light: " + String(data.ldr_light_percentage, 1) + "% ";
    report += validateLDRLight(data.ldr_light_percentage) ? "OK" : "ERROR";
    report += "\n";
    
    report += "LDR Raw: " + String(data.ldr_raw_value) + " ";
    report += validateLDRRaw(data.ldr_raw_value) ? "OK" : "ERROR";
    report += "\n";
    
    report += "LDR Digital: " + String(data.ldr_digital_value) + " ";
    report += validateLDRDigital(data.ldr_digital_value) ? "OK" : "ERROR";
    report += "\n";
    
    report += "Growing Conditions Score: " + String(calculateGrowingConditionsScore(data), 0) + "/100\n";
    
    return report;
}