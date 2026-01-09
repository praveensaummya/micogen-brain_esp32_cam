#include "espnow_comm.h"
#include "wifi_channel_scanner.h"
#include "esp_wifi.h"

//MAC Address of the receiver 
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

//SSID for receiver's Access Point (for channel synchronization)
constexpr char RECEIVER_SSID[] = "ESP32_RECEIVER";

esp_now_peer_info_t peerInfo;

ESPNOWComm::ESPNOWComm() : _initialized(false), _errorLogged(false), _currentChannel(0) {
    // Copy broadcast address to class member
    memcpy(_broadcastAddress, broadcastAddress, 6);
}

// Static method: Get WiFi channel for a specific SSID (scans all channels)
int32_t ESPNOWComm::getWiFiChannel(const char* ssid) {
    Serial.printf("Scanning for SSID: %s\n", ssid);
    if (int32_t n = WiFi.scanNetworks()) {
        for (uint8_t i=0; i<n; i++) {
            if (!strcmp(ssid, WiFi.SSID(i).c_str())) {
                Serial.printf("Found SSID '%s' on channel %d\n", ssid, WiFi.channel(i));
                return WiFi.channel(i);
            }
        }
    }
    Serial.printf("WARNING: SSID '%s' not found during scan\n", ssid);
    return 0;
}

bool ESPNOWComm::initialize() {
    Serial.println("Initializing ESP-NOW sender with channel synchronization...");
    
    // Set device as a Wi-Fi Station
    WiFi.mode(WIFI_STA);

    // Scan for receiver's Access Point to get channel
    Serial.printf("Scanning for receiver AP: %s\n", RECEIVER_SSID);
    int32_t channel = getWiFiChannel(RECEIVER_SSID);
    
    if (channel == 0) {
        Serial.println("ERROR: Could not find ESP32_RECEIVER network!");
        Serial.println("Make sure receiver is running and ESP32_RECEIVER AP is available");
        Serial.println("Continuing with default channel 1...");
        channel = 1;
    } else {
        Serial.printf("Found ESP32_RECEIVER on channel %d\n", channel);
    }

    // Set WiFi channel for ESP-NOW
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
    
    Serial.printf("ESP-NOW will use channel: %d\n", channel);

    // Init ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return false;
    }

    // Once ESPNow is successfully Init, we will register for Send CB to
    // get the status of Transmitted packet
    esp_now_register_send_cb(esp_now_send_cb_t(OnDataSent));
    
    // Register peer
    memcpy(peerInfo.peer_addr, _broadcastAddress, 6);
    peerInfo.channel = channel;  // Use the same channel as receiver
    peerInfo.encrypt = false;
    
    // Add peer        
    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Failed to add peer");
        return false;
    }
    
    _initialized = true;
    _currentChannel = channel;
    Serial.println("ESP-NOW Sender ready on channel " + String(channel));
    Serial.println("Sender should now be able to communicate with receiver");
    return true;
}

bool ESPNOWComm::initializeOnChannel(uint8_t channel) {
    Serial.println("Initializing ESP-NOW communication on specific channel...");
    
    if (channel < 1 || channel > 13) {
        Serial.printf("❌ Invalid channel %d (must be 1-13)\n", channel);
        return false;
    }
    
    // Set WiFi mode and channel
    WiFi.mode(WIFI_STA);
    WiFi.channel(channel);
    
    // Small delay to ensure WiFi interface is properly initialized
    delay(100);
    
    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return false;
    }
    
    // Register callback function
    esp_now_register_send_cb(OnDataSent);
    
    // Register peer with specific channel
    esp_now_peer_info_t peerInfo;
    memset(&peerInfo, 0, sizeof(peerInfo));
    memcpy(peerInfo.peer_addr, _broadcastAddress, 6);
    peerInfo.channel = channel;  // Use specified channel
    peerInfo.encrypt = false; // No encryption
    
    // Add peer with error handling
    esp_err_t peerResult = esp_now_add_peer(&peerInfo);
    if (peerResult != ESP_OK) {
        Serial.print("Failed to add peer. Error: ");
        Serial.println(peerResult);
        
        // Try alternative initialization sequence
        Serial.println("Retrying with alternative method...");
        
        // Clear any existing peers first
        esp_now_del_peer(_broadcastAddress);
        delay(100);
        
        // Retry adding peer
        peerResult = esp_now_add_peer(&peerInfo);
        if (peerResult != ESP_OK) {
            Serial.print("Failed to add peer on retry. Error: ");
            Serial.println(peerResult);
            return false;
        }
    }
    
    _initialized = true;
    _errorLogged = false; // Reset error logging state
    _currentChannel = channel;
    Serial.println("ESP-NOW initialized successfully on specific channel");
    Serial.printf("📡 ESP-NOW using channel: %d\n", _currentChannel);
    printPeerInfo();
    
    return true;
}

