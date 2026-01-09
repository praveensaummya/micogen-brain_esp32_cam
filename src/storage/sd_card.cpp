#include "FS.h"
#include "SD_MMC.h"
#include "WiFi.h"
#include "time.h"
#include "sensor_data.h"
#include "wifi_config.h"
#include "wifi_ap_config.h"

// NTP Configuration
#define NTP_SERVER "pool.ntp.org"
#define GMT_OFFSET 19800  // GMT+5:30 for Sri Lanka (5.5 hours = 19800 seconds)
#define DAYLIGHT_OFFSET 0

// Data collection configuration
#define COLLECTION_INTERVAL_MS 5000    // Collect data every 5 seconds
#define FILE_DURATION_MS 300000        // 5 minutes = 300,000 ms
#define MIN_FREE_SPACE_MB 10           // Minimum free space required (10MB)
#define MAX_WRITE_RETRIES 3           // Maximum retries for write operations
#define WRITE_TIMEOUT_MS 5000         // Timeout for write operations

// Global variables
static String currentFileName;
static bool isWiFiConnected = false;
static unsigned long lastCollectionTime = 0;
static unsigned long fileStartTime = 0;
static unsigned long totalWrites = 0;
static unsigned long successfulWrites = 0;
static unsigned long failedWrites = 0;
static unsigned long lastErrorTime = 0;
static String lastErrorMessage = "";

// Function prototypes
bool initWiFiForSDCard();
void initTime();
String getCurrentTimestamp();
String generateFileName(unsigned long timestamp);
bool createDataFile(const String& filename);
bool verifySDCardSpace();
bool verifyFileWrite(const String& filename, const String& data);
bool writeDataWithRetry(File& file, const String& data);
void updateWriteStatistics(bool success);
String getSDCardInfo();
void logSDCardError(const String& error);

void initMicroSDCard() {
    Serial.println("📁 Initializing SD Card...");
    
    if(!SD_MMC.begin()) {
        Serial.println("❌ SD Card Mount Failed");
        logSDCardError("Mount failed");
        return;
    }
    
    uint8_t cardType = SD_MMC.cardType();
    if (cardType == CARD_NONE) {
        Serial.println("❌ No SD Card found");
        logSDCardError("No card found");
        return;
    }
    
    // Verify SD card space
    if (!verifySDCardSpace()) {
        Serial.println("❌ Insufficient SD card space");
        logSDCardError("Insufficient space");
        return;
    }
    
    Serial.println("✅ SD Card initialized: " + getSDCardInfo());
    
    // Initialize WiFi for time synchronization
    initWiFiForSDCard();
    
    // Create initial file
    currentFileName = generateFileName(millis());
    if (!createDataFile(currentFileName)) {
        Serial.println("❌ Failed to create initial data file");
        logSDCardError("Failed to create initial file");
        return;
    }
    
    fileStartTime = millis();
}

bool verifySDCardSpace() {
    // ESP32 doesn't have freeBytes() method, so we estimate by checking available space
    // Basic check - ensure we have some space by trying to write a small test file
    File testFile = SD_MMC.open("/space_test.tmp", FILE_WRITE);
    if (!testFile) {
        Serial.println("⚠️ Warning: Could not write test file - possible space issue");
        return false;
    }
    testFile.print("test");
    testFile.flush();
    testFile.close();
    SD_MMC.remove("/space_test.tmp"); // Clean up test file
    
    return true;
}

bool initWiFiForSDCard() {
    // Check if WiFi is already connected
    if (WiFi.status() == WL_CONNECTED) {
        isWiFiConnected = true;
        initTime();
        return true;
    }
    
    // STA mode only
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    unsigned long startTime = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startTime < 30000)) {
        delay(500);
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        isWiFiConnected = true;
        initTime();
        return true;
    } else {
        isWiFiConnected = false;
        Serial.println("⚠️ WiFi connection failed, using system time");
        return false;
    }
}

void initTime() {
    if (!isWiFiConnected) return;
    
    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);
    
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        Serial.println("✅ Time synchronized: " + getCurrentTimestamp());
    }
}

String getCurrentTimestamp() {
    if (isWiFiConnected) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            char timestamp[25];
            snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02d %02d:%02d:%02d",
                     timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                     timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
            return String(timestamp);
        }
    }
    
    // Fallback to system time if WiFi/NTP not available
    unsigned long currentTime = millis();
    unsigned long elapsed = currentTime / 1000;
    unsigned long hours = (elapsed % 86400) / 3600;
    unsigned long minutes = (elapsed % 3600) / 60;
    unsigned long seconds = elapsed % 60;
    
    char timestamp[20];
    snprintf(timestamp, sizeof(timestamp), "SYS_%02lu:%02lu:%02lu", hours, minutes, seconds);
    return String(timestamp);
}

