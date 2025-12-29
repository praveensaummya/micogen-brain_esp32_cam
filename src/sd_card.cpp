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
#define MAX_BUFFER_SIZE 60             // Maximum readings in buffer (5 min / 5 sec = 60)

// Data buffer structure
typedef struct {
    sensor_data_t data[MAX_BUFFER_SIZE];
    int count;
    unsigned long startTime;
    String currentFileName;
} data_buffer_t;

// Global variables
static data_buffer_t dataBuffer;
static bool isWiFiConnected = false;
static unsigned long lastCollectionTime = 0;
static unsigned long fileStartTime = 0;

// Function prototypes
bool initWiFiForSDCard();
void initTime();
String getCurrentTimestamp();
String generateFileName(unsigned long timestamp);
bool createDataFile(const String& filename);
void flushBufferToSD();
void formatSensorData(const sensor_data_t& data, String& jsonOutput);
void updateTodoListProgress();
void initWiFiAfterESPNOW();
bool syncWiFiChannelWithESPNOW();

void initMicroSDCard() {
    if(!SD_MMC.begin()) {
        Serial.println("SD Card Mount Failed");
        return;
    }
    
    uint8_t cardType = SD_MMC.cardType();
    if (cardType == CARD_NONE) {
        Serial.println("No SD Card found");
        return;
    }
    
    // Initialize data buffer
    dataBuffer.count = 0;
    dataBuffer.startTime = 0;
    dataBuffer.currentFileName = "";
    
    // Create initial file with system time
    String initialFileName = generateFileName(millis());
    if (createDataFile(initialFileName)) {
        fileStartTime = millis();
    }
}

bool initWiFiForSDCard() {
    // Check if WiFi is already connected
    if (WiFi.status() == WL_CONNECTED) {
        isWiFiConnected = true;
        initTime();
        return true;
    }
    
    // Configure WiFi for STA mode only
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
        return false;
    }
}

void initTime() {
    if (!isWiFiConnected) return;
    
    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);
    
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        // Time sync successful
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
    
    if (isWiFiConnected) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            char filenameBuffer[30];
            snprintf(filenameBuffer, sizeof(filenameBuffer), "/sensor_data_%04d%02d%02d_%02d%02d.csv",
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
        snprintf(filenameBuffer, sizeof(filenameBuffer), "/sensor_data_SYS_%02lu%02lu.csv", hours, minutes);
        filename = String(filenameBuffer);
    }
    
    return filename;
}

bool createDataFile(const String& filename) {
    File file = SD_MMC.open(filename, FILE_WRITE);
    if (!file) {
        return false;
    }
    
    // Write CSV header
    file.println("Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,LDR_Digital_Value,Status");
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

void flushBufferToSD() {
    if (dataBuffer.count == 0) return;
    
    File file = SD_MMC.open(dataBuffer.currentFileName, FILE_APPEND);
    if (!file) {
        return;
    }
    
    for (int i = 0; i < dataBuffer.count; i++) {
        String csvLine;
        formatSensorData(dataBuffer.data[i], csvLine);
        file.println(csvLine);
    }
    
    file.flush();
    file.close();
    
    // Reset buffer
    dataBuffer.count = 0;
}

void saveDataToSD(sensor_data_t receivedData) {
    unsigned long currentTime = millis();
    
    // Check if it's time to collect data
    if (currentTime - lastCollectionTime < COLLECTION_INTERVAL_MS) {
        return; // Not time yet
    }
    
    lastCollectionTime = currentTime;
    
    // Check if we need to start a new file (5 minutes passed)
    if (dataBuffer.count == 0) {
        fileStartTime = currentTime;
        dataBuffer.currentFileName = generateFileName(currentTime);
        createDataFile(dataBuffer.currentFileName);
    } else if (currentTime - fileStartTime >= FILE_DURATION_MS) {
        // Time to create a new file
        flushBufferToSD();
        fileStartTime = currentTime;
        dataBuffer.currentFileName = generateFileName(currentTime);
        createDataFile(dataBuffer.currentFileName);
    }
    
    // Add data to buffer
    if (dataBuffer.count < MAX_BUFFER_SIZE) {
        dataBuffer.data[dataBuffer.count] = receivedData;
        dataBuffer.count++;
        
        // If buffer is full, flush to SD immediately
        if (dataBuffer.count >= MAX_BUFFER_SIZE) {
            flushBufferToSD();
        }
    } else {
        // Buffer overflow, flush immediately
        flushBufferToSD();
        // Add current data to new buffer
        dataBuffer.data[0] = receivedData;
        dataBuffer.count = 1;
    }
    
    // Periodic status update (reduced frequency)
    static unsigned long lastStatusTime = 0;
    if (currentTime - lastStatusTime > 60000) { // Every 60 seconds (reduced from 30)
        if (isWiFiConnected) {
            // WiFi connected status
        }
        lastStatusTime = currentTime;
    }
}

// Utility function to get current file info (for external use)
String getCurrentFileName() {
    return dataBuffer.currentFileName;
}

// Function to manually flush buffer (for emergency use)
void forceFlushBuffer() {
    Serial.println("Manual buffer flush requested");
    flushBufferToSD();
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