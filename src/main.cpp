#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include "sensor_data.h"
#include "sd_card.h"
#include "espnow_handler.h"
#include "config.h"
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