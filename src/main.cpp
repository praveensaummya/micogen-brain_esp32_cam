#include <Arduino.h>
#include <WiFi.h>
#include <esp_bt.h>
#include <time.h>
#include "sensor_data.h"
#include "sd_card.h"
#include "mqtt_broker_pico.h"
#include "data_processor.h"
#include "supabase.h"
#include "config.h"
#include "relay_command.h"
#include "wifi_manager.h"
#include "wifi_provisioner.h"
#include "node_status.h"
#include "growing_config.h"
#include "ESP32FtpServer_MMC.h"
#include "ftp_server_config.h"

// Global variables
static sensor_data_t receivedData;
static bool dataReceived = false;
static unsigned long lastReceiveTime = 0;

// Time sync variables
static bool ntpTimeSynced = false;
static unsigned long lastNtpSyncAttempt = 0;
static unsigned long lastTimePublish = 0;
static const unsigned long NTP_SYNC_INTERVAL = 3600000; // 1 hour
static const unsigned long TIME_PUBLISH_INTERVAL = 60000; // 1 minute

// Data processor instance
static DataProcessor dataProcessor;

// Supabase REST client (global so other modules can enqueue)
SupabaseClient supabase;

// PicoMQTT broker instance
PicoMQTTBroker mqttBroker(dataProcessor);

// FTP Server instance
static FtpServer ftpServer;

// Forward declarations for relay control functions
void handleSerialCommands();
bool setRelayDuration(uint8_t relayIndex, uint32_t durationMs);
bool turnRelayOn(uint8_t relayIndex);
bool turnRelayOff(uint8_t relayIndex);
bool controlAllRelays(uint8_t command, uint32_t durationMs = 0);

// Forward declarations for fan control functions
bool setFanSpeed(uint8_t fanIndex, uint8_t speed);

// Forward declarations for Wi-Fi provisioning serial command handler
// (raw-case: Wi-Fi SSIDs and passwords are case-sensitive)
void handleWifiProvisionCommand(String args);

