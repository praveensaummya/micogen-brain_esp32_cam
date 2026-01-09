#include <Arduino.h>
#include "config.h"

// Global variables to store last LDR readings
static float lastLightPercentage = 0.0;
static int lastRawValue = 0;
static int lastDigitalValue = 0;
static bool ldrInitialized = false;

// LDR sensor reading function
// NOTE: This uses ADC1 (GPIO32) to avoid WiFi conflict
// ESP32 ADC2 pins (GPIO0,2,4,12-15,25-27) conflict with WiFi when enabled
float readLDRData(bool isSetup) {
    if (isSetup) {
        // Setup ADC for analog reading
        analogSetAttenuation(ADC_11db);
        pinMode(DO_PIN, INPUT);  // Digital output pin
        
        // Configure ADC resolution for ESP32
        analogReadResolution(12); // 12-bit resolution (0-4095)
        
        ldrInitialized = true;
        Serial.println("LDR Sensor initialized on GPIO32 (ADC1)");
        Serial.println("Note: Using ADC1 pins to avoid WiFi conflict");
        return 0.0;
    }
    
    if (!ldrInitialized) {
        Serial.println("Warning: LDR sensor not initialized!");
        return -1.0;
    }
    
    // Read analog value from LDR (0-4095, where 0 = bright, 4095 = dark)
    lastRawValue = analogRead(AO_PIN);
    
    // Convert to light percentage (approximation)
    // Bright light: low resistance, low ADC value (0-1000 range)
    // Dark: high resistance, high ADC value (3000-4095 range)
    lastLightPercentage = map(lastRawValue, 0, 4095, 100, 0);
    
    // Read digital output (threshold-based)
    lastDigitalValue = digitalRead(DO_PIN);
    
    // Check for potential connection issues
    if (lastRawValue >= 4090) {
        Serial.println("Warning: LDR reading maximum value - check wiring to GPIO32");
    }
    
    return lastLightPercentage;
}

// Function to get LDR raw value
int getLDRRawValue() {
    return lastRawValue;
}

// Function to get LDR digital value
int getLDRDigitalValue() {
    return lastDigitalValue;
}

// Function to get all LDR data at once
void getAllLDRData(float* lightPercentage, int* rawValue, int* digitalValue) {
    if (lightPercentage) *lightPercentage = lastLightPercentage;
    if (rawValue) *rawValue = lastRawValue;
    if (digitalValue) *digitalValue = lastDigitalValue;
}