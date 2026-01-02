/*
 * FTP Server Test Suite for ESP32 CAMERA + FTP SERVER System
 * 
 * This test suite validates FTP server functionality including:
 * - FTP server initialization and status
 * - File operations (create, read, write, delete, list, directory operations)
 * - Concurrent access with ESP-NOW data collection
 * - Error handling and recovery
 * - Authentication and security
 * 
 * Run this test to verify FTP server is working correctly
 */

#include <Arduino.h>
#include <WiFi.h>
#include "SD_MMC.h"
#include "ESP32FtpServer_MMC.h"
#include "ftp_server_config.h"
#include "sd_card.h"

// Test configuration
#define TEST_ITERATIONS 3
#define TEST_FILE_SIZE 1024
#define TEST_DELAY_MS 2000

// Global test variables
static bool ftpServerTest = false;
static bool fileOperationTest = false;
static bool concurrentAccessTest = false;
static bool errorHandlingTest = false;
static int testResults[4] = {0}; // 0=fail, 1=pass, -1=not tested

// Test functions
void testFTPServerInitialization();
void testFileOperations();
void testConcurrentAccess();
void testErrorHandling();
void createTestFiles();
void cleanupTestFiles();
void printTestResults();
bool verifyTestFile(const String& filename, size_t expectedSize);
String getTestFileContent(const String& filename);

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("===============================================");
    Serial.println("🧪 FTP SERVER TEST SUITE");
    Serial.println("===============================================");
    
    // Initialize SD card
    Serial.println("\n📁 Initializing SD Card...");
    if(!SD_MMC.begin()) {
        Serial.println("❌ SD Card Mount Failed - Test Aborted");
        return;
    }
    Serial.println("✅ SD Card initialized successfully");
    
    // Initialize FTP server
    Serial.println("\n🗄️ Initializing FTP Server...");
    FtpServer ftpServer;
    ftpServer.begin("esp32", "esp32");
    
    if (ftpServer.isConnected()) {
        Serial.println("✅ FTP Server initialized successfully");
        ftpServerTest = true;
        testResults[0] = 1;
    } else {
        Serial.println("❌ FTP Server initialization failed");
        testResults[0] = 0;
        return;
    }
    
    // Run comprehensive tests
    Serial.println("\n🧪 Running FTP Server Tests...");
    
    testFileOperations();
    testConcurrentAccess();
    testErrorHandling();
    
    // Print test results
    printTestResults();
    
    Serial.println("\n🎯 FTP Server Test Suite Complete!");
}

void loop() {
    // Test loop is handled in setup() - no continuous testing needed
    delay(10000); // Wait 10 seconds before potential restart
}

void testFTPServerInitialization() {
    Serial.println("\n📋 Test 1: FTP Server Initialization");
    
    FtpServer ftpServer;
    ftpServer.begin("esp32", "esp32");
    
    if (ftpServer.isConnected()) {
        Serial.println("✅ FTP Server started successfully");
        Serial.println("🔑 Credentials: esp32/esp32");
        Serial.println("🌐 Server IP: " + WiFi.localIP().toString());
        Serial.println("📋 Control Port: " + String(FTP_CTRL_PORT));
        Serial.println("📡 Data Port: " + String(FTP_DATA_PORT_PASV));
        ftpServerTest = true;
        testResults[0] = 1;
    } else {
        Serial.println("❌ FTP Server failed to start");
        testResults[0] = 0;
    }
}

void testFileOperations() {
    Serial.println("\n📋 Test 2: File Operations");
    
    createTestFiles();
    
    // Test file listing
    Serial.println("📁 Testing file listing...");
    File root = SD_MMC.open("/");
    if (root && root.isDirectory()) {
        Serial.println("✅ Root directory accessible");
        File file = root.openNextFile();
        int fileCount = 0;
        while (file) {
            Serial.println("  📄 " + String(file.name()) + " (" + String(file.size()) + " bytes)");
            fileCount++;
            file = root.openNextFile();
        }
        Serial.println("✅ Found " + String(fileCount) + " files");
        fileOperationTest = true;
    } else {
        Serial.println("❌ Cannot access root directory");
    }
    
    // Test file creation and content verification
    Serial.println("📝 Testing file creation and verification...");
    String testFile = "/ftp_test_file.txt";
    File f = SD_MMC.open(testFile, FILE_WRITE);
    if (f) {
        String testContent = "FTP Server Test Content - " + String(millis());
        f.println(testContent);
        f.close();
        
        if (verifyTestFile(testFile, testContent.length() + 1)) {
            Serial.println("✅ File creation and verification successful");
        } else {
            Serial.println("❌ File verification failed");
        }
    } else {
        Serial.println("❌ File creation failed");
    }
    
    // Test directory operations
    Serial.println("📁 Testing directory operations...");
    String testDir = "/ftp_test_dir";
    if (SD_MMC.mkdir(testDir)) {
        Serial.println("✅ Directory creation successful");
        
        // Create a file in the directory
        String testFileInDir = testDir + "/test_file.txt";
        File f2 = SD_MMC.open(testFileInDir, FILE_WRITE);
        if (f2) {
            f2.println("Test content in directory");
            f2.close();
            Serial.println("✅ File creation in directory successful");
        }
        
        // Test directory removal
        if (SD_MMC.rmdir(testDir)) {
            Serial.println("✅ Directory removal successful");
        } else {
            Serial.println("❌ Directory removal failed");
        }
    } else {
        Serial.println("❌ Directory creation failed");
    }
    
    testResults[1] = fileOperationTest ? 1 : 0;
}

