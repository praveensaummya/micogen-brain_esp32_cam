#include "espnow_relay.h"

// Initialize static instance pointer
ESPNowRelayHandler* ESPNowRelayHandler::instance = nullptr;

ESPNowRelayHandler::ESPNowRelayHandler() 
    : isInitialized(false), currentChannel(0), commandCallback(nullptr), hasTargetMac(false) {
    // Set instance pointer for static callback
    instance = this;
}

void ESPNowRelayHandler::handleDataReceived(uint8_t* mac, uint8_t* data, uint8_t len) {
    Serial.println("ESP-NOW data received");
    
    if (len == sizeof(RelayCommand)) {
        RelayCommand* cmd = reinterpret_cast<RelayCommand*>(data);
        
        if (validateRelayCommand(cmd)) {
            Serial.printf("Valid relay command: index=%u, duration=%ums, cmd=%u\n",
                         cmd->relayIndex, cmd->durationMs, cmd->command);
            
            // Store target MAC when first message is received
            if (!hasTargetMac) {
                memcpy(targetMac, mac, 6);
                hasTargetMac = true;
                Serial.print("Target MAC set to: ");
                Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X\n",
                             targetMac[0], targetMac[1], targetMac[2],
                             targetMac[3], targetMac[4], targetMac[5]);
            }
            
            // Call the registered callback if available
            if (commandCallback) {
                commandCallback(cmd->relayIndex, cmd->durationMs, cmd->command);
            }
        } else {
            Serial.println("Invalid relay command received");
            Serial.printf("Magic: 0x%02X, Checksum: 0x%02X (expected: ",
                         cmd->magic, cmd->checksum);
            // Calculate and print expected checksum
            uint8_t expected = calculateRelayCommandChecksum(cmd);
            Serial.printf("0x%02X)\n", expected);
        }
    } else {
        Serial.printf("Unexpected data length: %u bytes (expected %u)\n", 
                     len, sizeof(RelayCommand));
    }
}

uint8_t ESPNowRelayHandler::scanForESP32Receiver() {
    Serial.println("Scanning for ESP32_RECEIVER AP...");
    
    // Disable WiFi before scanning
    WiFi.disconnect();
    delay(100);
    
    // Scan for networks
    int networks = WiFi.scanNetworks();
    Serial.printf("Found %d networks\n", networks);
    
    uint8_t foundChannel = 0;
    
    for (int i = 0; i < networks; i++) {
        String ssid = WiFi.SSID(i);
        Serial.printf("  %d: %s (ch:%d, rssi:%d)\n", 
                     i + 1, ssid.c_str(), WiFi.channel(i), WiFi.RSSI(i));
        
        if (ssid == "ESP32_RECEIVER") {
            foundChannel = WiFi.channel(i);
            Serial.printf("Found ESP32_RECEIVER on channel %d\n", foundChannel);
            break;
        }
    }
    
    // Clear scan results
    WiFi.scanDelete();
    
    return foundChannel;
}

bool ESPNowRelayHandler::initialize() {
    // First, scan for the ESP32_RECEIVER AP to get the correct channel
    currentChannel = scanForESP32Receiver();
    
    if (currentChannel == 0) {
        Serial.println("WARNING: ESP32_RECEIVER not found, using default channel 1");
        currentChannel = 1;
    }
    
    return initialize(currentChannel);
}

bool ESPNowRelayHandler::initialize(uint8_t channel) {
    currentChannel = channel;
    
    // Set WiFi mode to station
    WiFi.mode(WIFI_STA);
    
    // Initialize ESP-NOW
    if (esp_now_init() != 0) {
        Serial.println("ESP-NOW init failed");
        isInitialized = false;
        return false;
    }
    
    // Set WiFi channel
    WiFi.channel(currentChannel);
    
    // Set self role and register receive callback
    esp_now_set_self_role(ESP_NOW_ROLE_SLAVE);
    esp_now_register_recv_cb(onDataRecv);
    
    // Set default target MAC (broadcast)
    memset(targetMac, 0xFF, 6);
    hasTargetMac = false;
    
    isInitialized = true;
    Serial.printf("ESP-NOW Relay initialized on channel %d\n", currentChannel);
    
    return true;
}

bool ESPNowRelayHandler::isReady() const {
    return isInitialized;
}

void ESPNowRelayHandler::setTargetMac(const uint8_t* mac) {
    memcpy(targetMac, mac, 6);
    hasTargetMac = true;
    Serial.print("Target MAC set to: ");
    Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X\n",
                 targetMac[0], targetMac[1], targetMac[2],
                 targetMac[3], targetMac[4], targetMac[5]);
}

void ESPNowRelayHandler::setCallback(RelayCommandCallback callback) {
    commandCallback = callback;
}

bool ESPNowRelayHandler::addPeer(const uint8_t* mac) {
    if (!isInitialized) {
        Serial.println("ESP-NOW not initialized");
        return false;
    }
    
    // ESP8266 uses simple API - just add peer directly
    // Cast to u8* for ESP8266 ESP-NOW API compatibility
    u8* peerMac = const_cast<u8*>(mac);
    
    // Check if peer already exists
    if (esp_now_is_peer_exist(peerMac)) {
        Serial.println("Peer already exists, removing first");
        esp_now_del_peer(peerMac);
    }
    
    // Add peer with channel and no encryption
    // ESP8266: role, mac, channel, key (null), key_len
    int result = esp_now_add_peer(peerMac, ESP_NOW_ROLE_SLAVE, currentChannel, NULL, 0);
    
    if (result != ERR_OK) {
        Serial.printf("Failed to add peer, error code: %d\n", result);
        return false;
    }
    
    Serial.println("Peer added successfully");
    return true;
}

uint8_t ESPNowRelayHandler::getChannel() const {
    return currentChannel;
}

void ESPNowRelayHandler::printStatus() const {
    Serial.println("=== ESP-NOW Relay Status ===");
    Serial.printf("  Initialized: %s\n", isInitialized ? "Yes" : "No");
    Serial.printf("  Channel: %d\n", currentChannel);
    Serial.printf("  Has Target MAC: %s\n", hasTargetMac ? "Yes" : "No");
    if (hasTargetMac) {
        Serial.printf("  Target MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                     targetMac[0], targetMac[1], targetMac[2],
                     targetMac[3], targetMac[4], targetMac[5]);
    }
    Serial.printf("  Callback set: %s\n", commandCallback ? "Yes" : "No");
}

// Static callback that delegates to instance method
void ESPNowRelayHandler::onDataRecv(uint8_t* mac, uint8_t* data, uint8_t len) {
    if (instance != nullptr) {
        instance->handleDataReceived(mac, data, len);
    } else {
        Serial.println("ESPNowRelayHandler instance not set!");
    }
}