// Forward declarations for time functions
void initNtpTime();
bool syncNtpTime();
void handleTimeSyncToEsp8266();
void onStoredTimeReceived(uint32_t unixTime);

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    
    Serial.println("=== ESP32 CAMERA + FTP SERVER SYSTEM ===");
    Serial.println("Initializing system components...");
    
    // Load dashboard-configurable growing conditions from NVS (before the
    // broker starts so the scoring uses the persisted setpoints from row one)
    GrowingConfig::begin();

    // Reduce heat: lower CPU clock, disable unused Bluetooth, enable Wi-Fi power save
    setCpuFrequencyMhz(160);
    btStop();
    WiFi.setSleep(true);
    
    // Load the Wi-Fi uplink credentials from NVS BEFORE FarmWiFi::init()
    // (first boot seeds the compile-time defaults from secrets.h, so the
    // stored SSID is what the STA joins from now on - no more hardcoding).
    WifiProvision::load();

    // *** 1. Wi-Fi MUST be initialized first ***
    // wifi_manager owns the entire Wi-Fi lifecycle: WIFI_AP_STA + farm softAP
    // are started ONCE here, before any other subsystem touches Wi-Fi, so no
    // other code can ever downgrade the mode and kill the farm AP that both
    // client nodes depend on.
    Serial.println("📶 Bringing up farm network (AP) + internet uplink (STA)...");
    if (!FarmWiFi::init()) {
        Serial.println("❌ Farm AP failed to start - broker will have no network!");
        // Continue anyway: SD card logging still works without network
    }

    // Wi-Fi config portal: serves http://192.168.4.1 on the farm AP. Joining
    // "MushroomFarm_AP" from a phone/laptop pops the page (captive portal) to
    // view status or change the internet-uplink Wi-Fi (stored in NVS, applied
    // immediately, no reflash). The farm AP + broker are never interrupted.
    if (!WifiProvision::startPortal()) {
        Serial.println("❌ Wi-Fi config portal failed to start (port 80 / DNS)");
    } else {
        Serial.println("🌐 Wi-Fi config portal ready: http://" +
                       WiFi.softAPIP().toString() + "/ (join the farm AP)");
    }
    
    // 2. Initialize SD card (uses STA uplink only via FarmWiFi helpers)
    Serial.println("📁 Initializing SD Card...");
    initMicroSDCard();

    // Supabase cloud bridge
    supabase.begin();
    
    // Initialize PicoMQTT broker
    Serial.println("📡 Initializing PicoMQTT Broker...");
    if (!mqttBroker.initialize(1883, MQTT_CLIENT_ID_MAIN)) {
        Serial.println("❌ PicoMQTT Broker init failed");
        return;
    }
    
    Serial.println("✅ PicoMQTT Broker initialized successfully");
    
    // Pull the actuator's saved relay schedules so the node status registry
    // (and therefore the CSV dataset) is populated right after a hub reboot
    mqttBroker.requestRelaySchedules();
    
    // 3. Initialize FTP Server (Wi-Fi already up via FarmWiFi)
    Serial.println("🗄️ Starting FTP Server...");
    Serial.println("🔑 FTP Credentials: " + String(FTP_USERNAME) + "/********");
    Serial.println("🌐 FTP Server available on AP IP: " + WiFi.softAPIP().toString() +
                   " / STA IP: " + WiFi.localIP().toString());
    Serial.println("📋 FTP Port: " + String(FTP_CTRL_PORT));
    
    ftpServer.begin(FTP_USERNAME, FTP_PASSWORD);
    
    // Initialize NTP time
    Serial.println("🕐 Initializing NTP time sync...");
    initNtpTime();
    
    // Set stored time callback for fallback time from ESP8266
    mqttBroker.setStoredTimeCallback(onStoredTimeReceived);
    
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
    supabase.maintain();

    // When the actuator (swor) (re)connects, push cached schedules/state to it
    static bool lastActuatorOnline = false;
    bool actuatorOnline = NodeStatus::isActuatorOnline();
    if (actuatorOnline && !lastActuatorOnline) {
        supabase.onActuatorConnected();
    }
    lastActuatorOnline = actuatorOnline;
    
    // Keep the farm AP + STA uplink healthy (never downgrades Wi-Fi mode)
    FarmWiFi::maintain();
    
    // Serve the Wi-Fi config portal (HTTP :80 + captive-portal DNS on the AP)
    WifiProvision::handle();
    
    // Handle FTP server connections and commands
    #if FTP_SERVER_ENABLED
    ftpServer.handleFTP();
    #endif
    
    // Handle time sync - try NTP first, fallback to ESP8266 RTC
    handleTimeSyncToEsp8266();
    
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
    delay(20);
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
 * @brief Set fan speed via MQTT to ESP8266
 * @param fanIndex Fan index (1, 2) or 255 for all fans
 * @param speed Speed percentage (0-100)
 * @return true if command was sent successfully
 */
bool setFanSpeed(uint8_t fanIndex, uint8_t speed) {
    Serial.printf("🔧 Fan control: index=%u, speed=%u%%\n", fanIndex, speed);
    return mqttBroker.publishFanCommand(fanIndex, speed);
}

/**
 * @brief Parse and execute serial commands for relay control
 * Supported commands:
 *   RELAY ON <0-7>      - Turn on a specific relay
 *   RELAY OFF <0-7>     - Turn off a specific relay
 *   RELAY PULSE <0-7> <ms> - Pulse a relay for a duration
 *   RELAY ALL ON        - Turn on all relays
 *   RELAY ALL OFF       - Turn off all relays
 *   FAN <1,2,255> <0-100> - Set fan speed (1=Fan1, 2=Fan2, 255=Both)
 *   WIFI                - Show Wi-Fi uplink status + portal info
 *   WIFI SET <ssid> <password> - Change uplink Wi-Fi (NVS, applies now)
 *   WIFI SCAN           - Scan for nearby networks
 *   WIFI CLEAR          - Revert to firmware-default Wi-Fi credentials
 *   STATUS              - Show system status
 *   HELP                - Show available commands
 */
