#ifndef DATA_PROCESSOR_H
#define DATA_PROCESSOR_H

#include <Arduino.h>
#include "sensor_data.h"
#include "config.h"

/**
 * @brief Data processing and validation handler
 * @details Handles sensor data validation, processing, and analysis
 */
class DataProcessor {
private:
    float growingConditionsScore;
    
    // Validation methods
    bool validateTemperature(float temp) const;
    bool validateHumidity(float humidity) const;
    bool validateSoilMoisture(float soil) const;
    bool validateLDRLight(float ldrLight) const;
    bool validateLDRRaw(int ldrRaw) const;
    bool validateLDRDigital(int ldrDigital) const;
    
    // Processing methods
    float calculateGrowingConditionsScore(const sensor_data_t& data) const;
    
public:
    DataProcessor();
    
    /**
     * @brief Process received sensor data
     * @param data sensor data to process
     * @return true if processing successful, false otherwise
     */
    bool processData(const sensor_data_t& data);
    
    /**
     * @brief Validate sensor data ranges
     * @param data sensor data to validate
     * @return true if all values are within valid ranges
     */
    bool validateData(const sensor_data_t& data) const;
    
    /**
     * @brief Get the current growing conditions score
     * @return score from 0-100
     */
    float getGrowingConditionsScore() const;
    
    /**
     * @brief Check if temperature is within optimal range
     * @param temp temperature value
     * @return true if optimal
     */
    bool isTemperatureOptimal(float temp) const;
    
    /**
     * @brief Check if humidity is within optimal range
     * @param humidity humidity value
     * @return true if optimal
     */
    bool isHumidityOptimal(float humidity) const;
    
    /**
     * @brief Check if soil moisture is within optimal range
     * @param soil soil moisture value
     * @return true if optimal
     */
    bool isSoilMoistureOptimal(float soil) const;
    
    /**
     * @brief Get validation report for sensor data
     * @param data sensor data to validate
     * @return String containing validation report
     */
    String getValidationReport(const sensor_data_t& data) const;
};

#endif