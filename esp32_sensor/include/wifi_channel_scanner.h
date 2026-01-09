#ifndef WIFI_CHANNEL_SCANNER_H
#define WIFI_CHANNEL_SCANNER_H

#include <Arduino.h>
#include <WiFi.h>

// WiFi channel information structure
struct ChannelInfo {
    uint8_t channel;           // Channel number (1-13)
    int rssi;                  // Signal strength (negative value, closer to 0 is better)
    String ssid;              // Network name (if detected)
    bool hasNetwork;          // Whether a network was detected on this channel
    uint8_t networkCount;     // Number of networks detected on this channel
};

// Scan result structure
struct ScanResult {
    ChannelInfo channels[14]; // Channels 1-13 (index 0 unused)
    uint8_t bestChannel;      // Optimal channel for ESP-NOW
    int bestRssi;             // RSSI of best channel
    bool scanSuccess;         // Whether scan completed successfully
    unsigned long scanTime;   // Time taken for scan in ms
};

class WiFiChannelScanner {
private:
    ScanResult _lastScanResult;
    bool _isScanning;
    unsigned long _lastScanTime;
    const unsigned long _minScanInterval = 10000; // Minimum 10 seconds between scans
    
    // Internal scanning function
    ScanResult performChannelScan();
    
public:
    WiFiChannelScanner();
    
    // Scan all WiFi channels and return the best one for ESP-NOW
    ScanResult scanChannels();
    
    // Get the result of the last scan
    ScanResult getLastScanResult() const { return _lastScanResult; }
    
    // Check if a scan is currently in progress
    bool isScanning() const { return _isScanning; }
    
    // Get the best channel from the last scan
    uint8_t getBestChannel() const { return _lastScanResult.bestChannel; }
    
    // Check if enough time has passed since last scan
    bool canScanAgain() const;
    
    // Switch to a specific channel
    bool switchToChannel(uint8_t channel);
    
    // Get current WiFi channel
    uint8_t getCurrentChannel() const;
    
    // Print scan results to serial
    void printScanResults(const ScanResult& result) const;
    
    // Get human-readable channel quality description
    String getChannelQualityString(int rssi) const;
    
    // Check if channel is suitable for ESP-NOW (low interference)
    bool isChannelGood(uint8_t channel) const;
};

#endif // WIFI_CHANNEL_SCANNER_H