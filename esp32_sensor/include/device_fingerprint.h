#ifndef DEVICE_FINGERPRINT_H
#define DEVICE_FINGERPRINT_H

#include <Arduino.h>
#include <WiFi.h>

// Device fingerprint configuration
#define FINGERPRINT_PREFIX "ESP32"
#define FINGERPRINT_LENGTH 16

class DeviceFingerprint {
private:
    String _deviceId;
    String _macAddress;
    String _chipId;
    String _fingerprint;
    
public:
    DeviceFingerprint();
    
    // Generate unique device fingerprint
    String generateFingerprint();
    
    // Get device ID
    String getDeviceId();
    
    // Get MAC address
    String getMacAddress();
    
    // Get chip ID
    String getChipId();
    
    // Get full fingerprint
    String getFingerprint();
    
    // Print fingerprint information
    void printFingerprint();
    
private:
    // Helper functions
    String bytesToHex(const uint8_t* data, size_t len);
    String generateDeviceIdFromMac(const uint8_t* mac);
    String generateChipId();
};

#endif // DEVICE_FINGERPRINT_H