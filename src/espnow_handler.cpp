#include "../include/espnow_handler.h"
#include "sd_card.h"
#include "../include/wifi_config.h"

// Global variables for callback communication (must be static for ESP-NOW)
sensor_data_t* ESPNowHandler::g_receivedData = nullptr;
bool* ESPNowHandler::g_dataReceived = nullptr;
unsigned long* ESPNowHandler::g_lastDataTime = nullptr;

ESPNowHandler::ESPNowHandler() : macAddress(""), isInitialized(false) {
}

void ESPNowHandler::onDataReceived(const uint8_t* mac, const uint8_t* incomingData, int len) {
    // Copies the sender mac address to a string
    char macStr[18];
    Serial.print("Packet received from: ");
    snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    Serial.println(macStr);
    
    if (g_receivedData && g_dataReceived && g_lastDataTime) {
        if (len == sizeof(sensor_data_t)) {
            memcpy(g_receivedData, incomingData, sizeof(sensor_data_t));
            *g_dataReceived = true;
            *g_lastDataTime = millis();
            
            // Save data to SD card immediately
            saveDataToSD(*g_receivedData);
            
            Serial.printf("Board ID: %u bytes\n", len);
            Serial.printf("AHT21 Temperature: %4.2f °C\n", g_receivedData->aht21_temperature);
            Serial.printf("AHT21 Humidity: %4.2f %%\n", g_receivedData->aht21_humidity);
            Serial.printf("DHT22 Temperature: %4.2f °C\n", g_receivedData->dht22_temperature);
            Serial.printf("DHT22 Humidity: %4.2f %%\n", g_receivedData->dht22_humidity);
            Serial.printf("Soil Moisture: %4.2f %%\n", g_receivedData->soil_moisture);
            Serial.printf("DS18B20 Temperature: %4.2f °C\n", g_receivedData->ds18b20_temp);
            Serial.printf("ENS TVOC: %u\n", g_receivedData->ens_tvoc);
            Serial.printf("ENS eCO2: %u\n", g_receivedData->ens_eco2);
            Serial.printf("ENS AQI: %u\n", g_receivedData->ens_aqi);
            Serial.printf("LDR Light: %4.2f %%\n", g_receivedData->ldr_light_percentage);
            Serial.printf("Status: %s\n", g_receivedData->status);
            Serial.println();
        } else {
            Serial.printf("Data length error: %d bytes\n", len);
        }
    }
}



bool ESPNowHandler::initialize() {
    // Set the device as a Station and Soft Access Point simultaneously (like in sample)
    WiFi.mode(WIFI_AP_STA);
    
    // Set up Access Point with a known SSID for sender to sync with
    WiFi.softAP("ESP32_RECEIVER", "password123");
    delay(100);
    Serial.print("Access Point IP: ");
    Serial.println(WiFi.softAPIP());
    
    // Set device as a Wi-Fi Station
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(1000);
        Serial.println("Setting as a Wi-Fi Station..");
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("Station IP Address: ");
        Serial.println(WiFi.localIP());
        Serial.print("Wi-Fi Channel: ");
        Serial.println(WiFi.channel());
    } else {
        Serial.println("Failed to connect to WiFi, continuing with AP mode only");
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
    
    // Get MAC address of this device
    macAddress = WiFi.macAddress();
    
    // Print channel info for sender reference
    Serial.printf("ESP-NOW Receiver ready on channel %d\n", WiFi.channel());
    Serial.println("Sender should scan for SSID: ESP32_RECEIVER");
    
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

