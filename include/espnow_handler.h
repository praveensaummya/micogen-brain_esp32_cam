#ifndef ESPNOW_HANDLER_H
#define ESPNOW_HANDLER_H

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "sensor_data.h"
#include "config.h"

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
    
    // Static callback function (must be static for ESP-NOW)
    static void onDataReceived(const uint8_t* mac, const uint8_t* incomingData, int len);
    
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
    

};

#endif