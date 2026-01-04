#include "serial_handler.h"

SerialHandler::SerialHandler(ESPNowHandler* espNow, DataProcessor* processor, 
                             sensor_data_t* data, bool* received, unsigned long* lastTime)
    : espNowHandler(espNow), dataProcessor(processor), receivedData(data), 
      dataReceived(received), lastDataTime(lastTime) {
}

void SerialHandler::showWelcome() const {
    Serial.println("ESP32 SENSOR DATA RECEIVER");
    Serial.println("=================================");
}

void SerialHandler::showStatus() const {
    if (!espNowHandler || !receivedData) return;
    
    Serial.println("=== ESP32 RECEIVER STATUS ===");
    Serial.printf("MAC Address: %s\n", espNowHandler->getMacAddress().c_str());
    Serial.printf("ESP-NOW Initialized: %s\n", espNowHandler->isReady() ? "Yes" : "No");
    Serial.printf("Expected Data Size: %d bytes\n", espNowHandler->getExpectedDataSize());
    Serial.printf("Last Data Received: ");
    
    if (lastDataTime && *lastDataTime > 0) {
        Serial.printf("%lu seconds ago\n", (millis() - *lastDataTime) / 1000);
    } else {
        Serial.println("Never");
    }
    
    if (receivedData) {
        Serial.println("\n--- Latest Sensor Readings ---");
        Serial.printf("AHT21 Temperature: %.1f°C %s\n", receivedData->aht21_temperature,
                      receivedData->aht21_valid ? "OK" : "ERROR");
        Serial.printf("AHT21 Humidity: %.1f%% %s\n", receivedData->aht21_humidity,
                      receivedData->aht21_valid ? "OK" : "ERROR");
        Serial.printf("DHT22 Temperature: %.1f°C %s\n", receivedData->dht22_temperature,
                      receivedData->dht22_valid ? "OK" : "ERROR");
        Serial.printf("DHT22 Humidity: %.1f%% %s\n", receivedData->dht22_humidity,
                      receivedData->dht22_valid ? "OK" : "ERROR");
        Serial.printf("Soil Moisture: %.1f%%\n", receivedData->soil_moisture);
        Serial.printf("DS18B20: %.1f°C\n", receivedData->ds18b20_temp);
        Serial.printf("ENS160 TVOC: %d\n", receivedData->ens_tvoc);
        Serial.printf("ENS160 eCO2: %d\n", receivedData->ens_eco2);
        Serial.printf("ENS160 AQI: %d\n", receivedData->ens_aqi);
        Serial.printf("LDR Light: %.1f%%\n", receivedData->ldr_light_percentage);
        Serial.printf("LDR Raw: %d\n", receivedData->ldr_raw_value);
        Serial.printf("LDR Digital: %d\n", receivedData->ldr_digital_value);
        Serial.printf("Status: %s\n", receivedData->status);
        
        if (dataProcessor) {
            Serial.printf("Growing Score: %.0f/100\n", dataProcessor->getGrowingConditionsScore());
        }
    }
}

void SerialHandler::showHelp() const {
    Serial.println("Available Commands:");
    Serial.println("  status     - Show system status and latest data");
    Serial.println("  validate   - Show data validation report");
    Serial.println("  peers      - List ESP-NOW configured peers");
    Serial.println("  addpeer    - Add configured sender peer");
    Serial.println("  verify     - Verify ESP-NOW interface is working");
    Serial.println("  test       - Test with sample data");
    Serial.println("  help       - Show this help");
    Serial.println("  clear      - Clear screen");
}

void SerialHandler::showTestData() {
    if (!receivedData || !dataProcessor) return;
    
    Serial.println("Testing data processing with sample data...");
    
    // Populate test data
    receivedData->aht21_temperature = 22.5;
    receivedData->aht21_humidity = 65.0;
    receivedData->aht21_valid = true;
    receivedData->dht22_temperature = 22.3;
    receivedData->dht22_humidity = 64.8;
    receivedData->dht22_valid = true;
    receivedData->soil_moisture = 55.0;
    receivedData->ds18b20_temp = 22.1;
    receivedData->ens_tvoc = 120;
    receivedData->ens_eco2 = 450;
    receivedData->ens_aqi = 2;
    receivedData->ldr_light_percentage = 75.5;
    receivedData->ldr_raw_value = 2048;
    receivedData->ldr_digital_value = 1;
    strcpy(receivedData->status, "TEST");
    receivedData->timestamp = millis() / 1000;
    
    if (dataReceived) {
        *dataReceived = true;
    }
    
    if (dataProcessor) {
        dataProcessor->processData(*receivedData);
    }
}

void SerialHandler::showPeers() const {
    if (!espNowHandler) {
        Serial.println("ERROR: ESP-NOW handler not available");
        return;
    }
    
    Serial.println("ESP-NOW Peer Configuration");
    Serial.println("================================");
    espNowHandler->listPeers();
}

