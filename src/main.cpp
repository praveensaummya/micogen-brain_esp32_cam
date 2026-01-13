#include <Arduino.h>
#include <WiFi.h>
#include "sensor_data.h"
#include "sd_card.h"
#include "mqtt_broker_pico.h"
#include "data_processor.h"
#include "config.h"
#include "relay_command.h"
#include "ESP32FtpServer_MMC.h"
#include "ftp_server_config.h"

// Global variables
static sensor_data_t receivedData;
static bool dataReceived = false;
static unsigned long lastReceiveTime = 0;

// Data processor instance
static DataProcessor dataProcessor;

// PicoMQTT broker instance
static PicoMQTTBroker mqttBroker(dataProcessor);

// FTP Server instance
static FtpServer ftpServer;

// Forward declarations for relay control functions
void handleSerialCommands();
bool setRelayDuration(uint8_t relayIndex, uint32_t durationMs);
bool turnRelayOn(uint8_t relayIndex);
bool turnRelayOff(uint8_t relayIndex);
bool controlAllRelays(uint8_t command, uint32_t durationMs = 0);

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    
    Serial.println("=== ESP32 CAMERA + FTP SERVER SYSTEM ===");
    Serial.println("Initializing system components...");
    
    // Initialize SD card first (without WiFi)
    Serial.println("📁 Initializing SD Card...");
    initMicroSDCard();
    
    // Initialize PicoMQTT broker
    Serial.println("📡 Initializing PicoMQTT Broker...");
    if (!mqttBroker.initialize(1883, MQTT_CLIENT_ID_MAIN)) {
        Serial.println("❌ PicoMQTT Broker init failed");
        return;
    }
    
    Serial.println("✅ PicoMQTT Broker initialized successfully");
    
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
    Serial.println("✅ MQTT: Sensor data collection");
    Serial.println("✅ SD Card: Logging to rotating CSV files");
    Serial.println("✅ FTP Server: Ready for file access");
    Serial.println("🌐 WiFi: Connected - " + WiFi.localIP().toString());
    Serial.println("🚀 System ready - All services operational!");
}

void loop() {
    // Handle serial commands for relay control
    handleSerialCommands();
    
    // Handle MQTT data reception (processed automatically by PicoMQTT)
    
    // Update PicoMQTT broker
    mqttBroker.update();
    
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
        Serial.println(mqttBroker.getStatusString());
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

    Serial.printf("🔧 Relay control: index=%u, duration=%ums, cmd=%u\n", relayIndex, durationMs, command);
    
    // Publish to the correct CONTROL topic so ESP8266 client receives it
    return mqttBroker.publishRelayCommand(relayIndex, durationMs, command);
}

/**
 * @brief Turn on a relay indefinitely
 * @param relayIndex Relay index (0-7)
 * @return true if command was sent successfully
 */
bool turnRelayOn(uint8_t relayIndex) {
    Serial.printf("🔧 Turning relay %u ON\n", relayIndex);
    return mqttBroker.publishRelayCommand(relayIndex, 0, CMD_ON);
}

/**
 * @brief Turn off a relay
 * @param relayIndex Relay index (0-7)
 * @return true if command was sent successfully
 */
bool turnRelayOff(uint8_t relayIndex) {
    Serial.printf("🔧 Turning relay %u OFF\n", relayIndex);
    return mqttBroker.publishRelayCommand(relayIndex, 0, CMD_OFF);
}

/**
 * @brief Control all relays
 * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
 * @param durationMs Duration in milliseconds (for PULSE)
 * @return true if command was sent successfully
 */
bool controlAllRelays(uint8_t command, uint32_t durationMs) {
    Serial.printf("🔧 Controlling ALL relays with command %u, duration %ums\n", command, durationMs);
    
    // Use RELAY_INDEX_ALL (255) to control all relays
    return mqttBroker.publishRelayCommand(RELAY_INDEX_ALL, durationMs, command);
}

/**
 * @brief Parse and execute serial commands for relay control
 * Supported commands:
 *   RELAY ON <0-7>      - Turn on a specific relay
 *   RELAY OFF <0-7>     - Turn off a specific relay
 *   RELAY PULSE <0-7> <ms> - Pulse a relay for a duration
 *   RELAY ALL ON        - Turn on all relays
 *   RELAY ALL OFF       - Turn off all relays
 *   STATUS              - Show system status
 *   HELP                - Show available commands
 */
