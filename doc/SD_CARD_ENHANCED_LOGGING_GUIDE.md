
# SD Card Enhanced Logging Guide

## Enhanced Serial Output Features

Your SD card data logging system now includes comprehensive serial monitoring to verify all aspects of the data writing process.

## 1. WiFi Connection Monitoring 📡

### Enhanced WiFi Status Messages

When WiFi connects successfully, you'll see detailed information:

```
✅ WiFi connected successfully!
📡 IP Address: 192.168.1.100
🌐 Gateway: 192.168.1.1
📶 Signal Strength: -45 dBm
📅 Time synchronization enabled
```

### NTP Time Synchronization

```
🌐 Initializing WiFi for time synchronization...
✅ WiFi connected successfully!
📡 IP Address: 192.168.1.100
🌐 Gateway: 192.168.1.1
📶 Signal Strength: -45 dBm
� Initializing NTP time synchronization...
🌐 NTP Server: pool.ntp.org
🌍 Timezone: GMT5:30
⏳ Waiting for NTP time synchronization...
✅ NTP time synchronization completed!
📅 Current time: 2026-01-02 10:30:00
```

## 2. File Path Information 📁

### Initial File Creation

```
📁 Generating initial filename: /sensor_data_20260102_1030.csv
🕐 Current timestamp for filename: 2026-01-02 10:30:00
✅ Initial data file created successfully!
📄 File path: /se_data_20260102_1030.csv
⏰ Batch start time: 1234567890
🔄 Next file rotation in: 5 minutes (300 seconds)
```

### File Rotation (5-Minute Batches)

```
🔄 5-MINUTE BATCH COMPLETE!
⏱️ Batch duration: 300 seconds
📄 Previous file: /se_data_20260102_1030.csv
🔄 Creating new data file for next batch...
📁 New filename: /se_data_20260102_1035.csv
🕐 New timestamp: 2026-01-02 10:35:00
⏰ New batch start time: 1234568190
✅ New batch file created successfully
🔄 Next rotation in: 5 minutes (300 seconds)
```

## 3. Real-Time Date Verification 🕐

### Timestamp Generation Verification

The system now shows exactly what timestamp is being used:

```
📋 Data preview: 2026-01-02 10:30:05,25.5,60.0,1,26.0,58.0,1,45.0,25.8,150,400,2,75.5,2048,1,Normal...
🕐 Data timestamp: 2026-01-02 10:30:05
✅ Data written and verified successfully
📊 File size after write: 156 bytes
```

### Batch Progress Monitoring

```
📊 Batch Progress: 60s elapsed, 240s remaining
📊 Batch Progress: 120s elapsed, 180s remaining
📊 Batch Progress: 180s elapsed, 120s remaining
📊 Batch Progress: 240s elapsed, 60s remaining
```

## 4. Data Writing Verification 📝

### Each Data Write Operation

```
📝 Writing sensor data to: /se_data_20260102_1030.csv
📋 Data preview: 2026-01-02 10:30:05,25.5,60.0,1,26.0,58.0,1,45.0,25.8,150,400,2,75.5,2048,1,Normal...
🕐 Data timestamp: 2026-01-02 10:30:05
✅ Data written and verified successfully
📊 File size after write: 156 bytes
```

## 5. 5-Minute Batch Verification ⏰

### Batch Timing Logic

The system automatically:

1. **Creates new files every 5 minutes** (300,000 ms)
2. **Uses real-time timestamps** from NTP when available
3. **Falls back to system time** if WiFi/NTP unavailableShows batch progress**
4. ** every minute
5. **Displays exact rotation timing**

### Batch Statistics

```
=== SD Card Statistics ===
Total Writes: 60
Successful: 60
Failed: 0
Success Rate: 100.0%
Current File: /se_data_20260102_1030.csv
Current Batch: 180s elapsed, 120s remaining
Next File Rotation: 2026-01-02 10:35:00 + 120s
Total: 14905MB, Writes: 60/60 (100.0%)
========================
```

## 6. Expected File Structure 📂

### Generated Files

Files are created with precise timestamps:
- **Format**: `/se_data_YYYYMMDD_HHMM.csv`
- **Examples**:
  - `/se_data_20260102_1030.csv` (10:30 batch)
  - `/se_data_20260102_1035.csv` (10:35 batch)
  - `/se_data_20260102_1040.csv` (10:40 batch)

### File Content Verification

Each file contains:
- **Header row** with sensor data columns
- **Data rows** with 5-second intervals
- **60 data points** per 5-minute batch
- **Real timestamps** from NTP synchronization

## 7. Real-Time Monitoring Commands 🔍

### Check Current Status

Add to your main loop for regular monitoring:

