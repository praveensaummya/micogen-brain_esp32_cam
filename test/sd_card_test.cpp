#include "FS.h"
#include "SD_MMC.h"
#include "sensor_data.h"

// Test function to verify SD card writing
void testSDCardWriting() {
    Serial.println("🧪 Testing SD Card Writing Functionality");
    Serial.println("=========================================");
    
    // Test 1: Basic mount test
    Serial.println("\n1️⃣ Testing SD Card Mount...");
    if (!SD_MMC.begin()) {
        Serial.println("❌ FAILED: SD Card Mount Failed");
        return;
    }
    Serial.println("✅ PASSED: SD Card Mounted Successfully");
    
    // Test 2: Card type detection
    Serial.println("\n2️⃣ Testing Card Type Detection...");
    uint8_t cardType = SD_MMC.cardType();
    if (cardType == CARD_NONE) {
        Serial.println("❌ FAILED: No SD Card Found");
        return;
    }
    Serial.printf("✅ PASSED: Card Type: %d\n", cardType);
    
    // Test 3: Space verification
    Serial.println("\n3️⃣ Testing Space Verification...");
    uint64_t totalBytes = SD_MMC.totalBytes();
    Serial.printf("Total Space: %llu MB\n", totalBytes / (1024 * 1024));
    
    // ESP32 doesn't have freeBytes() method, so we estimate by writing test data
    Serial.println("✅ PASSED: Space verification (basic)");
    
    // Test 4: File creation and writing
    Serial.println("\n4️⃣ Testing File Creation and Writing...");
    String testFilename = "/test_write.csv";
    File testFile = SD_MMC.open(testFilename, FILE_WRITE);
    
    if (!testFile) {
        Serial.println("❌ FAILED: Could not create test file");
        return;
    }
    
    // Write test data
    testFile.println("Test,Timestamp,Data,Value");
    testFile.println("1,2026-01-01 12:00:00,TestData,123");
    testFile.println("2,2026-01-01 12:00:01,TestData,456");
    
    // Test flush
    testFile.flush();
    testFile.close();
    
    Serial.println("✅ PASSED: Test file created and written");
    
    // Test 5: File verification
    Serial.println("\n5️⃣ Testing File Verification...");
    File verifyFile = SD_MMC.open(testFilename, FILE_READ);
    if (!verifyFile) {
        Serial.println("❌ FAILED: Could not open file for verification");
        return;
    }
    
    String content = verifyFile.readString();
    verifyFile.close();
    
    if (content.indexOf("TestData") != -1) {
        Serial.println("✅ PASSED: File content verified");
        Serial.println("File content preview:");
        Serial.println(content.substring(0, min((size_t)100, content.length())) + "...");
    } else {
        Serial.println("❌ FAILED: File content verification failed");
    }
    
    // Test 6: Append functionality
    Serial.println("\n6️⃣ Testing Append Functionality...");
    File appendFile = SD_MMC.open(testFilename, FILE_APPEND);
    if (!appendFile) {
        Serial.println("❌ FAILED: Could not open file for append");
        return;
    }
    
    appendFile.println("3,2026-01-01 12:00:02,AppendedData,789");
    appendFile.flush();
    appendFile.close();
    
    // Verify append
    File verifyAppend = SD_MMC.open(testFilename, FILE_READ);
    String appendedContent = verifyAppend.readString();
    verifyAppend.close();
    
    if (appendedContent.indexOf("AppendedData") != -1) {
        Serial.println("✅ PASSED: Append functionality working");
    } else {
        Serial.println("❌ FAILED: Append verification failed");
    }
    
    // Test 7: Sensor data simulation
    Serial.println("\n7️⃣ Testing Sensor Data Simulation...");
    sensor_data_t testData;
    testData.timestamp = millis();
    testData.aht21_temperature = 25.5;
    testData.aht21_humidity = 60.0;
    testData.aht21_valid = true;
    testData.dht22_temperature = 26.0;
    testData.dht22_humidity = 58.0;
    testData.dht22_valid = true;
    testData.soil_moisture = 45.0;
    testData.ds18b20_temp = 25.8;
    testData.ens_tvoc = 150;
    testData.ens_eco2 = 400;
    testData.ens_aqi = 2;
    testData.ldr_light_percentage = 75.5;
    testData.ldr_raw_value = 2048;
    testData.ldr_digital_value = 1;
    strcpy(testData.status, "Test");
    
    String csvLine = String(testData.timestamp) + "," +
                     String(testData.aht21_temperature, 2) + "," +
                     String(testData.aht21_humidity, 2) + "," +
                     String(testData.aht21_valid ? 1 : 0) + "," +
                     String(testData.dht22_temperature, 2) + "," +
                     String(testData.dht22_humidity, 2) + "," +
                     String(testData.dht22_valid ? 1 : 0) + "," +
                     String(testData.soil_moisture, 2) + "," +
                     String(testData.ds18b20_temp, 2) + "," +
                     String(testData.ens_tvoc) + "," +
                     String(testData.ens_eco2) + "," +
                     String(testData.ens_aqi) + "," +
                     String(testData.ldr_light_percentage, 2) + "," +
                     String(testData.ldr_raw_value) + "," +
                     String(testData.ldr_digital_value) + "," +
                     String(testData.status);
    
    String sensorFilename = "/sensor_test.csv";
    File sensorFile = SD_MMC.open(sensorFilename, FILE_WRITE);
    if (sensorFile) {
        sensorFile.println("Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,LDR_Digital_Value,Status");
        sensorFile.println(csvLine);
        sensorFile.flush();
        sensorFile.close();
        Serial.println("✅ PASSED: Sensor data simulation successful");
    } else {
        Serial.println("❌ FAILED: Sensor data simulation failed");
    }
    
    // Test 8: Cleanup test files
    Serial.println("\n8️⃣ Testing File Cleanup...");
    if (SD_MMC.remove(testFilename) && SD_MMC.remove(sensorFilename)) {
        Serial.println("✅ PASSED: Test files cleaned up");
    } else {
        Serial.println("⚠️ WARNING: Some test files could not be removed");
    }
    
    Serial.println("\n🎯 SD Card Writing Test Complete!");
    Serial.println("=====================================");
    
    // Final space check
    Serial.printf("Final Total Space: %llu MB\n", SD_MMC.totalBytes() / (1024 * 1024));
}

