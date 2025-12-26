#include "espnow_handler.h"

// Global variables for callback communication
static sensor_data_t* g_receivedData = nullptr;
static bool* g_dataReceived = nullptr;
static unsigned long* g_lastDataTime = nullptr;

ESPNowHandler::ESPNowHandler() : macAddress(""), isInitialized(false) {
}

void ESPNowHandler::onDataReceived(const uint8_t* mac, const uint8_t* incomingData, int len) {
    Serial.print("Data received from ESP32 #1: ");
    Serial.print(len);
    Serial.println(" bytes");
    
    if (g_receivedData && g_dataReceived && g_lastDataTime) {
        if (len == sizeof(sensor_data_t)) {
            memcpy(g_receivedData, incomingData, sizeof(sensor_data_t));
            *g_dataReceived = true;
            *g_lastDataTime = millis();
            
            Serial.println("Sensor data successfully received!");
            Serial.printf("  Timestamp: %lu\n", g_receivedData->timestamp);
            Serial.printf("  AHT21 Temperature: %.1f°C %s\n", g_receivedData->aht21_temperature, 
                          g_receivedData->aht21_valid ? "OK" : "ERROR");
            Serial.printf("  AHT21 Humidity: %.1f%% %s\n", g_receivedData->aht21_humidity,
                          g_receivedData->aht21_valid ? "OK" : "ERROR");
            Serial.printf("  DHT22 Temperature: %.1f°C %s\n", g_receivedData->dht22_temperature,
                          g_receivedData->dht22_valid ? "OK" : "ERROR");
            Serial.printf("  DHT22 Humidity: %.1f%% %s\n", g_receivedData->dht22_humidity,
                          g_receivedData->dht22_valid ? "OK" : "ERROR");
            Serial.printf("  Soil Moisture: %.1f%%\n", g_receivedData->soil_moisture);
            Serial.printf("  DS18B20 Temp: %.1f°C\n", g_receivedData->ds18b20_temp);
            Serial.printf("  ENS160 TVOC: %d\n", g_receivedData->ens_tvoc);
            Serial.printf("  ENS160 eCO2: %d\n", g_receivedData->ens_eco2);
            Serial.printf("  ENS160 AQI: %d\n", g_receivedData->ens_aqi);
            Serial.printf("  LDR Light: %.1f%%\n", g_receivedData->ldr_light_percentage);
            Serial.printf("  LDR Raw: %d\n", g_receivedData->ldr_raw_value);
            Serial.printf("  LDR Digital: %d\n", g_receivedData->ldr_digital_value);
            Serial.printf("  Status: %s\n", g_receivedData->status);
            Serial.println("----------------------------------------");
        } else {
            Serial.printf("ERROR: Invalid data length: expected %d, got %d\n", 
                         sizeof(sensor_data_t), len);
        }
    }
}

bool ESPNowHandler::initialize() {
    Serial.println("Initializing ESP-NOW...");
    
    // Initialize WiFi in station mode for ESP-NOW
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    
    // Ensure WiFi is properly disconnected
    delay(100);
    
    // Initialize ESP-NOW
    esp_err_t initResult = esp_now_init();
    if (initResult != ESP_OK) {
        Serial.printf("ERROR: Error initializing ESP-NOW (Error: %d)\n", initResult);
        Serial.println("   Possible causes:");
        Serial.println("   - WiFi interference");
        Serial.println("   - Insufficient memory");
        Serial.println("   - Hardware issue");
        isInitialized = false;
        return false;
    }
    
    Serial.println("ESP-NOW initialized successfully");
    
    // Register receive callback
    esp_err_t cbResult = esp_now_register_recv_cb(ESPNowHandler::onDataReceived);
    if (cbResult != ESP_OK) {
        Serial.printf("ERROR: Error registering receive callback (Error: %d)\n", cbResult);
        isInitialized = false;
        return false;
    }
    
    Serial.println("Receive callback registered");
    
    // Get MAC address of this device
    macAddress = WiFi.macAddress();
    Serial.printf("ESP32 MAC Address: %s\n", macAddress.c_str());
    
    // Add a longer delay to ensure ESP-NOW is fully ready
    Serial.println("Waiting for ESP-NOW to stabilize...");
    delay(2000);
    
    isInitialized = true;
    Serial.println("ESP-NOW initialization complete");
    return true;
}

bool ESPNowHandler::isReady() const {
    return isInitialized;
}

String ESPNowHandler::getMacAddress() const {
    return macAddress;
}

size_t ESPNowHandler::getExpectedDataSize() const {
    return sizeof(sensor_data_t);
}

