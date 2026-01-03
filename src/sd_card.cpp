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
    Serial.println("Initializing SD Card with Enhanced Error Handling...");
    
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
    
    Serial.println("✅ SD Card initialized successfully");
    Serial.println("📊 " + getSDCardInfo());
    
    // Initialize WiFi and wait for time synchronization
    Serial.println("🌐 Initializing WiFi for time synchronization...");
    if (!initWiFiForSDCard()) {
        Serial.println("⚠️ WiFi initialization failed, will use system time");
    }
    
    // Ensure we have valid time before creating files
    Serial.println("🔄 Waiting for valid timestamp...");
    unsigned long timeWaitStart = millis();
    bool validTime = false;
    
    while (millis() - timeWaitStart < 15000) { // Wait up to 15 seconds for valid time
        String timestamp = getCurrentTimestamp();
        if (timestamp.indexOf("SYS_") == -1 || millis() > 10000) { // Have NTP time or waited long enough
            validTime = true;
            Serial.println("✅ Valid timestamp obtained: " + timestamp);
            break;
        }
        delay(1000);
    }
    
    if (!validTime) {
        Serial.println("⚠️ Using system time for file naming");
    }
    
    // Initialize file variables
    currentFileName = "";
    
    // Create initial file with proper timestamp
    String initialFileName = generateFileName(millis());
    Serial.println("📁 Generating initial filename: " + initialFileName);
    Serial.println("🕐 Current timestamp for filename: " + getCurrentTimestamp());
    
    if (createDataFile(initialFileName)) {
        currentFileName = initialFileName;
        fileStartTime = millis();
        Serial.println("✅ Initial data file created successfully!");
        Serial.println("📄 File path: " + currentFileName);
        Serial.println("⏰ Batch start time: " + String(fileStartTime));
        Serial.println("🔄 Next file rotation in: 5 minutes (300 seconds)");
    } else {
        Serial.println("❌ Failed to create initial data file");
        logSDCardError("Failed to create initial file");
    }
}

bool verifySDCardSpace() {
    uint64_t totalBytes = SD_MMC.totalBytes();
    
    Serial.printf("SD Card - Total: %llu MB\n", totalBytes / (1024 * 1024));
    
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
        Serial.println("✅ WiFi connected successfully!");
        Serial.println("📡 IP Address: " + WiFi.localIP().toString());
        Serial.println("🌐 Gateway: " + WiFi.gatewayIP().toString());
        Serial.println("📶 Signal Strength: " + String(WiFi.RSSI()) + " dBm");
        
        // Initialize time and wait for NTP synchronization
        initTime();
        
        // Wait for NTP sync to complete (up to 10 seconds)
        Serial.println("⏳ Waiting for NTP time synchronization...");
        bool ntpSynced = false;
        unsigned long ntpStartTime = millis();
        
        while (millis() - ntpStartTime < 10000) {
            struct tm timeinfo;
            if (getLocalTime(&timeinfo)) {
                ntpSynced = true;
                break;
            }
            delay(500);
        }
        
        if (ntpSynced) {
            Serial.println("✅ NTP time synchronization completed!");
            Serial.println("📅 Current time: " + getCurrentTimestamp());
        } else {
            Serial.println("⚠️ NTP sync timeout, using current time");
        }
        
        return true;
    } else {
        isWiFiConnected = false;
        Serial.println("⚠️ WiFi connection failed, using system time fallback");
        return false;
    }
}

void initTime() {
    if (!isWiFiConnected) return;
    
    Serial.println("🕐 Initializing NTP time synchronization...");
    Serial.println("🌐 NTP Server: " + String(NTP_SERVER));
    Serial.println("🌍 Timezone: GMT" + String(GMT_OFFSET / 3600) + ":" + String((GMT_OFFSET % 3600) / 60));
    
    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);
    
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        Serial.println("✅ Time synchronized successfully via NTP!");
        Serial.println("📅 Current date/time: " + String(timeinfo.tm_year + 1900) + "-" + 
                     String(timeinfo.tm_mon + 1) + "-" + String(timeinfo.tm_mday) + " " +
                     String(timeinfo.tm_hour) + ":" + String(timeinfo.tm_min) + ":" + String(timeinfo.tm_sec));
    } else {
        Serial.println("⚠️ NTP time synchronization failed - using system time");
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
            Serial.println("📅 Using NTP time for filename: " + String(timeinfo.tm_year + 1900) + "-" + 
                         String(timeinfo.tm_mon + 1) + "-" + String(timeinfo.tm_mday) + " " +
                         String(timeinfo.tm_hour) + ":" + String(timeinfo.tm_min));
        } else {
            Serial.println("⚠️ NTP time not available, using system time");
        }
    } else {
        Serial.println("⚠️ WiFi not connected, using system time for filename");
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
        Serial.println("📅 Using system time for filename: " + String(hours) + ":" + String(minutes));
    }
    
    return filename;
}