bool ESPNOWComm::switchChannel(uint8_t newChannel) {
    if (!_initialized) {
        Serial.println("❌ Cannot switch channel: ESP-NOW not initialized");
        return false;
    }
    
    if (newChannel < 1 || newChannel > 13) {
        Serial.printf("❌ Invalid channel %d (must be 1-13)\n", newChannel);
        return false;
    }
    
    if (newChannel == _currentChannel) {
        Serial.printf("ℹ️ Already on channel %d\n", newChannel);
        return true;
    }
    
    Serial.printf("🔄 Switching ESP-NOW from channel %d to channel %d...\n", 
                 _currentChannel, newChannel);
    
    // Remove existing peer
    esp_err_t delResult = esp_now_del_peer(_broadcastAddress);
    if (delResult != ESP_OK) {
        Serial.printf("❌ Failed to remove peer: %d\n", delResult);
        return false;
    }
    
    // Switch WiFi channel
    WiFi.channel(newChannel);
    delay(100);
    
    // Add peer with new channel
    esp_now_peer_info_t peerInfo;
    memset(&peerInfo, 0, sizeof(peerInfo));
    memcpy(peerInfo.peer_addr, _broadcastAddress, 6);
    peerInfo.channel = newChannel;
    peerInfo.encrypt = false;
    
    esp_err_t addResult = esp_now_add_peer(&peerInfo);
    if (addResult != ESP_OK) {
        Serial.printf("❌ Failed to add peer on new channel: %d\n", addResult);
        
        // Try to restore old channel peer
        WiFi.channel(_currentChannel);
        esp_now_peer_info_t oldPeerInfo;
        memset(&oldPeerInfo, 0, sizeof(oldPeerInfo));
        memcpy(oldPeerInfo.peer_addr, _broadcastAddress, 6);
        oldPeerInfo.channel = _currentChannel;
        oldPeerInfo.encrypt = false;
        esp_now_add_peer(&oldPeerInfo);
        
        return false;
    }
    
    _currentChannel = newChannel;
    Serial.printf("✅ Successfully switched ESP-NOW to channel %d\n", newChannel);
    
    return true;
}

void ESPNOWComm::OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("Last Packet Status: ");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

bool ESPNOWComm::sendSensorData(const sensor_data_t& sensorData) {
    if (!_initialized) {
        // Only print error message once
        if (!_errorLogged) {
            Serial.println("ESP-NOW not initialized - please check ESP32#2 is running and MAC address is correct");
            _errorLogged = true;
        }
        return false;
    }
    
    Serial.println("Preparing ESP-NOW transmission...");
    
    // Send data via ESP-NOW (direct binary transmission)
    esp_err_t result = esp_now_send(_broadcastAddress, (uint8_t *) &sensorData, sizeof(sensorData));
    
    if (result == ESP_OK) {
        Serial.println("ESP-NOW data sent successfully");
        Serial.printf("AHT21: T=%.1f°C, H=%.1f%% %s | DHT22: T=%.1f°C, H=%.1f%% %s\n",
                     sensorData.aht21_temperature, sensorData.aht21_humidity,
                     sensorData.aht21_valid ? "OK" : "ERR",
                     sensorData.dht22_temperature, sensorData.dht22_humidity,
                     sensorData.dht22_valid ? "OK" : "ERR");
        Serial.printf("Other: Soil=%d%%, DS18B20=%.1f°C, TVOC=%d, eCO2=%d, AQI=%d, LDR=%.1f%%\n",
                     (int)sensorData.soil_moisture, sensorData.ds18b20_temp,
                     sensorData.ens_tvoc, sensorData.ens_eco2,
                     sensorData.ens_aqi, sensorData.ldr_light_percentage);
        return true;
    } else {
        Serial.println("Error sending ESP-NOW data");
        Serial.printf("Error code: %d\n", result);
        return false;
    }
}

void ESPNOWComm::printPeerInfo() {
    Serial.println("=== ESP-NOW Peer Information ===");
    Serial.print("Target MAC Address: ");
    for (int i = 0; i < 6; i++) {
        Serial.printf("%02X", _broadcastAddress[i]);
        if (i < 5) Serial.print(":");
    }
    Serial.println();
    Serial.print("Local MAC Address: ");
    Serial.println(WiFi.macAddress());
    Serial.printf("Current Channel: %d\n", _currentChannel);
    Serial.printf("WiFi Channel: %d\n", WiFi.channel());
    Serial.println("================================");
}