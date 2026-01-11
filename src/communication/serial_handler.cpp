#include "serial_handler.h"

SerialHandler::SerialHandler(DataProcessor* processor,
                             sensor_data_t* data, bool* received, unsigned long* lastTime)
    : dataProcessor(processor), receivedData(data),
      dataReceived(received), lastDataTime(lastTime) {
}

void SerialHandler::showWelcome() const {
    Serial.println("ESP32 SENSOR DATA RECEIVER");
    Serial.println("=================================");
}

void SerialHandler::showStatus() const {
    if (!receivedData) return;
    
    Serial.println("=== SENSOR DATA RECEIVER STATUS ===");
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
    // Data timeout checking removed - not needed for MQTT operation
}