void SerialHandler::addPeerManually() {
    if (!espNowHandler) {
        Serial.println("ERROR: ESP-NOW handler not available");
        return;
    }
    
    Serial.println("Manual Peer Addition");
    Serial.println("========================");
    
#if ENABLE_ESPNOW_PEER
    Serial.println("Adding configured sender peer...");
    
    // Check if ESP-NOW is ready
    if (!espNowHandler->isReady()) {
        Serial.println("ERROR: ESP-NOW not ready yet");
        Serial.println("   Make sure the ESP32 has fully booted up");
        Serial.println("   Try running 'addpeer' command again in 10 seconds");
        return;
    }
    
    if (espNowHandler->addPeer(getSenderMacAddress())) {
        Serial.println("Sender peer added successfully");
        Serial.printf("   MAC: %02X:%02X:%02X:%02X:%02X:%02X\n", 
                     SENDER_MAC_ARRAY[0], SENDER_MAC_ARRAY[1], SENDER_MAC_ARRAY[2],
                     SENDER_MAC_ARRAY[3], SENDER_MAC_ARRAY[4], SENDER_MAC_ARRAY[5]);
        Serial.println("\nTIP: Use 'peers' command to verify the peer is configured");
    } else {
        Serial.println("ERROR: Failed to add sender peer");
        Serial.println("\nTroubleshooting:");
        Serial.println("   1. Wait 10 seconds and try 'addpeer' again");
        Serial.println("   2. Check that ESP32 is fully booted up");
        Serial.println("   3. Use 'verify' command to check ESP-NOW interface");
        Serial.println("   4. Make sure no other ESP32 peers are interfering");
    }
#else
    Serial.println("ERROR: Peer configuration is disabled");
    Serial.println("   Set ENABLE_ESPNOW_PEER to true in config.h");
#endif
}

void SerialHandler::verifyEspNow() {
    if (!espNowHandler) {
        Serial.println("ERROR: ESP-NOW handler not available");
        return;
    }
    
    Serial.println("ESP-NOW Interface Verification");
    Serial.println("==================================");
    
    if (espNowHandler->verifyInterface()) {
        Serial.println("\nInterface verification passed!");
        Serial.println("   ESP-NOW is working correctly");
        Serial.println("   You can now try 'addpeer' command");
    } else {
        Serial.println("\nInterface verification failed!");
        Serial.println("   ESP-NOW has issues that need to be resolved");
        Serial.println("\nTroubleshooting steps:");
        Serial.println("   1. Reset the ESP32");
        Serial.println("   2. Wait for full boot (15+ seconds)");
        Serial.println("   3. Check for WiFi interference");
        Serial.println("   4. Try 'verify' command again");
    }
    
    Serial.println("\n" + espNowHandler->getStatusString());
}

bool SerialHandler::processCommands() {
    if (!Serial.available()) {
        return false;
    }
    
    String command = Serial.readString();
    command.trim();
    command.toLowerCase();
    
    if (command == "status") {
        showStatus();
    } else if (command == "help") {
        showHelp();
    } else if (command == "test") {
        showTestData();
    } else if (command == "peers") {
        showPeers();
    } else if (command == "addpeer") {
        addPeerManually();
    } else if (command == "verify") {
        verifyEspNow();
    } else if (command == "validate") {
        if (receivedData && dataProcessor) {
            Serial.println(dataProcessor->getValidationReport(*receivedData));
        } else {
            Serial.println("ERROR: No data available for validation");
        }
    } else if (command == "clear") {
        Serial.write(27); // ESC
        Serial.print("[2J"); // Clear screen
        Serial.write(27); // ESC
        Serial.print("[H"); // Home cursor
        showWelcome();
    } else if (command.length() > 0) {
        Serial.printf("ERROR: Unknown command: %s\n", command.c_str());
        Serial.println("Type 'help' for available commands");
    }
    
    return true;
}

void SerialHandler::checkDataTimeout() {
    if (!lastDataTime || !espNowHandler) return;
    
    unsigned long currentTime = millis();
    unsigned long timeSinceLastData = currentTime - *lastDataTime;
    static unsigned long lastWarningTime = 0;
    static bool hasShownWarning = false;
    
    if (timeSinceLastData > DATA_TIMEOUT_MS) {
        // Show timeout warning only once every 30 seconds
        if (currentTime - lastWarningTime > 30000) {
            Serial.println("\nWARNING: No data received from ESP32 sender for over 1 minute");
            Serial.println("   Please check sender is running and within range");
            Serial.println("   Use 'peers' command to verify peer configuration");
            Serial.println("   Use 'verify' command to check ESP-NOW status\n");
            lastWarningTime = currentTime;
            hasShownWarning = true;
        }
    } else {
        // Reset warning state when data is received
        hasShownWarning = false;
        lastWarningTime = 0;
    }
}