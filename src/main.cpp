#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include "sensor_data.h"
#include "sd_card.h"
#include "espnow_handler.h"
#include "config.h"

// Global variables
static sensor_data_t receivedData;
static bool dataReceived = false;
static unsigned long lastReceiveTime = 0;
static ESPNowHandler espNowHandler;

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    
    // Initialize SD card first (without WiFi)
    initMicroSDCard();
    
    // Initialize ESP-NOW using the proper handler
    if (!espNowHandler.initialize()) {
        Serial.println("ESP-NOW init failed");
        return;
    }
    

    
    // Set callback data for ESP-NOW handler
    espNowHandler.setCallbackData(&receivedData, &dataReceived, &lastReceiveTime);
    
    // Add the sender as a peer
    const uint8_t* senderMac = getSenderMacAddress();
    if (espNowHandler.addPeer(senderMac)) {
        Serial.println("Peer added successfully");
    } else {
        Serial.println("Peer add failed");
    }
    
    Serial.println("System ready - ESP-NOW Receiver");
}

void loop() {
    // Check if we received new data
    if (dataReceived) {
        // Reset the data received flag
        dataReceived = false;
    }
    
    // Periodic system status check (every 30 seconds)
    static unsigned long lastStatusCheck = 0;
    if (millis() - lastStatusCheck > 30000) {
        lastStatusCheck = millis();
        
        Serial.println("=== System Status ===");
        Serial.println(espNowHandler.getStatusString());
        Serial.println(getSTAStatus());
        
        // Check for data timeout
        if (millis() - lastReceiveTime > DATA_TIMEOUT_MS) {
            Serial.println("WARNING: No data received for over 1 minute");
        }
    }
    
    // Small delay to prevent excessive CPU usage
    delay(100);
}