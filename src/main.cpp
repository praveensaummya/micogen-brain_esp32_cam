#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include "sensor_data.h"
#include "sd_card.h"
#include "espnow_handler.h"
#include "config.h"
#include "relay_command.h"
#include "ESP32FtpServer_MMC.h"
#include "ftp_server_config.h"

// Global variables
static sensor_data_t receivedData;
static bool dataReceived = false;
static unsigned long lastReceiveTime = 0;
static ESPNowHandler espNowHandler;

// FTP Server instance
static FtpServer ftpServer;

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    
    Serial.println("=== ESP32 CAMERA + FTP SERVER SYSTEM ===");
    Serial.println("Initializing system components...");
    
    // Initialize SD card first (without WiFi)
    Serial.println("📁 Initializing SD Card...");
    initMicroSDCard();
    
    // Initialize ESP-NOW using the proper handler
    Serial.println("📡 Initializing ESP-NOW...");
    if (!espNowHandler.initialize()) {
        Serial.println("❌ ESP-NOW init failed");
        return;
    }
    
    // Set callback data for ESP-NOW handler
    espNowHandler.setCallbackData(&receivedData, &dataReceived, &lastReceiveTime);
    
    // Add the sender as a peer
    const uint8_t* senderMac = getSenderMacAddress();
    if (espNowHandler.addPeer(senderMac)) {
        Serial.println("✅ ESP-NOW Peer added successfully");
    } else {
        Serial.println("❌ ESP-NOW Peer add failed");
    }
    
    // Add esp8266_suvo as a peer for relay control
    #if ESPNOW_SUVO_BROADCAST
    Serial.println("📡 Using broadcast for esp8266_suvo relay commands");
    #else
    const uint8_t* suvoMac = getSuvoMacAddress();
    if (espNowHandler.addPeer(suvoMac)) {
        Serial.println("✅ ESP8266 Suvo Peer added successfully");
        Serial.print("Suvo MAC: ");
        Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X\n", 
                     suvoMac[0], suvoMac[1], suvoMac[2], 
                     suvoMac[3], suvoMac[4], suvoMac[5]);
    } else {
        Serial.println("⚠️ ESP8266 Suvo Peer add failed (will use broadcast)");
    }
    #endif
    
    // Initialize WiFi for FTP server (STA mode)
    Serial.println("🌐 Initializing WiFi for FTP server...");
    initWiFiAfterESPNOW();
    
    // Initialize FTP Server (after WiFi is ready)
    Serial.println("🗄️ Starting FTP Server...");
    Serial.println("🔑 FTP Credentials: " + String(FTP_USERNAME) + "/" + String(FTP_PASSWORD));
    Serial.println("🌐 FTP Server will be available on IP: " + WiFi.localIP().toString());
    Serial.println("📋 FTP Port: " + String(FTP_CTRL_PORT));
    
    ftpServer.begin(FTP_USERNAME, FTP_PASSWORD);
    
    Serial.println("=== SYSTEM INITIALIZATION COMPLETE ===");
    Serial.println("✅ ESP-NOW: Receiving sensor data");
    Serial.println("✅ SD Card: Logging to rotating CSV files");
    Serial.println("✅ FTP Server: Ready for file access");
    Serial.println("🌐 WiFi: Connected - " + WiFi.localIP().toString());
    Serial.println("🚀 System ready - All services operational!");
}

void loop() {
    // Handle ESP-NOW data reception
    if (dataReceived) {
        // Reset the data received flag
        dataReceived = false;
    }
    
    // Handle FTP server connections and commands
    #if FTP_SERVER_ENABLED
    ftpServer.handleFTP();
    #endif
    
    // Periodic system status check (every 30 seconds)
    static unsigned long lastStatusCheck = 0;
    static unsigned long lastFtpStatusCheck = 0;
    
    if (millis() - lastStatusCheck > 30000) {
        lastStatusCheck = millis();
        
        Serial.println("=== System Status ===");
        Serial.println(espNowHandler.getStatusString());
        Serial.println(getSTAStatus());
        Serial.println(getSDCardStatistics());
        
        // Check for data timeout
        if (millis() - lastReceiveTime > DATA_TIMEOUT_MS) {
            Serial.println("⚠️ WARNING: No data received for over 1 minute");
        }
    }
    
    // FTP server status check (every 60 seconds)
    #if FTP_SERVER_ENABLED
    if (millis() - lastFtpStatusCheck > 60000) {
        lastFtpStatusCheck = millis();
        if (ftpServer.isConnected()) {
            Serial.println("🔗 FTP Client connected");
        }
    }
    #endif
    
    // Small delay to prevent excessive CPU usage
    delay(10);
}

// --- Relay Control Functions ---

/**
 * @brief Turn on a relay for a specified duration
 * @param relayIndex Relay index (0-7)
 * @param durationMs Duration in milliseconds (0 = turn off)
 * @return true if command was sent successfully
 */
bool setRelayDuration(uint8_t relayIndex, uint32_t durationMs) {
    uint8_t command = (durationMs > 0) ? CMD_PULSE : CMD_OFF;
    
    #if ESPNOW_SUVO_BROADCAST
    return espNowHandler.broadcastRelayCommand(relayIndex, durationMs, command);
    #else
    return espNowHandler.sendRelayCommand(relayIndex, durationMs, command, getSuvoMacAddress());
    #endif
}

/**
 * @brief Turn on a relay indefinitely
 * @param relayIndex Relay index (0-7)
 * @return true if command was sent successfully
 */
bool turnRelayOn(uint8_t relayIndex) {
    #if ESPNOW_SUVO_BROADCAST
    return espNowHandler.broadcastRelayCommand(relayIndex, 0, CMD_ON);
    #else
    return espNowHandler.sendRelayCommand(relayIndex, 0, CMD_ON, getSuvoMacAddress());
    #endif
}

/**
 * @brief Turn off a relay
 * @param relayIndex Relay index (0-7)
 * @return true if command was sent successfully
 */
bool turnRelayOff(uint8_t relayIndex) {
    #if ESPNOW_SUVO_BROADCAST
    return espNowHandler.broadcastRelayCommand(relayIndex, 0, CMD_OFF);
    #else
    return espNowHandler.sendRelayCommand(relayIndex, 0, CMD_OFF, getSuvoMacAddress());
    #endif
}

/**
 * @brief Control all relays
 * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
 * @param durationMs Duration in milliseconds (for PULSE)
 * @return true if command was sent successfully
 */
bool controlAllRelays(uint8_t command, uint32_t durationMs = 0) {
    #if ESPNOW_SUVO_BROADCAST
    return espNowHandler.broadcastRelayCommand(RELAY_INDEX_ALL, durationMs, command);
    #else
    return espNowHandler.sendRelayCommand(RELAY_INDEX_ALL, durationMs, command, getSuvoMacAddress());
    #endif
}