#ifndef ESPNOW_RELAY_H
#define ESPNOW_RELAY_H

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <espnow.h>
#include "relay_command.h"

// Callback function type for relay commands
typedef void (*RelayCommandCallback)(uint8_t relayIndex, uint32_t durationMs, uint8_t command);

/**
 * @brief ESP-NOW Relay Handler for ESP8266
 * @details Handles ESP-NOW communication for receiving relay control commands
 */
class ESPNowRelayHandler {
private:
    bool isInitialized;
    uint8_t currentChannel;
    RelayCommandCallback commandCallback;
    
    // Target ESP32 MAC address (can be configured)
    uint8_t targetMac[6];
    bool hasTargetMac;
    
    // Static instance pointer for callback
    static ESPNowRelayHandler* instance;
    
    /**
     * @brief Scan for ESP32_RECEIVER AP to get channel
     * @return Channel number, or 0 if not found
     */
    uint8_t scanForESP32Receiver();
    
    /**
     * @brief Process received relay command (non-static wrapper)
     * @param mac Source MAC address
     * @param data Pointer to received data
     * @param len Length of received data
     */
    void handleDataReceived(uint8_t* mac, uint8_t* data, uint8_t len);

public:
    ESPNowRelayHandler();
    
    /**
     * @brief Initialize ESP-NOW relay handler
     * @return true if successful, false otherwise
     */
    bool initialize();
    
    /**
     * @brief Initialize with specific channel
     * @param channel WiFi channel to use
     * @return true if successful, false otherwise
     */
    bool initialize(uint8_t channel);
    
    /**
     * @brief Check if handler is initialized
     * @return initialization status
     */
    bool isReady() const;
    
    /**
     * @brief Set the target ESP32 MAC address
     * @param mac Pointer to 6-byte MAC address
     */
    void setTargetMac(const uint8_t* mac);
    
    /**
     * @brief Set callback for relay commands
     * @param callback Function to call when relay command is received
     */
    void setCallback(RelayCommandCallback callback);
    
    /**
     * @brief Add peer for ESP-NOW communication (ESP8266 style)
     * @param mac Pointer to 6-byte MAC address of peer
     * @return true if peer added successfully
     */
    bool addPeer(const uint8_t* mac);
    
    /**
     * @brief Get the current WiFi channel
     * @return Channel number
     */
    uint8_t getChannel() const;
    
    /**
     * @brief Print debug information
     */
    void printStatus() const;
    
    /**
     * @brief Static callback for ESP-NOW (ESP8266 style)
     * This is the actual callback registered with esp_now_register_recv_cb
     */
    static void onDataRecv(uint8_t* mac, uint8_t* data, uint8_t len);
};

#endif // ESPNOW_RELAY_H