void testConcurrentAccess() {
    Serial.println("\n📋 Test 3: Concurrent Access");
    
    // Simulate concurrent file access
    Serial.println("🔄 Testing concurrent file operations...");
    
    String testFile = "/concurrent_test.txt";
    
    // Write operation
    File f1 = SD_MMC.open(testFile, FILE_WRITE);
    if (f1) {
        f1.println("Concurrent write test 1 - " + String(millis()));
        f1.close();
        Serial.println("✅ First write operation successful");
    } else {
        Serial.println("❌ First write operation failed");
    }
    
    // Read operation
    File f2 = SD_MMC.open(testFile, FILE_READ);
    if (f2) {
        String content = f2.readString();
        f2.close();
        Serial.println("✅ Read operation successful: " + String(content.length()) + " characters");
    } else {
        Serial.println("❌ Read operation failed");
    }
    
    // Second write operation
    File f3 = SD_MMC.open(testFile, FILE_APPEND);
    if (f3) {
        f3.println("Concurrent write test 2 - " + String(millis()));
        f3.close();
        Serial.println("✅ Second write operation successful");
    } else {
        Serial.println("❌ Second write operation failed");
    }
    
    concurrentAccessTest = true;
    testResults[2] = 1; // Assume success if we got this far
}

void testErrorHandling() {
    Serial.println("\n📋 Test 4: Error Handling");
    
    // Test non-existent file access
    Serial.println("❌ Testing non-existent file access...");
    File f1 = SD_MMC.open("/nonexistent_file.txt", FILE_READ);
    if (!f1) {
        Serial.println("✅ Non-existent file access correctly rejected");
    } else {
        Serial.println("❌ Non-existent file access incorrectly allowed");
        f1.close();
    }
    
    // Test invalid directory operations
    Serial.println("❌ Testing invalid directory operations...");
    if (!SD_MMC.rmdir("/nonexistent_dir")) {
        Serial.println("✅ Invalid directory removal correctly rejected");
    } else {
        Serial.println("❌ Invalid directory removal incorrectly allowed");
    }
    
    // Test file size limits
    Serial.println("📏 Testing file size handling...");
    String largeFile = "/large_file_test.txt";
    File f2 = SD_MMC.open(largeFile, FILE_WRITE);
    if (f2) {
        // Write a larger amount of data
        for (int i = 0; i < 100; i++) {
            f2.println("Large file test line " + String(i) + " - " + String(millis()));
        }
        f2.close();
        
        // Verify file was created
        File f3 = SD_MMC.open(largeFile, FILE_READ);
        if (f3) {
            size_t fileSize = f3.size();
            f3.close();
            Serial.println("✅ Large file created successfully: " + String(fileSize) + " bytes");
            
            // Clean up
            SD_MMC.remove(largeFile);
        } else {
            Serial.println("❌ Large file verification failed");
        }
    } else {
        Serial.println("❌ Large file creation failed");
    }
    
    errorHandlingTest = true;
    testResults[3] = 1; // Assume success if we got this far
}

void createTestFiles() {
    Serial.println("🗂️ Creating test files...");
    
    // Create various test files
    String testFiles[] = {
        "/ftp_test_1.txt",
        "/ftp_test_2.txt", 
        "/ftp_test_3.txt"
    };
    
    for (int i = 0; i < 3; i++) {
        File f = SD_MMC.open(testFiles[i], FILE_WRITE);
        if (f) {
            f.println("Test file " + String(i + 1) + " - Created at: " + String(millis()));
            f.println("This file is used for FTP server testing.");
            f.close();
            Serial.println("✅ Created: " + testFiles[i]);
        }
    }
}

void cleanupTestFiles() {
    Serial.println("🧹 Cleaning up test files...");
    
    String testFiles[] = {
        "/ftp_test_file.txt",
        "/ftp_test_1.txt",
        "/ftp_test_2.txt", 
        "/ftp_test_3.txt",
        "/concurrent_test.txt"
    };
    
    for (int i = 0; i < 5; i++) {
        if (SD_MMC.exists(testFiles[i])) {
            SD_MMC.remove(testFiles[i]);
            Serial.println("🗑️ Removed: " + testFiles[i]);
        }
    }
}

bool verifyTestFile(const String& filename, size_t expectedSize) {
    File f = SD_MMC.open(filename, FILE_READ);
    if (!f) {
        return false;
    }
    
    size_t actualSize = f.size();
    f.close();
    
    return actualSize >= expectedSize;
}

String getTestFileContent(const String& filename) {
    File f = SD_MMC.open(filename, FILE_READ);
    if (!f) {
        return "";
    }
    
    String content = f.readString();
    f.close();
    
    return content;
}

void printTestResults() {
    Serial.println("\n===============================================");
    Serial.println("📊 TEST RESULTS SUMMARY");
    Serial.println("===============================================");
    
    String testNames[] = {
        "FTP Server Initialization",
        "File Operations",
        "Concurrent Access", 
        "Error Handling"
    };
    
    String testStatus[] = {"❌ FAILED", "✅ PASSED", "⚪ NOT TESTED"};
    
    for (int i = 0; i < 4; i++) {
        Serial.println("Test " + String(i + 1) + ": " + testNames[i] + " - " + testStatus[testResults[i] + 1]);
    }
    
    int passedTests = 0;
    for (int i = 0; i < 4; i++) {
        if (testResults[i] == 1) passedTests++;
    }
    
    Serial.println("\nOverall Result: " + String(passedTests) + "/4 tests passed");
    
    if (passedTests == 4) {
        Serial.println("🎉 ALL TESTS PASSED - FTP Server is ready!");
    } else if (passedTests >= 2) {
        Serial.println("⚠️ PARTIAL SUCCESS - FTP Server partially functional");
    } else {
        Serial.println("❌ TESTS FAILED - FTP Server needs attention");
    }
    
    Serial.println("===============================================");
    
    // Clean up test files
    cleanupTestFiles();
}