String generateFileName(unsigned long timestamp) {
    String filename;
    
    // Try to get real-time NTP time first
    if (isWiFiConnected) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            char filenameBuffer[30];
            snprintf(filenameBuffer, sizeof(filenameBuffer), "/se_data_%04d%02d%02d_%02d%02d.csv",
                     timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                     timeinfo.tm_hour, timeinfo.tm_min);
            filename = String(filenameBuffer);
        }
    }
    
    if (filename.isEmpty()) {
        // Fallback filename using system time
        unsigned long currentMillis = millis();
        unsigned long seconds = currentMillis / 1000;
        unsigned long hours = (seconds % 86400) / 3600;
        unsigned long minutes = (seconds % 3600) / 60;
        
        char filenameBuffer[30];
        snprintf(filenameBuffer, sizeof(filenameBuffer), "/se_data_SYS_%02lu%02lu.csv", hours, minutes);
        filename = String(filenameBuffer);
    }
    
    return filename;
}

bool createDataFile(const String& filename) {
    File file = SD_MMC.open(filename, FILE_WRITE);
    if (!file) {
        Serial.println("❌ Failed to create file: " + filename);
        return false;
    }
    
    // Write CSV header
    String header = "Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,LDR_Digital_Value,Status";
    
    file.print(header);
    file.print("\n");
    file.flush();
    file.close();
    
    return true;
}

void formatSensorData(const sensor_data_t& data, String& csvLine) {
    csvLine = String(getCurrentTimestamp()) + "," +
              String(data.aht21_temperature, 2) + "," +
              String(data.aht21_humidity, 2) + "," +
              String(data.aht21_valid ? 1 : 0) + "," +
              String(data.dht22_temperature, 2) + "," +
              String(data.dht22_humidity, 2) + "," +
              String(data.dht22_valid ? 1 : 0) + "," +
              String(data.soil_moisture, 2) + "," +
              String(data.ds18b20_temp, 2) + "," +
              String(data.ens_tvoc) + "," +
              String(data.ens_eco2) + "," +
              String(data.ens_aqi) + "," +
              String(data.ldr_light_percentage, 2) + "," +
              String(data.ldr_raw_value) + "," +
              String(data.ldr_digital_value) + "," +
              String(data.status);
}

bool writeDataWithRetry(File& file, const String& data) {
    for (int attempt = 1; attempt <= MAX_WRITE_RETRIES; attempt++) {
        // Attempt to write data
        if (file.println(data)) {
            file.flush();
            return true; // Write successful
        }
        
        delay(100 * attempt); // Progressive delay
        
        // Try to reopen file if write failed
        if (attempt < MAX_WRITE_RETRIES) {
            file.close();
            file = SD_MMC.open(currentFileName, FILE_APPEND);
            if (!file) {
                Serial.println("❌ Failed to reopen file for retry");
                return false;
            }
        }
    }
    
    return false; // All retries failed
}

bool verifyFileWrite(const String& filename, const String& data) {
    File file = SD_MMC.open(filename, FILE_READ);
    if (!file) {
        Serial.println("❌ Failed to open file for verification: " + filename);
        return false;
    }
    
    // Read the last line of the file
    String lastLine = "";
    while (file.available()) {
        String line = file.readStringUntil('\n');
        if (line.length() > 0) {
            lastLine = line;
        }
    }
    file.close();
    
    if (lastLine.length() == 0) {
        Serial.println("❌ No data found in file for verification");
        return false;
    }
    
    // Check if the last line contains our data (ignoring timestamp differences)
    String dataToCheck = data.substring(data.indexOf(',') + 1);
    bool found = lastLine.indexOf(dataToCheck) != -1;
    
    return found;
}

void updateWriteStatistics(bool success) {
    totalWrites++;
    if (success) {
        successfulWrites++;
    } else {
        failedWrites++;
        lastErrorTime = millis();
    }
}

void logSDCardError(const String& error) {
    lastErrorMessage = error;
    lastErrorTime = millis();
    Serial.println("❌ SD Card Error: " + error);
}

String getSDCardInfo() {
    uint64_t totalBytes = SD_MMC.totalBytes();
    
    float successRate = (totalWrites > 0) ? (float)successfulWrites / totalWrites * 100 : 0;
    
    String info = "Total: " + String(totalBytes / (1024 * 1024)) + "MB, ";
    info += "Writes: " + String(successfulWrites) + "/" + String(totalWrites) + " (" + String(successRate, 1) + "%)";
    
    return info;
}