void handleSerialCommands() {
    if (Serial.available() > 0) {
        String command = Serial.readStringUntil('\n');
        command.trim();
        
        // WIFI commands are parsed from the RAW line BEFORE upper-casing:
        // Wi-Fi SSIDs and passwords are case-sensitive and must not be
        // mangled by the CLI's toUpperCase().
        if (command == "WIFI" || command.startsWith("WIFI ")) {
            Serial.println("Command: " + command);
            handleWifiProvisionCommand(command.substring(4));
            return;
        }
        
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
        } else if (command.startsWith("SCHEDULE")) {
            // Parse SCHEDULE commands:
            //   SCHEDULE <0-7|ALL> <on_min> <off_min>  - enable periodic cycling
            //   SCHEDULE <0-7|ALL> CLEAR               - disable the schedule
            //   SCHEDULE ?                             - read back actuator configs
            String args = command.substring(8);
            args.trim();

            if (args == "?") {
                if (mqttBroker.requestRelaySchedules()) {
                    Serial.println("📖 Schedule read request sent (response appears on schedule/status)");
                } else {
                    Serial.println("❌ Failed to send schedule read request");
                }
            } else {
                int spacePos = args.indexOf(' ');
                if (spacePos <= 0) {
                    Serial.println("❌ Usage: SCHEDULE <0-7|ALL> <on_min> <off_min> | SCHEDULE <0-7|ALL> CLEAR | SCHEDULE ?");
                } else {
                    String relayStr = args.substring(0, spacePos);
                    String rest = args.substring(spacePos + 1);
                    rest.trim();

                    uint8_t relayIdx;
                    if (relayStr == "ALL") {
                        relayIdx = RELAY_INDEX_ALL;
                    } else {
                        int n = relayStr.toInt();
                        if (n < 0 || n >= 8) {
                            Serial.println("❌ Invalid relay number (0-7 or ALL)");
                            rest = "";  // force fallthrough to error
                            relayIdx = 255;
                        } else {
                            relayIdx = (uint8_t)n;
                        }
                    }

                    if (rest == "CLEAR") {
                        // Disable the schedule; durations are ignored when disabling
                        if (mqttBroker.publishRelaySchedule(relayIdx, false, 20, 20)) {
                            Serial.printf("✅ Schedule cleared for relay %s\n", relayStr.c_str());
                        } else {
                            Serial.println("❌ Failed to publish schedule clear");
                        }
                    } else if (rest.length() > 0) {
                        // Optional trailing fan action: "FAN <1|2|255> <0-100>"
                        uint8_t fanIdx = 0;
                        uint8_t fanSpd = 0;
                        bool fanArgsValid = true;
                        int fanPos = rest.indexOf(" FAN ");
                        if (fanPos > 0) {
                            String fanPart = rest.substring(fanPos + 5);
                            fanPart.trim();
                            rest = rest.substring(0, fanPos);
                            rest.trim();
                            int fsp = fanPart.indexOf(' ');
                            if (fsp > 0) {
                                long f = fanPart.substring(0, fsp).toInt();
                                long s = fanPart.substring(fsp + 1).toInt();
                                if ((f == 1 || f == 2 || f == 255) && s >= 0 && s <= 100) {
                                    fanIdx = (uint8_t)f;
                                    fanSpd = (uint8_t)s;
                                } else {
                                    Serial.println("❌ Invalid FAN parameters. Use: FAN <1|2|255> <0-100>");
                                    fanArgsValid = false;
                                }
                            } else {
                                Serial.println("❌ Usage: ... FAN <1|2|255> <0-100>");
                                fanArgsValid = false;
                            }
                        }

                        int sp2 = rest.indexOf(' ');
                        if (!fanArgsValid) {
                            // error already printed
                        } else if (sp2 <= 0) {
                            Serial.println("❌ Usage: SCHEDULE <0-7|ALL> <on_min> <off_min> [FAN <1|2|255> <0-100>]");
                        } else {
                            long onMin = rest.substring(0, sp2).toInt();
                            long offMin = rest.substring(sp2 + 1).toInt();
                            if (onMin >= 1 && onMin <= 1440 && offMin >= 1 && offMin <= 1440) {
                                if (mqttBroker.publishRelaySchedule(relayIdx, true,
                                                                    (uint32_t)onMin, (uint32_t)offMin,
                                                                    fanIdx, fanSpd)) {
                                    Serial.printf("✅ Schedule sent: relay %s -> %ld min ON / %ld min OFF",
                                                  relayStr.c_str(), onMin, offMin);
                                    if (fanIdx != 0) {
                                        Serial.printf(" + fan%s @ %u%%",
                                                      fanIdx == 255 ? "s (both)" : String(fanIdx).c_str(), fanSpd);
                                    }
                                    Serial.println();
                                    Serial.println("💾 The actuator node will save this to NVS and confirm on schedule/status");
                                } else {
                                    Serial.println("❌ Failed to publish schedule");
                                }
                            } else {
                                Serial.println("❌ Durations must be 1..1440 minutes (24 h)");
                            }
                        }
                    }
                }
            }
        } else if (command == "STATUS") {
            Serial.println("=== System Status ===");
            Serial.println(mqttBroker.getStatusString());
            Serial.println(NodeStatus::statusString());
            Serial.println(getSTAStatus());
            Serial.println(getSDCardStatistics());
        } else if (command == "HELP") {
            Serial.println("=== Available Commands ===");
            Serial.println("  RELAY ON <0-7>        - Turn on a specific relay");
            Serial.println("  RELAY OFF <0-7>       - Turn off a specific relay");
            Serial.println("  RELAY PULSE <0-7> <ms>- Pulse a relay for duration");
            Serial.println("  RELAY ALL ON          - Turn on all relays");
            Serial.println("  RELAY ALL OFF         - Turn off all relays");
            Serial.println("  SCHEDULE <0-7|ALL> <on_min> <off_min> - Periodic relay cycle (e.g. 20 20)");
            Serial.println("  SCHEDULE <0-7|ALL> <on> <off> FAN <1|2|255> <0-100> - Cycle + fan speed on ON phase");
            Serial.println("  SCHEDULE <0-7|ALL> CLEAR - Disable relay periodic cycle");
            Serial.println("  SCHEDULE ?            - Read back actuator schedule configs");
            Serial.println("  FAN <1,2,255> <0-100>   - Set fan speed (1/2/255)");
            Serial.println("  PELTIER ON|OFF           - Control Peltier via relay 1");
            Serial.println("  WIFI                  - Show Wi-Fi uplink status + portal info");
            Serial.println("  WIFI SET <ssid> <pass>- Change uplink Wi-Fi (saved to NVS, applies now)");
            Serial.println("  WIFI SCAN             - Scan for nearby networks");
            Serial.println("  WIFI CLEAR            - Revert to firmware-default Wi-Fi credentials");
            Serial.println("  STATUS                - Show system status");
            Serial.println("  HELP                  - Show this help");
        } else if (command.startsWith("FAN")) {
            // Parse FAN commands: FAN <fan> <speed>
            String args = command.substring(3);
            args.trim();
            
            int spacePos = args.indexOf(' ');
            if (spacePos > 0) {
                String fanStr = args.substring(0, spacePos);
                String speedStr = args.substring(spacePos + 1);
                
                int fanNum = fanStr.toInt();
                int speed = speedStr.toInt();
                
                if ((fanNum == 1 || fanNum == 2 || fanNum == 255) && speed >= 0 && speed <= 100) {
                    if (setFanSpeed(fanNum, speed)) {
                        Serial.printf("✅ Fan %d set to %d%%\n", fanNum, speed);
                    } else {
                        Serial.println("❌ Failed to set fan speed");
                    }
                } else {
                    Serial.println("❌ Invalid fan parameters. Usage: FAN <1,2,255> <0-100>");
                }
            } else {
                Serial.println("❌ Usage: FAN <1,2,3,255> <0-100>");
            }
        } else if (command.startsWith("PELTIER")) {
            String args = command.substring(7);
            args.trim();
            args.toUpperCase();
            if (args == "ON") {
                if (turnRelayOn(1)) Serial.println("✅ Peltier ON");
                else Serial.println("❌ Failed to turn Peltier ON");
            } else if (args == "OFF") {
                if (turnRelayOff(1)) Serial.println("✅ Peltier OFF");
                else Serial.println("❌ Failed to turn Peltier OFF");
            } else {
                Serial.println("❌ Usage: PELTIER ON|OFF");
            }
        } else {
            Serial.println("❌ Unknown command. Type HELP for available commands.");
        }
    }
}