void handleSerialCommands() {
    if (Serial.available() > 0) {
        String command = Serial.readStringUntil('\n');
        command.trim();
        command.toUpperCase();
        
        if (command.length() == 0) return;
        
        Serial.println("Command: " + command);
        
        // Parse RELAY commands
        if (command.startsWith("RELAY")) {
            String args = command.substring(5);
            args.trim();
            
            if (args == "ON" || args == "ALL ON") {
                // Turn on all relays
                if (controlAllRelays(CMD_ON)) {
                    Serial.println("✅ All relays turned ON");
                } else {
                    Serial.println("❌ Failed to turn on all relays");
                }
            } else if (args.startsWith("ON")) {
                String arg = args.substring(2);
                arg.trim();
                int relayNum = arg.toInt();
                if (relayNum >= 0 && relayNum < 8) {
                    if (turnRelayOn(relayNum)) {
                        Serial.printf("✅ Relay %d turned ON\n", relayNum);
                    } else {
                        Serial.printf("❌ Failed to turn on relay %d\n", relayNum);
                    }
                } else {
                    Serial.println("❌ Invalid relay number (0-7)");
                }
            } else if (args == "OFF" || args == "ALL OFF") {
                // Turn off all relays
                if (controlAllRelays(CMD_OFF)) {
                    Serial.println("✅ All relays turned OFF");
                } else {
                    Serial.println("❌ Failed to turn off all relays");
                }
            } else if (args.startsWith("OFF")) {
                String arg = args.substring(3);
                arg.trim();
                int relayNum = arg.toInt();
                if (relayNum >= 0 && relayNum < 8) {
                    if (turnRelayOff(relayNum)) {
                        Serial.printf("✅ Relay %d turned OFF\n", relayNum);
                    } else {
                        Serial.printf("❌ Failed to turn off relay %d\n", relayNum);
                    }
                } else {
                    Serial.println("❌ Invalid relay number (0-7)");
                }
            } else if (args.startsWith("PULSE")) {
                String arg = args.substring(5);
                arg.trim();
                
                // Find the space between relay number and duration
                int spacePos = arg.indexOf(' ');
                if (spacePos > 0) {
                    String relayStr = arg.substring(0, spacePos);
                    String durationStr = arg.substring(spacePos + 1);
                    
                    int relayNum = relayStr.toInt();
                    unsigned long duration = durationStr.toInt();
                    
                    if (relayNum >= 0 && relayNum < 8 && duration > 0) {
                        if (setRelayDuration(relayNum, duration)) {
                            Serial.printf("✅ Relay %d pulsed for %lu ms\n", relayNum, duration);
                        } else {
                            Serial.printf("❌ Failed to pulse relay %d\n", relayNum);
                        }
                    } else {
                        Serial.println("❌ Invalid pulse parameters");
                    }
                } else {
                    Serial.println("❌ Usage: RELAY PULSE <0-7> <duration_ms>");
                }
            } else {
                Serial.println("❌ Unknown RELAY command. Use: ON, OFF, or PULSE");
            }
        } else if (command == "STATUS") {
            Serial.println("=== System Status ===");
            Serial.println(mqttBroker.getStatusString());
            Serial.println(getSTAStatus());
            Serial.println(getSDCardStatistics());
        } else if (command == "HELP") {
            Serial.println("=== Available Commands ===");
            Serial.println("  RELAY ON <0-7>        - Turn on a specific relay");
            Serial.println("  RELAY OFF <0-7>       - Turn off a specific relay");
            Serial.println("  RELAY PULSE <0-7> <ms>- Pulse a relay for duration");
            Serial.println("  RELAY ALL ON          - Turn on all relays");
            Serial.println("  RELAY ALL OFF         - Turn off all relays");
            Serial.println("  STATUS                - Show system status");
            Serial.println("  HELP                  - Show this help");
        } else {
            Serial.println("❌ Unknown command. Type HELP for available commands.");
        }
    }
}