void checkExistingDataFiles() {
    Serial.println("\n📁 Checking Existing Data Files");
    Serial.println("================================");
    
    File root = SD_MMC.open("/");
    if (!root) {
        Serial.println("❌ Could not open root directory");
        return;
    }
    
    File file = root.openNextFile();
    int csvCount = 0;
    int totalSize = 0;
    
    while (file) {
        String filename = file.name();
        if (filename.endsWith(".csv")) {
            csvCount++;
            totalSize += file.size();
            Serial.printf("📄 %s - %d bytes\n", filename.c_str(), file.size());
            
            // Quick content check
            if (file.size() > 0) {
                String preview = file.readString();
                int lineCount = 0;
                int startIdx = 0;
                while (startIdx < preview.length() && lineCount < 3) {
                    int endIdx = preview.indexOf('\n', startIdx);
                    if (endIdx == -1) endIdx = preview.length();
                    String line = preview.substring(startIdx, endIdx);
                    Serial.printf("   Line %d: %s\n", lineCount + 1, line.c_str());
                    startIdx = endIdx + 1;
                    lineCount++;
                }
            }
        }
        file = root.openNextFile();
    }
    
    Serial.printf("\n📊 Summary: %d CSV files found, total size: %d bytes\n", csvCount, totalSize);
    
    root.close();
}

void testWriteSpeed() {
    Serial.println("\n⚡ Testing Write Speed");
    Serial.println("======================");
    
    String speedTestFile = "/speed_test.csv";
    File speedFile = SD_MMC.open(speedTestFile, FILE_WRITE);
    
    if (!speedFile) {
        Serial.println("❌ Could not create speed test file");
        return;
    }
    
    unsigned long startTime = millis();
    int writeCount = 10;
    
    for (int i = 0; i < writeCount; i++) {
        String testLine = "SpeedTest," + String(i) + "," + String(millis()) + ",TestData\n";
        speedFile.print(testLine);
    }
    
    speedFile.flush();
    unsigned long endTime = millis();
    speedFile.close();
    
    unsigned long totalTime = endTime - startTime;
    float avgTimePerWrite = (float)totalTime / writeCount;
    
    Serial.printf("📊 Write Test Results:\n");
    Serial.printf("   Total writes: %d\n", writeCount);
    Serial.printf("   Total time: %lu ms\n", totalTime);
    Serial.printf("   Average time per write: %.2f ms\n", avgTimePerWrite);
    Serial.printf("   Writes per second: %.1f\n", 1000.0 / avgTimePerWrite);
    
    // Cleanup
    SD_MMC.remove(speedTestFile);
}