// --- Wi-Fi Provisioning CLI ---

/**
 * @brief Handle the serial 'WIFI' commands (invoked with raw letter case
 *        preserved - SSIDs/passwords are case-sensitive).
 *   WIFI                       - status summary + config-portal info
 *   WIFI SET <ssid> <password> - save + apply new uplink credentials
 *                                (SSID = first token, the rest is the
 *                                password so spaces in passwords are OK)
 *   WIFI SCAN                  - blocking scan, JSON list
 *   WIFI CLEAR                 - wipe NVS, revert to firmware defaults
 */
void handleWifiProvisionCommand(String args) {
    args.trim();

    if (args.isEmpty()) {
        const bool staUp = (WiFi.getMode() & WIFI_STA) && WiFi.status() == WL_CONNECTED;
        Serial.println("=== Wi-Fi Uplink ===");
        Serial.printf("SSID (stored in NVS) : %s [%s]\n",
                      WifiProvision::getSsid(),
                      strcmp(WifiProvision::getSsid(), WIFI_SSID) == 0 ? "firmware default" : "custom");
        Serial.printf("State                : %s\n", staUp ? "connected" : "not connected");
        Serial.printf("IP / RSSI            : %s / %d dBm\n",
                      staUp ? WiFi.localIP().toString().c_str() : "-",
                      staUp ? WiFi.RSSI() : 0);
        Serial.printf("Farm AP              : %s @ %s (%u clients)\n",
                      MQTT_BROKER_SSID, WiFi.softAPIP().toString().c_str(),
                      WiFi.softAPgetStationNum());
        Serial.println("Config portal        : join the farm AP, then open http://192.168.4.1/");
        Serial.println("Commands             : WIFI SET <ssid> <password> | WIFI SCAN | WIFI CLEAR");
        Serial.println("JSON: " + WifiProvision::statusJson());
    } else if (args == "SCAN") {
        Serial.println(WifiProvision::scanJson());
    } else if (args == "CLEAR") {
        if (WifiProvision::clearCredentials()) {
            Serial.printf("✅ Uplink reverted to firmware default '%s' - reconnecting...\n",
                          WifiProvision::getSsid());
        } else {
            Serial.println("❌ Failed to clear Wi-Fi credentials");
        }
    } else if (args.startsWith("SET")) {
        const String rest = args.length() > 3 ? args.substring(4) : String();
        const int spacePos = rest.indexOf(' ');
        if (spacePos <= 0) {
            Serial.println("❌ Usage: WIFI SET <ssid> <password>  (SSID = first token; the rest is the password, spaces allowed)");
            return;
        }
        const String ssid = rest.substring(0, spacePos);
        const String password = rest.substring(spacePos + 1);
        if (WifiProvision::setCredentials(ssid, password)) {
            Serial.printf("✅ Saved uplink SSID '%s' to NVS - connecting now (watch STATUS/WIFI)\n",
                          WifiProvision::getSsid());
        } else {
            Serial.println("❌ Invalid credentials (SSID 1-32 chars, password max 64; empty password = open network)");
        }
    } else {
        Serial.println("❌ Unknown WIFI command. Use: WIFI | WIFI SET <ssid> <password> | WIFI SCAN | WIFI CLEAR");
    }
}

