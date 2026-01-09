#ifndef ESPNOW_HANDLER_H
#define ESPNOW_HANDLER_H

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "sensor_data.h"
#include "config.h"
#include "relay_command.h"

/**
 * @brief ESP-NOW communication handler for ESP32 receiver
 * @details Manages ESP-NOW initialization and data reception
 */
class ESPNowHandler {
private:
    String macAddress;
    bool isInitialized;
    
    // Current received data for callback
    static sensor_data_t* g_receivedData;
    static bool* g_dataReceived;
    static unsigned long* g_lastDataTime;
    
    // Static callback functions (must be static for ESP-NOW)
    static void onDataReceived(const uint8_t* mac, const uint8_t* incomingData, int len);
    static void onDataSent(const uint8_t* mac, esp_now_send_status_t status);
    
public:
    ESPNowHandler();
    
    /**
     * @brief Initialize ESP-NOW communication
     * @return true if successful, false otherwise
     */
    bool initialize();
    
    /**
     * @brief Check if ESP-NOW is properly initialized
     * @return initialization status
     */
    bool isReady() const;
    
    /**
     * @brief Get the MAC address of this device
     * @return MAC address string
     */
    String getMacAddress() const;
    
    /**
     * @brief Get the expected data structure size
     * @return size in bytes
     */
    size_t getExpectedDataSize() const;
    
    /**
     * @brief Verify ESP-NOW interface is working
     * @return true if interface is valid, false otherwise
     */
    bool verifyInterface();
    
    /**
     * @brief Get detailed ESP-NOW status for debugging
     * @return status string
     */
    String getStatusString() const;
    
    /**
     * @brief Set callback data pointers for static callback function
     * @param data pointer to sensor data structure
     * @param received pointer to data received flag
     * @param lastTime pointer to last data time
     */
    void setCallbackData(sensor_data_t* data, bool* received, unsigned long* lastTime);
    
    /**
     * @brief Add peer for ESP-NOW communication
     * @param peerMac MAC address of the peer device
     * @return true if peer added successfully, false otherwise
     */
    bool addPeer(const uint8_t* peerMac);
    
    /**
     * @brief Remove peer from ESP-NOW communication
     * @param peerMac MAC address of the peer device
     * @return true if peer removed successfully, false otherwise
     */
    bool removePeer(const uint8_t* peerMac);
    
    /**
     * @brief Add configured sender peer
     * @return true if peer added successfully, false otherwise
     */
    bool addSenderPeer();
    
    /**
     * @brief List all configured ESP-NOW peers
     */
    void listPeers();
    
    /**
     * @brief Send relay command to esp8266_suvo
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param durationMs Duration in milliseconds (0 = turn off)
     * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
     * @param peerMac MAC address of esp8266_suvo (use broadcast if null)
     * @return true if send was queued successfully
     */
    bool sendRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command, const uint8_t* peerMac = nullptr);
    
    /**
     * @brief Send relay command to broadcast address
     * @param relayIndex Relay index (0-7) or 255 for all
     * @param durationMs Duration in milliseconds (0 = turn off)
     * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
     * @return true if send was queued successfully
     */
    bool broadcastRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command);

};

#endif