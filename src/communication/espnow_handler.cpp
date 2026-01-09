#include "espnow_handler.h"
#include "sd_card.h"
#include "wifi_config.h"

// Global variables for callback communication (must be static for ESP-NOW)
sensor_data_t* ESPNowHandler::g_receivedData = nullptr;
bool* ESPNowHandler::g_dataReceived = nullptr;
unsigned long* ESPNowHandler::g_lastDataTime = nullptr;

// Send result tracking for relay commands
static bool g_lastSendSuccess = false;
static const uint8_t* g_lastSendMac = nullptr;

ESPNowHandler::ESPNowHandler() : macAddress(""), isInitialized(false) {
}

void ESPNowHandler::onDataReceived(const uint8_t* mac, const uint8_t* incomingData, int len) {
    if (g_receivedData && g_dataReceived && g_lastDataTime) {
        if (len == sizeof(sensor_data_t)) {
            memcpy(g_receivedData, incomingData, sizeof(sensor_data_t));
            *g_dataReceived = true;
            *g_lastDataTime = millis();
            
            // Save data to SD card immediately
            saveDataToSD(*g_receivedData);
            
            // Print received sensor data
            Serial.println("=== SENSOR DATA RECEIVED ===");
            Serial.printf("AHT21: %.1f°C, %.1f%% %s\n", 
                g_receivedData->aht21_temperature, 
                g_receivedData->aht21_humidity,
                g_receivedData->aht21_valid ? "" : "(invalid)");
            Serial.printf("DHT22: %.1f°C, %.1f%% %s\n", 
                g_receivedData->dht22_temperature, 
                g_receivedData->dht22_humidity,
                g_receivedData->dht22_valid ? "" : "(invalid)");
            Serial.printf("Soil Moisture: %.1f%%\n", g_receivedData->soil_moisture);
            Serial.printf("DS18B20: %.1f°C\n", g_receivedData->ds18b20_temp);
            Serial.printf("ENS160: TVOC=%u, eCO2=%u, AQI=%u\n", 
                g_receivedData->ens_tvoc, 
                g_receivedData->ens_eco2, 
                g_receivedData->ens_aqi);
            Serial.printf("LDR: %.1f%% (raw=%d)\n", 
                g_receivedData->ldr_light_percentage, 
                g_receivedData->ldr_raw_value);
            Serial.printf("Status: %s\n", g_receivedData->status);
            Serial.println("=============================");
        } else {
            Serial.printf("Data length error: %d bytes\n", len);
        }
    }
}

void ESPNowHandler::onDataSent(const uint8_t* mac, esp_now_send_status_t status) {
    g_lastSendSuccess = (status == ESP_NOW_SEND_SUCCESS);
    g_lastSendMac = mac;
    
    if (status == ESP_NOW_SEND_SUCCESS) {
        // Serial.println("ESP-NOW send success");
    } else {
        Serial.printf("ESP-NOW send failed to: %02X:%02X:%02X:%02X:%02X:%02X\n",
                     mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
}


bool ESPNowHandler::initialize() {
    // Set the device as a Station and Soft Access Point simultaneously
    WiFi.mode(WIFI_AP_STA);
    
    // Set up Access Point with a known SSID for sender to sync with
    WiFi.softAP("ESP32_RECEIVER", "password123");
    delay(100);
    
    // Set device as a Wi-Fi Station
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(1000);
        if (attempts < 3) {
            Serial.println("Connecting to WiFi...");
        }
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("✅ WiFi connected: " + WiFi.localIP().toString());
    } else {
        Serial.println("⚠️ WiFi connection failed, continuing with AP mode only");
    }
    
    // Init ESP-NOW
    esp_err_t initResult = esp_now_init();
    if (initResult != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        isInitialized = false;
        return false;
    }
    
    // Once ESPNow is successfully Init, we will register for recv CB to
    // get recv packer info
    esp_err_t cbResult = esp_now_register_recv_cb(ESPNowHandler::onDataReceived);
    if (cbResult != ESP_OK) {
        Serial.println("Error registering ESP-NOW receive callback");
        isInitialized = false;
        return false;
    }
    
    // Register send callback for relay command delivery confirmation
    esp_err_t sendCbResult = esp_now_register_send_cb(ESPNowHandler::onDataSent);
    if (sendCbResult != ESP_OK) {
        Serial.println("Warning: Could not register ESP-NOW send callback (continuing anyway)");
        // Non-fatal, relay commands will still work
    }
    
    // Get MAC address of this device
    macAddress = WiFi.macAddress();
    
    isInitialized = true;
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
        return false;
    }
    
    // Check WiFi mode (should be AP_STA)
    if (WiFi.getMode() != WIFI_AP_STA) {
        return false;
    }
    
    // Try to get peer count to verify interface
    esp_now_peer_num_t peerNum;
    esp_err_t result = esp_now_get_peer_num(&peerNum);
    if (result != ESP_OK) {
        return false;
    }
    
    return true;
}