bool createDataFile(const String& filename) {
    Serial.println("📁 Creating file: " + filename);
    
    File file = SD_MMC.open(filename, FILE_WRITE);
    if (!file) {
        Serial.println("❌ Failed to create file: " + filename);
        return false;
    }
    
    // Write CSV header
    String header = "Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,LDR_Digital_Value,Status";
    
    Serial.println("📝 Writing header: '" + header.substring(0, min((size_t)50, header.length())) + "...'");
    
    file.print(header);
    file.print("\n"); // Ensure proper line ending
    file.flush();
    
    Serial.println("📏 File position after header write: " + String(file.position()));
    Serial.println("📏 File size after header write: " + String(file.size()));
    
    file.close();
    
    // Verification - read back the file
    File verifyFile = SD_MMC.open(filename, FILE_READ);
    if (verifyFile) {
        String firstLine = verifyFile.readStringUntil('\n');
        Serial.println("🔍 Verification - First line read back: '" + firstLine.substring(0, min((size_t)50, firstLine.length())) + "...'");
        Serial.println("🔍 Verification - First char of file: '" + String(firstLine.charAt(0)) + "' (ASCII: " + String((int)firstLine.charAt(0)) + ")");
        
        verifyFile.close();
        Serial.println("✅ File created and verified successfully");
        return true;
    } else {
        Serial.println("❌ File creation verification failed");
        return false;
    }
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
        // Check file position before write
        size_t positionBefore = file.position();
        
        Serial.println("📝 Write attempt " + String(attempt) + ": Position before: " + String(positionBefore));
        Serial.println("📝 Data to write: '" + data.substring(0, min((size_t)50, data.length())) + "...'");
        Serial.println("📝 First char of data: '" + String(data.charAt(0)) + "' (ASCII: " + String((int)data.charAt(0)) + ")");
        
        // Attempt to write data
        if (file.println(data)) {
            file.flush();
            
            // Verify write by checking file position
            size_t positionAfter = file.position();
            Serial.println("📏 Position after write: " + String(positionAfter));
            
            if (positionAfter > positionBefore) {
                Serial.println("✅ Write successful on attempt " + String(attempt));
                return true; // Write successful
            }
        }
        
        Serial.printf("⚠️ Write attempt %d failed, retrying...\n", attempt);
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
    
    Serial.println("🔍 Verifying file write - File size: " + String(file.size()) + " bytes");
    
    // Read the last line of the file
    String lastLine = "";
    while (file.available()) {
        String line = file.readStringUntil('\n');
        if (line.length() > 0) {
            lastLine = line;
            Serial.println("🔍 Read line: '" + line.substring(0, min((size_t)50, line.length())) + "...'");
            Serial.println("🔍 Line first char: '" + String(line.charAt(0)) + "' (ASCII: " + String((int)line.charAt(0)) + ")");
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
    
    Serial.println("🔍 Verification result: " + String(found ? "SUCCESS" : "FAILED"));
    Serial.println("🔍 Looking for: '" + dataToCheck.substring(0, min((size_t)30, dataToCheck.length())) + "...'");
    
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
        Serial.println("🏁 First data collection - creating initial file");
        fileStartTime = currentTime;
        currentFileName = generateFileName(currentTime);
        Serial.println("📁 Generated filename: " + currentFileName);
        Serial.println("🕐 Timestamp used: " + getCurrentTimestamp());
        if (!createDataFile(currentFileName)) {
            Serial.println("❌ Failed to create initial file");
            return;
        }
        Serial.println("✅ Initial file created successfully");
    } else if (currentTime - fileStartTime >= FILE_DURATION_MS) {
        // Time to create a new file
        unsigned long elapsedTime = currentTime - fileStartTime;
        Serial.println("🔄 5-MINUTE BATCH COMPLETE!");
        Serial.println("⏱️ Batch duration: " + String(elapsedTime / 1000) + " seconds");
        Serial.println("📄 Previous file: " + currentFileName);
        
        // Ensure we have current time before creating new file
        Serial.println("🔄 Getting fresh timestamp for new file...");
        String currentTimestamp = getCurrentTimestamp();
        Serial.println("🕐 Fresh timestamp obtained: " + currentTimestamp);
        
        Serial.println("🔄 Creating new data file for next batch...");
        
        fileStartTime = currentTime;
        currentFileName = generateFileName(currentTime);
        Serial.println("📁 New filename: " + currentFileName);
        Serial.println("🕐 New timestamp: " + getCurrentTimestamp());
        Serial.println("⏰ New batch start time: " + String(fileStartTime));
        
        if (!createDataFile(currentFileName)) {
            Serial.println("❌ Failed to create new file");
            return;
        }
        Serial.println("✅ New batch file created successfully");
        Serial.println("🔄 Next rotation in: 5 minutes (300 seconds)");
    } else {
        // Show progress for current batch
        unsigned long elapsedTime = currentTime - fileStartTime;
        unsigned long remainingTime = FILE_DURATION_MS - elapsedTime;
        if (elapsedTime % 60000 == 0) { // Every minute
            Serial.println("📊 Batch Progress: " + String(elapsedTime / 1000) + "s elapsed, " + 
                         String(remainingTime / 1000) + "s remaining");
        }
    }
    
    // Write data with verification
    if (!currentFileName.isEmpty()) {
        Serial.println("📝 Writing sensor data to: " + currentFileName);
        File file = SD_MMC.open(currentFileName, FILE_APPEND);
        if (file) {
            String csvLine;
            formatSensorData(receivedData, csvLine);
            
            Serial.println("📋 Data preview: " + csvLine.substring(0, min((size_t)80, csvLine.length())) + "...");
            Serial.println("🕐 Data timestamp: " + getCurrentTimestamp());
            
            bool writeSuccess = writeDataWithRetry(file, csvLine);
            file.close();
            
            if (writeSuccess) {
                // Additional verification
                if (verifyFileWrite(currentFileName, csvLine)) {
                    Serial.println("✅ Data written and verified successfully");
                    Serial.println("📊 File size after write: " + String(SD_MMC.open(currentFileName, FILE_READ).size()) + " bytes");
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
            Serial.printf("📁 Current file size: %d bytes\n", file.size());
            time_t lastWrite = file.getLastWrite();
            Serial.printf("📊 Last modified: %s\n", ctime(&lastWrite));
            file.close();
        }
    }
    Serial.println("💾 Direct write mode - no buffer to flush");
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