bool ESPNowHandler::verifyInterface() {
    if (!isInitialized) {
        Serial.println("ERROR: ESP-NOW not initialized");
        return false;
    }
    
    // Check WiFi mode
    if (WiFi.getMode() != WIFI_STA) {
        Serial.printf("ERROR: WiFi mode incorrect: %d (expected %d)\n", WiFi.getMode(), WIFI_STA);
        return false;
    }
    
    // Try to get peer count to verify interface
    esp_now_peer_num_t peerNum;
    esp_err_t result = esp_now_get_peer_num(&peerNum);
    if (result != ESP_OK) {
        Serial.printf("ERROR: Cannot get peer count (Error: %d)\n", result);
        return false;
    }
    
    Serial.println("ESP-NOW interface verified");
    return true;
}

String ESPNowHandler::getStatusString() const {
    String status = "ESP-NOW Status:\n";
    status += "  Initialized: " + String(isInitialized ? "Yes" : "No") + "\n";
    status += "  WiFi Mode: " + String(WiFi.getMode()) + "\n";
    status += "  MAC Address: " + macAddress + "\n";
    
    if (isInitialized) {
        esp_now_peer_num_t peerNum;
        esp_err_t result = esp_now_get_peer_num(&peerNum);
        if (result == ESP_OK) {
            status += "  Total Peers: " + String(peerNum.total_num) + "\n";
            status += "  Encrypt Peers: " + String(peerNum.encrypt_num) + "\n";
        } else {
            status += "  Peer Count: Error (" + String(result) + ")\n";
        }
    }
    
    return status;
}

void ESPNowHandler::setCallbackData(sensor_data_t* data, bool* received, unsigned long* lastTime) {
    g_receivedData = data;
    g_dataReceived = received;
    g_lastDataTime = lastTime;
}

bool ESPNowHandler::addPeer(const uint8_t* peerMac) {
    if (!isInitialized) {
        Serial.println("ERROR: Cannot add peer: ESP-NOW not initialized");
        return false;
    }
    
    // Add a small delay to ensure ESP-NOW is fully ready
    delay(100);
    
    // Check if peer already exists
    esp_now_peer_info_t peerInfo;
    memcpy(peerInfo.peer_addr, peerMac, 6);
    peerInfo.channel = 0;  // Use current channel
    peerInfo.encrypt = false;  // No encryption for sensor data
    
    if (esp_now_is_peer_exist(peerMac)) {
        Serial.println("WARNING: Peer already exists, removing first...");
        if (esp_now_del_peer(peerMac) != ESP_OK) {
            Serial.println("ERROR: Failed to remove existing peer");
            return false;
        }
        delay(50);  // Small delay after removal
    }
    
    // Add the peer with retry logic
    esp_err_t result = esp_now_add_peer(&peerInfo);
    if (result != ESP_OK) {
        Serial.printf("ERROR: Failed to add peer (Error: %d)\n", result);
        Serial.println("   This might be due to ESP-NOW not being fully ready");
        Serial.println("   Try running 'addpeer' command again in a moment");
        return false;
    }
    
    Serial.print("Peer added successfully: ");
    for (int i = 0; i < 6; i++) {
        Serial.printf("%02X", peerMac[i]);
        if (i < 5) Serial.print(":");
    }
    Serial.println();
    
    return true;
}

bool ESPNowHandler::removePeer(const uint8_t* peerMac) {
    if (!isInitialized) {
        Serial.println("ERROR: Cannot remove peer: ESP-NOW not initialized");
        return false;
    }
    
    if (esp_now_del_peer(peerMac) != ESP_OK) {
        Serial.println("ERROR: Failed to remove peer");
        return false;
    }
    
    Serial.print("Peer removed successfully: ");
    for (int i = 0; i < 6; i++) {
        Serial.printf("%02X", peerMac[i]);
        if (i < 5) Serial.print(":");
    }
    Serial.println();
    
    return true;
}

bool ESPNowHandler::addSenderPeer() {
    // Note: This function is kept for compatibility but peer addition
    // should be done manually via serial commands to avoid macro issues
    Serial.println("INFO: Use 'addpeer' command via serial to add sender peer manually");
    return false;
}

void ESPNowHandler::listPeers() {
    if (!isInitialized) {
        Serial.println("ERROR: Cannot list peers: ESP-NOW not initialized");
        return;
    }
    
    Serial.println("\nESP-NOW Peer List:");
    Serial.println("========================");
    
    // Get the number of peers
    esp_now_peer_num_t peerNum;
    if (esp_now_get_peer_num(&peerNum) != ESP_OK) {
        Serial.println("ERROR: Failed to get peer number");
        return;
    }
    
    Serial.printf("Total peers: %d\n", peerNum.total_num);
    
    if (peerNum.total_num == 0) {
        Serial.println("No peers configured");
    } else {
        Serial.println("\nNote: Use 'peers' command for peer management");
    }
    
    Serial.println("========================");
}