String ESPNowHandler::getStatusString() const {
    String status = "ESP-NOW: " + String(isInitialized ? "OK" : "Error");
    
    if (isInitialized) {
        esp_now_peer_num_t peerNum;
        esp_err_t result = esp_now_get_peer_num(&peerNum);
        if (result == ESP_OK) {
            status += ", Peers: " + String(peerNum.total_num);
        }
        status += ", WiFi: " + String(WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected");
        status += ", IP: " + WiFi.localIP().toString();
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
        if (esp_now_del_peer(peerMac) != ESP_OK) {
            return false;
        }
        delay(50);  // Small delay after removal
    }
    
    // Add the peer with retry logic
    esp_err_t result = esp_now_add_peer(&peerInfo);
    if (result != ESP_OK) {
        return false;
    }
    
    return true;
}

bool ESPNowHandler::removePeer(const uint8_t* peerMac) {
    if (!isInitialized) {
        return false;
    }
    
    if (esp_now_del_peer(peerMac) != ESP_OK) {
        return false;
    }
    
    return true;
}

bool ESPNowHandler::addSenderPeer() {
    // Get the configured sender MAC address
    const uint8_t* senderMac = getSenderMacAddress();
    return addPeer(senderMac);
}

void ESPNowHandler::listPeers() {
    if (!isInitialized) {
        return;
    }
    
    // Get the number of peers
    esp_now_peer_num_t peerNum;
    if (esp_now_get_peer_num(&peerNum) != ESP_OK) {
        return;
    }
    
    Serial.printf("Peers: %d\n", peerNum.total_num);
}

bool ESPNowHandler::sendRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command, const uint8_t* peerMac) {
    if (!isInitialized) {
        Serial.println("ESP-NOW not initialized, cannot send relay command");
        return false;
    }
    
    // Create the relay command
    RelayCommand cmd = createRelayCommand(relayIndex, durationMs, command);
    
    // Determine target MAC
    uint8_t targetMac[6];
    if (peerMac != nullptr) {
        memcpy(targetMac, peerMac, 6);
    } else {
        // Use broadcast address
        memset(targetMac, 0xFF, 6);
    }
    
    // Send the command directly - peer was already added during setup()
    // No need to re-add peer on every send (this was causing interference!)
    esp_err_t result = esp_now_send(targetMac, reinterpret_cast<const uint8_t*>(&cmd), sizeof(cmd));
    
    if (result == ESP_OK) {
        Serial.printf("Relay command sent: index=%u, duration=%ums, cmd=%u\n", 
                     relayIndex, durationMs, command);
        return true;
    } else {
        Serial.printf("Failed to send relay command: 0x%02X\n", result);
        return false;
    }
}

bool ESPNowHandler::broadcastRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    return sendRelayCommand(relayIndex, durationMs, command, nullptr);
}

