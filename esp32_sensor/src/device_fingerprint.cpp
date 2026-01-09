#include "device_fingerprint.h"

DeviceFingerprint::DeviceFingerprint() {
    _deviceId = "";
    _macAddress = "";
    _chipId = "";
    _fingerprint = "";
}

String DeviceFingerprint::generateFingerprint() {
    // Get MAC address
    uint8_t mac[6];
    WiFi.macAddress(mac);
    _macAddress = bytesToHex(mac, 6);
    
    // Get chip ID (last 3 bytes of MAC address)
    _chipId = _macAddress.substring(_macAddress.length() - 6);
    
    // Generate device ID from MAC
    _deviceId = generateDeviceIdFromMac(mac);
    
    // Generate full fingerprint
    _fingerprint = String(FINGERPRINT_PREFIX) + "_" + _deviceId + "_" + _chipId;
    
    return _fingerprint;
}

String DeviceFingerprint::getDeviceId() {
    if (_deviceId.isEmpty()) {
        generateFingerprint();
    }
    return _deviceId;
}

String DeviceFingerprint::getMacAddress() {
    if (_macAddress.isEmpty()) {
        generateFingerprint();
    }
    return _macAddress;
}

String DeviceFingerprint::getChipId() {
    if (_chipId.isEmpty()) {
        generateFingerprint();
    }
    return _chipId;
}

String DeviceFingerprint::getFingerprint() {
    if (_fingerprint.isEmpty()) {
        generateFingerprint();
    }
    return _fingerprint;
}

void DeviceFingerprint::printFingerprint() {
    Serial.println("\n=== DEVICE FINGERPRINT ===");
    Serial.print("MAC Address: ");
    Serial.println(getMacAddress());
    Serial.print("Chip ID: ");
    Serial.println(getChipId());
    Serial.print("Device ID: ");
    Serial.println(getDeviceId());
    Serial.print("Full Fingerprint: ");
    Serial.println(getFingerprint());
    Serial.println("=======================\n");
}

String DeviceFingerprint::bytesToHex(const uint8_t* data, size_t len) {
    String hexString = "";
    for (size_t i = 0; i < len; i++) {
        if (data[i] < 0x10) {
            hexString += "0";
        }
        hexString += String(data[i], HEX);
        if (i < len - 1) {
            hexString += ":";
        }
    }
    hexString.toUpperCase();
    return hexString;
}

String DeviceFingerprint::generateDeviceIdFromMac(const uint8_t* mac) {
    // Generate a unique device ID from MAC address
    // Format: MAC without colons, shortened for readability
    String macStr = "";
    for (int i = 0; i < 6; i++) {
        if (mac[i] < 0x10) macStr += "0";
        macStr += String(mac[i], HEX);
    }
    macStr.toUpperCase();
    
    // Take first 8 characters for device ID
    return macStr.substring(0, 8);
}

String DeviceFingerprint::generateChipId() {
    // Chip ID is the last 3 bytes of MAC address
    uint8_t mac[6];
    WiFi.macAddress(mac);
    return bytesToHex(&mac[3], 3);
}