// --- Time Functions ---

/**
 * @brief Initialize NTP time configuration (uses existing WiFi/NTP from sd_card.cpp)
 */
void initNtpTime() {
    Serial.println("Using NTP time from WiFi connection...");
    
    // NTP is already configured in sd_card.cpp via initTime()
    // Check if we have valid time
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        ntpTimeSynced = true;
        char timeString[64];
        strftime(timeString, sizeof(timeString), "%Y-%m-%d %H:%M:%S", &timeinfo);
        Serial.printf("✅ NTP Time available: %s\n", timeString);
    } else {
        Serial.println("⚠️  NTP time not available, will use ESP8266 RTC fallback");
        ntpTimeSynced = false;
    }
}

/**
 * @brief Attempt to sync time from NTP server
 * @return true if sync successful
 */
bool syncNtpTime() {
    struct tm timeinfo;
    
    if (!getLocalTime(&timeinfo)) {
        Serial.println("❌ Failed to obtain NTP time");
        return false;
    }
    
    char timeString[64];
    strftime(timeString, sizeof(timeString), "%Y-%m-%d %H:%M:%S", &timeinfo);
    Serial.printf("✅ NTP Time: %s\n", timeString);
    
    lastNtpSyncAttempt = millis();
    ntpTimeSynced = true;
    return true;
}

