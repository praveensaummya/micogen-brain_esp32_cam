#ifndef MQTT_BROKER_PICO_H
#define MQTT_BROKER_PICO_H

#include <Arduino.h>
#include <PicoMQTT.h>
#include "sensor_data.h"
#include "mqtt_config.h"
#include "config.h"
#include "data_processor.h"

/**
 * @brief PicoMQTT-based MQTT Broker class for the main ESP32
 * @details Manages MQTT broker functionality using PicoMQTT library for receiving sensor data
 */
class PicoMQTTBroker {
private:
    bool isInitialized;
    bool isBrokerRunning;
    unsigned long lastUpdateTime;
    unsigned long lastReceiveTime;
    
    // Connection settings
    uint16_t brokerPort;
    String clientId;
    
    // PicoMQTT server instance
    PicoMQTT::ServerLocalSubscribe mqtt;
    
    // Data processor for handling received data
    DataProcessor& dataProcessor;
    
    // Time handling
    bool ntpTimeAvailable;
    uint32_t lastNtpSyncTime;
    uint32_t storedRtcTime;
    void (*storedTimeCallback)(uint32_t unixTime);
    
    // Internal methods
    void handleSensorData(const char* topic, const char* payload);
    void handleSensorStatus(const char* topic, const char* payload);
    void handleConfigOptimal(const char* topic, const char* payload);
    void handleSystemCommand(const char* topic, const char* payload);
    void handleStoredTime(const char* topic, const char* payload);
    void handleFanStatus(const char* topic, const char* payload);
    void handleRelayStatus(const char* topic, const char* payload);
    void handleRelayScheduleStatus(const char* topic, const char* payload);
    bool publishRelayStatusInternal(const String& status);
    
public:
    PicoMQTTBroker(DataProcessor& processor);
    
    /**
     * @brief Initialize PicoMQTT broker
     * @param brokerPort Port for MQTT broker
     * @param clientId Client ID for this device
     * @return true if initialization successful, false otherwise
     */
    bool initialize(uint16_t brokerPort = 1883, const String& clientId = MQTT_CLIENT_ID_MAIN);
    
    /**
     * @brief Update PicoMQTT broker (handle connections, messages, etc.)
     */
    void update();
    
    /**
     * @brief Check if PicoMQTT broker is running
     * @return true if running, false otherwise
     */
    bool isRunning() const;
    
    /**
     * @brief Get broker status string
     * @return Status information string
     */
    String getStatusString() const;
    
    /**
     * @brief Publish relay status to MQTT
     * @param status Status message
     * @return true if publish successful, false otherwise
     */
    bool publishRelayStatus(const String& status);
    
    /**
     * @brief Publish relay status to MQTT (for external use)
     * @param status Status message
     * @return true if publish successful, false otherwise
     */
    bool publishRelayStatusExternal(const String& status);

    /**
     * @brief Publish relay command to MQTT control topic
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param durationMs Duration in milliseconds (0 = turn off)
     * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
     * @return true if publish successful, false otherwise
     */
    bool publishRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    
    /**
     * @brief Publish a periodic on/off schedule for a relay to the schedule topic.
     *        The ESP8266 actuator node persists this to its NVS (EEPROM) and
     *        cycles the relay autonomously between ON and OFF phases.
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param enabled true to start cycling, false to disable the schedule
     * @param onMinutes ON duration in minutes (1..1440)
     * @param offMinutes OFF duration in minutes (1..1440)
     * @param fanIndex fan to speed up on each ON phase: 0 = none, 1/2 = fan, 255 = both
     * @param fanSpeed target speed % (0..100), applied when the ON phase starts
     * @return true if publish successful, false otherwise
     */
    bool publishRelaySchedule(uint8_t relayIndex, bool enabled, uint32_t onMinutes, uint32_t offMinutes,
                              uint8_t fanIndex = 0, uint8_t fanSpeed = 0,
                              int startTime = -1, int endTime = -1);
    
    /**
     * @brief Request the current relay schedule configs from the actuator node.
     *        The response arrives on the schedule/status topic (logged).
     * @return true if publish successful, false otherwise
     */
    bool requestRelaySchedules();
    
    /**
     * @brief Publish fan command to MQTT (for ESP8266 fan controller)
     * @param fanIndex Fan index (1, 2) or 255 for all fans
     * @param speed Speed percentage (0-100)
     * @return true if publish successful, false otherwise
     */
    bool publishFanCommand(uint8_t fanIndex, uint8_t speed);
    
    /**
     * @brief Publish system status message
     * @param status Status message
     * @return true if publish successful, false otherwise
     */
    bool publishSystemStatus(const String& status);
    
    /**
     * @brief Get the PicoMQTT server instance
     * @return Reference to PicoMQTT::ServerLocalSubscribe
     */
    PicoMQTT::ServerLocalSubscribe& getServer();
    
    /**
     * @brief Get the broker port
     * @return Broker port number
     */
    uint16_t getBrokerPort() const;
    
    /**
     * @brief Get the client ID
     * @return Client ID string
     */
    String getClientId() const;
    
    /**
     * @brief Get the last update time
     * @return Last update timestamp
     */
    unsigned long getLastUpdateTime() const;
    
    /**
     * @brief Publish time sync to MQTT (for ESP8266 RTC)
     * @param unixTime Unix timestamp to sync
     * @return true if publish successful, false otherwise
     */
    bool publishTimeSync(uint32_t unixTime);
    
    /**
     * @brief Request time from ESP8266 RTC
     * @return true if request published successfully
     */
    bool requestTimeFromRTC();
    
    /**
     * @brief Check if NTP time is available
     * @return true if NTP time is synced
     */
    bool isNtpTimeAvailable() const;
    
    /**
     * @brief Get the current time as Unix timestamp
     * @return Unix timestamp (from NTP or fallback)
     */
    uint32_t getCurrentUnixTime() const;
    
    /**
     * @brief Set callback for stored time received from ESP8266
     * @param callback Function to call when stored time is received
     */
    void setStoredTimeCallback(void (*callback)(uint32_t unixTime));
};

#endif // MQTT_BROKER_PICO_H