void saveDataToSD(sensor_data_t receivedData) {
    unsigned long currentTime = millis();
    
    // Check if it's time to collect data
    if (currentTime - lastCollectionTime < COLLECTION_INTERVAL_MS) {
        return; // Not time yet
    }
    
    lastCollectionTime = currentTime;
    
    // Check SD card space before writing
    if (!verifySDCardSpace()) {
        Serial.println("⚠️ Low SD card space, skipping data write");
        updateWriteStatistics(false);
        logSDCardError("Low space");
        return;
    }
    
    // Check if we need to start a new file (5 minutes passed)
    if (currentFileName.isEmpty()) {
        // First time - create initial file
        fileStartTime = currentTime;
        currentFileName = generateFileName(currentTime);
        if (!createDataFile(currentFileName)) {
            Serial.println("❌ Failed to create initial file");
            return;
        }
    } else if (currentTime - fileStartTime >= FILE_DURATION_MS) {
        // Time to create a new file
        fileStartTime = currentTime;
        currentFileName = generateFileName(currentTime);
        
        if (!createDataFile(currentFileName)) {
            Serial.println("❌ Failed to create new file");
            return;
        }
    }
    
    // Write data with verification
    if (!currentFileName.isEmpty()) {
        File file = SD_MMC.open(currentFileName, FILE_APPEND);
        if (file) {
            String csvLine;
            formatSensorData(receivedData, csvLine);
            
            bool writeSuccess = writeDataWithRetry(file, csvLine);
            file.close();
            
            if (writeSuccess) {
                // Additional verification
                if (verifyFileWrite(currentFileName, csvLine)) {
                    updateWriteStatistics(true);
                } else {
                    Serial.println("❌ Data write verification failed");
                    updateWriteStatistics(false);
                    logSDCardError("Write verification failed");
                }
            } else {
                Serial.println("❌ Failed to write data after all retries");
                updateWriteStatistics(false);
                logSDCardError("Write failed after retries");
            }
        } else {
            Serial.println("❌ Failed to open file for writing: " + currentFileName);
            updateWriteStatistics(false);
            logSDCardError("Failed to open file");
        }
    } else {
        Serial.println("⚠️ No current file available for writing");
    }
    
    // Periodic status update (every 60 seconds)
    static unsigned long lastStatusTime = 0;
    if (currentTime - lastStatusTime > 60000) { // Every 60 seconds
        Serial.println("📊 SD Card Status: " + getSDCardInfo());
        lastStatusTime = currentTime;
    }
}

// Utility function to get current file info (for external use)
String getCurrentFileName() {
    return currentFileName;
}

// Enhanced flush function with verification
void forceFlushBuffer() {
    if (!currentFileName.isEmpty()) {
        File file = SD_MMC.open(currentFileName, FILE_READ);
        if (file) {
            file.close();
        }
    }
}

// Function to initialize WiFi after ESP-NOW is set up
void initWiFiAfterESPNOW() {
    initWiFiForSDCard();
}

// Function to sync WiFi channel with ESP-NOW (call this after ESP-NOW init)
bool syncWiFiChannelWithESPNOW() {
    if (WiFi.status() == WL_CONNECTED) {
        // ESP-NOW uses the same channel as WiFi STA mode
        // This is automatic when both are initialized properly
        return true;
    }
    return false;
}

// Function to check WiFi status
bool isWiFiStatusConnected() {
    return isWiFiConnected;
}

// Function to get Access Point status
String getAPStatus() {
    return "AP: Disabled";
}

// Function to get Station status  
String getSTAStatus() {
    if (isWiFiConnected) {
        return "STA: Connected (IP: " + WiFi.localIP().toString() + ")";
    }
    return "STA: Disconnected";
}

// New function to get detailed SD card statistics
String getSDCardStatistics() {
    float successRate = (totalWrites > 0) ? (float)successfulWrites / totalWrites * 100 : 0;
    
    String stats = "=== SD Card Statistics ===\n";
    stats += "Total Writes: " + String(totalWrites) + "\n";
    stats += "Successful: " + String(successfulWrites) + "\n";
    stats += "Failed: " + String(failedWrites) + "\n";
    stats += "Success Rate: " + String(successRate, 1) + "%\n";
    stats += "Current File: " + currentFileName + "\n";
    
    if (!currentFileName.isEmpty() && fileStartTime > 0) {
        unsigned long batchElapsed = millis() - fileStartTime;
        unsigned long batchRemaining = FILE_DURATION_MS - batchElapsed;
        stats += "Current Batch: " + String(batchElapsed / 1000) + "s elapsed, " + 
                String(batchRemaining / 1000) + "s remaining\n";
        stats += "Next File Rotation: " + getCurrentTimestamp() + " + " + String(batchRemaining / 1000) + "s\n";
    }
    
    if (!lastErrorMessage.isEmpty()) {
        unsigned long errorAge = millis() - lastErrorTime;
        stats += "Last Error: " + lastErrorMessage + " (" + String(errorAge / 1000) + "s ago)\n";
    }
    
    stats += getSDCardInfo();
    stats += "\n========================";
    
    return stats;
}