/**
 * @brief Handle time sync to ESP8266 - tries NTP first, falls back to RTC if NTP fails
 */
void handleTimeSyncToEsp8266() {
    unsigned long currentMillis = millis();
    
    // Try to sync NTP time periodically (retry every 10s until first success)
    unsigned long ntpRetryInterval = ntpTimeSynced ? NTP_SYNC_INTERVAL : 10000UL;
    if (!ntpTimeSynced || (currentMillis - lastNtpSyncAttempt > ntpRetryInterval)) {
        if (syncNtpTime()) {
            ntpTimeSynced = true;
            Serial.println("✅ NTP time synced, publishing to ESP8266...");
        } else {
            ntpTimeSynced = false;
            Serial.println("⚠️  NTP sync failed, will request time from ESP8266 RTC...");
            
            // Request time from ESP8266 RTC as fallback
            if (mqttBroker.isRunning()) {
                mqttBroker.requestTimeFromRTC();
            }
        }
    }
    
    // Publish time to ESP8266 periodically if NTP is available
    if (ntpTimeSynced && mqttBroker.isRunning() && 
        (currentMillis - lastTimePublish > TIME_PUBLISH_INTERVAL)) {
        
        time_t now;
        time(&now);
        uint32_t unixTime = static_cast<uint32_t>(now);
        
        if (mqttBroker.publishTimeSync(unixTime)) {
            lastTimePublish = currentMillis;
            Serial.printf("📤 Published time to ESP8266: %lu\n", unixTime);
        }
    }
}

/**
 * @brief Callback when stored time is received from ESP8266
 * @param unixTime Unix timestamp from ESP8266 RTC
 */
void onStoredTimeReceived(uint32_t unixTime) {
    Serial.printf("📥 Received stored time from ESP8266: %lu\n", unixTime);
    
    // Update system time with the received RTC time
    time_t receivedTime = static_cast<time_t>(unixTime);
    struct tm timeinfo;
    
    if (localtime_r(&receivedTime, &timeinfo)) {
        // Set the system time
        timeval tv = {receivedTime, 0};
        settimeofday(&tv, nullptr);
        
        char timeString[64];
        strftime(timeString, sizeof(timeString), "%Y-%m-%d %H:%M:%S", &timeinfo);
        Serial.printf("✅ System time updated from ESP8266 RTC: %s\n", timeString);
    }
}