#include "wifi_channel_scanner.h"

WiFiChannelScanner::WiFiChannelScanner() 
    : _isScanning(false), _lastScanTime(0) {
    // Initialize scan result structure
    memset(&_lastScanResult, 0, sizeof(_lastScanResult));
    _lastScanResult.scanSuccess = false;
    _lastScanResult.bestChannel = 0;
    _lastScanResult.bestRssi = -100; // Very poor signal
}

ScanResult WiFiChannelScanner::performChannelScan() {
    ScanResult result;
    memset(&result, 0, sizeof(result));
    result.scanSuccess = false;
    result.bestChannel = 0;
    result.bestRssi = -100;
    
    Serial.println("🔍 Starting WiFi channel scan...");
    unsigned long scanStartTime = millis();
    
    // Ensure WiFi is in station mode
    if (WiFi.getMode() != WIFI_STA) {
        WiFi.mode(WIFI_STA);
        delay(100);
    }
    
    // Scan each channel (1-13)
    for (uint8_t channel = 1; channel <= 13; channel++) {
        Serial.printf("  Scanning channel %d...\n", channel);
        
        // Set WiFi channel
        WiFi.channel(channel);
        delay(50); // Small delay to allow channel change
        
        // Scan for networks on this channel
        int networksFound = WiFi.scanNetworks(false, true, channel);
        
        ChannelInfo& channelInfo = result.channels[channel];
        channelInfo.channel = channel;
        channelInfo.hasNetwork = (networksFound > 0);
        channelInfo.networkCount = (networksFound > 0) ? networksFound : 0;
        channelInfo.rssi = -100; // Default very poor signal
        
        if (networksFound > 0) {
            // Find the strongest signal on this channel
            int bestRssi = -100;
            String bestSsid = "";
            
            for (int i = 0; i < networksFound; i++) {
                int rssi = WiFi.RSSI(i);
                if (rssi > bestRssi) {
                    bestRssi = rssi;
                    bestSsid = WiFi.SSID(i);
                }
            }
            
            channelInfo.rssi = bestRssi;
            channelInfo.ssid = bestSsid;
            
            Serial.printf("    Found %d networks, strongest: %s (%d dBm)\n", 
                         networksFound, bestSsid.c_str(), bestRssi);
        } else {
            Serial.printf("    No networks detected\n");
        }
        
        // Clean up scan results for this channel
        WiFi.scanDelete();
        delay(10); // Small delay between channels
    }
    
    // Find the best channel (least interference)
    // Prefer channels with no networks, then weakest signals
    uint8_t bestChannel = 1;
    int bestScore = -999; // Lower score is better (less interference)
    
    for (uint8_t channel = 1; channel <= 13; channel++) {
        ChannelInfo& ch = result.channels[channel];
        
        // Calculate interference score
        // Score = RSSI + (networkCount * 10) - (channel preference bonus)
        // Lower score = better for ESP-NOW
        int score = ch.rssi + (ch.networkCount * 10);
        
        // Bonus for commonly used channels (1, 6, 11) to avoid them
        if (channel == 1 || channel == 6 || channel == 11) {
            score += 20;
        }
        
        // Bonus for edge channels (12, 13) - less commonly used
        if (channel == 12 || channel == 13) {
            score -= 10;
        }
        
        if (score < bestScore) {
            bestScore = score;
            bestChannel = channel;
            result.bestRssi = ch.rssi;
        }
    }
    
    result.bestChannel = bestChannel;
    result.scanSuccess = true;
    result.scanTime = millis() - scanStartTime;
    
    Serial.printf("✅ Channel scan completed in %lu ms\n", result.scanTime);
    Serial.printf("📡 Best channel for ESP-NOW: %d (RSSI: %d dBm)\n", 
                 bestChannel, result.bestRssi);
    
    return result;
}

ScanResult WiFiChannelScanner::scanChannels() {
    if (_isScanning) {
        Serial.println("⚠️ Scan already in progress");
        return _lastScanResult;
    }
    
    _isScanning = true;
    _lastScanResult = performChannelScan();
    _lastScanTime = millis();
    _isScanning = false;
    
    return _lastScanResult;
}