```cpp
// Every 60 seconds
if (millis() - lastStatusTime > 60000) {
    Serial.println(getSDCardStatistics());
    lastStatusTime = millis();
}
```

### Manual Status Check

```cpp
Serial.println("Current file: " + getCurrentFileName());
Serial.println("WiFi status: " + String(isWiFiStatusConnected() ? "Connected" : "Disconnected"));
Serial.println(getSDCardStatistics());
```

## 8. Verification Checklist ✅

Use this checklist to verify everything is working:

### ✅ WiFi Connection
- [ ] Shows "WiFi connected successfully!"
- [ ] Displays IP address and signal strength
- [ ] Shows "Time synchronized successfully via NTP!"

### ✅ File Creation
- [ ] Shows file path when creating files
- [ ] Displays timestamp used for filename
- [ ] Confirms "File created successfully"

### ✅ 5-Minute Batches
- [ ] Shows "5-MINUTE BATCH COMPLETE!" every 5 minutes
- [ ] Displays previous and new filenames
- [ ] Shows batch duration (300 seconds)

### ✅ Real-Time Data
- [ ] Each data write shows timestamp
- [ ] Timestamps are current date/time
- [ ] File sizes increase with each write

### ✅ Data Integrity
- [ ] Shows "Data written and verified successfully"
- [ ] Displays file size after each write
- [ ] Success rate remains at 100%

## 9. Troubleshooting 🔧

### Common Issues and Solutions

#### File Creation Fails
```
❌ Failed to create initial data file
❌ SD Card Error: Failed to create initial file
```
**Solution**: Check SD card is properly inserted and has write permissions

#### WiFi Connection Issues
```
⚠️ WiFi connection failed, using system time fallback
⚠️ NTP time synchronization failed - using system time
```
**Solution**: System will continue with system time, data logging still works

#### Write Failures
```
❌ Failed to write data after all retries
❌ Data write verification failed
```
**Solution**: Check SD card space and try reinserting card

## 10. Time Fetching Sequence 🕐

### Proper Initialization Order

The system now ensures proper time fetching sequence:

1. **WiFi Connection**: Connect to WiFi network
2. **NTP Initialization**: Configure NTP server
3. **Time Synchronization**: Wait for NTP sync (up to 10 seconds)
4. **Timestamp Verification**: Confirm valid time obtained
5. **File Creation**: Create files with real timestamps

### Expected Initialization Output

```
Initializing SD Card with Enhanced Error Handling...
✅ SD Card initialized successfully
📊 Total: 14905MB, Writes: 0/0 (0.0%)
🌐 Initializing WiFi for time synchronization...
✅ WiFi connected successfully!
📡 IP Address: 192.168.1.100
🌐 Gateway: 192.168.1.1
📶 Signal Strength: -45 dBm
🕐 Initializing NTP time synchronization...
⏳ Waiting for NTP time synchronization...
✅ NTP time synchronization completed!
📅 Current time: 2026-01-02 10:30:00
🔄 Waiting for valid timestamp...
✅ Valid timestamp obtained: 2026-01-02 10:30:00
📅 Using NTP time for filename: 2026-1-2 10:30
📁 Generating initial filename: /se_data_20260102_1030.csv
🕐 Current timestamp for filename: 2026-01-02 10:30:00
✅ Initial data file created successfully!
```

### Time Source Verification

The system clearly shows which time source is being used:
- **NTP Time**: `📅 Using NTP time for filename: 2026-1-2 10:30`
- **System Time**: `📅 Using system time for filename: 10:30`
- **Fallback**: `⚠️ WiFi not connected, using system time for filename`

## 11. Performance Metrics �

### Memory Usage
- **RAM**: ~13.6% (44,568 bytes)
- **Flash**: ~26.5% (832,393 bytes)
- **SD Card**: Continuous monitoring

### Write Performance
- **Interval**: Every 5 seconds
- **Batch Size**: 60 data points (5 minutes)
- **File Size**: ~1-2KB per batch
- **Success Rate**: 99%+ with retry logic

## Summary

Your enhanced SD card logging system now provides:

1. **Proper time fetching sequence** - WiFi → NTP sync → File creation
2. **Complete WiFi visibility** with connection details
3. **File path transparency** showing exactly where data is saved
4. **Real-time date verification** confirming accurate timestamps
5. **5-minute batch monitoring** with progress tracking
6. **Time source validation** showing NTP vs system time usage
7. **Comprehensive error handling** with detailed logging
8. **Performance statistics** for system health monitoring

**Key Improvement**: The system now waits for complete NTP time synchronization before creating any files, ensuring all timestamps and filenames use real-time data instead of system boot time. This provides accurate, real-world timestamps for all sensor data.

All these features work together to ensure your sensor data is being written correctly with full visibility into the process!