bool WiFiChannelScanner::canScanAgain() const {
    return (millis() - _lastScanTime) > _minScanInterval;
}

bool WiFiChannelScanner::switchToChannel(uint8_t channel) {
    if (channel < 1 || channel > 13) {
        Serial.printf("❌ Invalid channel %d (must be 1-13)\n", channel);
        return false;
    }
    
    Serial.printf("🔄 Switching WiFi to channel %d...\n", channel);
    
    // Switch WiFi channel
    WiFi.channel(channel);
    
    // Verify the switch
    delay(100);
    uint8_t currentChannel = getCurrentChannel();
    
    if (currentChannel == channel) {
        Serial.printf("✅ Successfully switched to channel %d\n", channel);
        return true;
    } else {
        Serial.printf("❌ Failed to switch to channel %d (currently on %d)\n", 
                     channel, currentChannel);
        return false;
    }
}

uint8_t WiFiChannelScanner::getCurrentChannel() const {
    return WiFi.channel();
}

void WiFiChannelScanner::printScanResults(const ScanResult& result) const {
    Serial.println("\n📊 WiFi Channel Scan Results");
    Serial.println("==============================");
    
    if (!result.scanSuccess) {
        Serial.println("❌ Scan failed or not completed");
        return;
    }
    
    Serial.printf("Scan completed in %lu ms\n", result.scanTime);
    Serial.printf("Best channel: %d (RSSI: %d dBm)\n\n", 
                 result.bestChannel, result.bestRssi);
    
    Serial.println("Channel | RSSI   | Networks | SSID");
    Serial.println("--------|--------|----------|----------------------");
    
    for (uint8_t channel = 1; channel <= 13; channel++) {
        const ChannelInfo& ch = result.channels[channel];
        
        Serial.printf("%7d | %6d | %8d | %s", 
                     channel, ch.rssi, ch.networkCount, ch.ssid.c_str());
        
        if (channel == result.bestChannel) {
            Serial.print(" ⭐ BEST");
        }
        
        Serial.println();
    }
    
    Serial.println("\n💡 Recommendations:");
    Serial.printf("   Primary: Channel %d (best signal quality)\n", result.bestChannel);
    
    // Show top 3 alternative channels
    int sortedChannels[13];
    for (int i = 0; i < 13; i++) {
        sortedChannels[i] = i + 1;
    }
    
    // Simple bubble sort by signal quality (network count and RSSI)
    for (int i = 0; i < 12; i++) {
        for (int j = 0; j < 11 - i; j++) {
            const ChannelInfo& ch1 = result.channels[sortedChannels[j]];
            const ChannelInfo& ch2 = result.channels[sortedChannels[j + 1]];
            
            int score1 = ch1.rssi + (ch1.networkCount * 10);
            int score2 = ch2.rssi + (ch2.networkCount * 10);
            
            if (score1 > score2) {
                int temp = sortedChannels[j];
                sortedChannels[j] = sortedChannels[j + 1];
                sortedChannels[j + 1] = temp;
            }
        }
    }
    
    Serial.print("   Alternatives: ");
    for (int i = 1; i < 4 && i < 13; i++) {
        if (sortedChannels[i] != result.bestChannel) {
            Serial.printf("%d", sortedChannels[i]);
            if (i < 3 && sortedChannels[i + 1] != result.bestChannel) {
                Serial.print(", ");
            }
        }
    }
    Serial.println();
}

String WiFiChannelScanner::getChannelQualityString(int rssi) const {
    if (rssi >= -50) {
        return "Excellent";
    } else if (rssi >= -60) {
        return "Good";
    } else if (rssi >= -70) {
        return "Fair";
    } else if (rssi >= -80) {
        return "Poor";
    } else {
        return "Very Poor";
    }
}

bool WiFiChannelScanner::isChannelGood(uint8_t channel) const {
    if (channel < 1 || channel > 13) {
        return false;
    }
    
    const ChannelInfo& ch = _lastScanResult.channels[channel];
    
    // A channel is considered good if:
    // 1. No networks detected, OR
    // 2. Weak signal (< -70 dBm), OR  
    // 3. Very few networks (1-2)
    return (!ch.hasNetwork) || (ch.rssi < -70) || (ch.networkCount <= 2);
}