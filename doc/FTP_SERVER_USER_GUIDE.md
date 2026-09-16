# FTP Server User Guide
## ESP32 Camera + FTP Server System

### Overview
This guide explains how to use the FTP server functionality integrated into your ESP32 camera system. The FTP server allows remote access to the SD card for reading, writing, and managing sensor data files.

---

## 🔗 **Connection Information**

### Network Details
- **ESP32 IP Address**: Use Serial Monitor to find your ESP32's IP address
- **FTP Port**: 21 (Command Port)
- **Data Port**: 50009 (Passive Mode)
- **Protocol**: FTP with passive data connections

### Authentication
- **Username**: `esp32`
- **Password**: `esp32`

### Connection Examples

#### Windows Command Prompt:
```cmd
ftp [ESP32_IP_ADDRESS]
Username: esp32
Password: esp32
```

#### FileZilla (Recommended):
```
Host: [ESP32_IP_ADDRESS]
Port: 21
Protocol: FTP - File Transfer Protocol
Encryption: Use explicit FTP over TLS if available
Logon Type: Normal
User: esp32
Password: esp32
```

#### Linux/macOS Terminal:
```bash
ftp [ESP32_IP_ADDRESS]
Connected to [ESP32_IP_ADDRESS].
220--- Welcome to ESP32 FTP Server ---
Name (192.168.1.100:user): esp32
331 OK. Password required
Password: esp32
230 OK.
ftp>
```

---

## 📁 **File System Structure**

The FTP server provides access to the SD card file system:

```
/
├── se_data_YYYYMMDD_HHMM.csv    # Sensor data files (auto-generated)
├── system_logs/                 # System log files
├── config/                      # Configuration files
├── ftp_server_test_files/       # Test files (if any)
└── [user_files]/                # User-uploaded files
```

### Sensor Data Files
- **Format**: CSV (Comma-Separated Values)
- **Naming**: `se_data_YYYYMMDD_HHMM.csv`
- **Content**: Timestamped sensor readings from multiple sensors
- **Rotation**: New file every 5 minutes
- **Size**: Typically 1-10KB per file depending on data frequency

---

## 🛠️ **Supported FTP Commands**

### File Operations
| Command | Description | Example |
|---------|-------------|---------|
| `LIST` | List files and directories | `LIST` or `LIST -la` |
| `NLST` | List file names only | `NLST` |
| `MLSD` | Machine-readable directory listing | `MLSD` |
| `RETR` | Download file | `RETR se_data_20241201_1430.csv` |
| `STOR` | Upload file | `STOR new_file.txt` |
| `APPE` | Append to file | `APPEND data.txt` |
| `DELE` | Delete file | `DELE unwanted_file.txt` |

### Directory Operations
| Command | Description | Example |
|---------|-------------|---------|
| `CWD` | Change working directory | `CWD system_logs` |
| `CDUP` | Go to parent directory | `CDUP` |
| `PWD` | Print working directory | `PWD` |
| `MKD` | Make directory | `MKD backup_files` |
| `RMD` | Remove directory | `RMD empty_folder` |

### File Management
| Command | Description | Example |
|---------|-------------|---------|
| `RNFR` | Rename from | `RNFR old_name.txt` |
| `RNTO` | Rename to | `RNTO new_name.txt` |
| `SIZE` | Get file size | `SIZE se_data_20241201_1430.csv` |
| `TYPE` | Set transfer type | `TYPE I` (binary) or `TYPE A` (ASCII) |

### System Commands
| Command | Description | Example |
|---------|-------------|---------|
| `SYST` | Get system type | `SYST` |
| `NOOP` | No operation (keep alive) | `NOOP` |
| `QUIT` | Disconnect | `QUIT` |

---

## 📋 **Usage Examples**

### 1. Listing Available Data Files
```ftp
ftp> LIST
150 Accepted data connection
01-01-2000  00:00AM <DIR> system_logs
01-01-2000  00:00AM 2847 se_data_20241201_1430.csv
01-01-2000  00:00AM 3156 se_data_20241201_1435.csv
01-01-2000  00:00AM 2891 se_data_20241201_1440.csv
226 4 matches total
```

### 2. Downloading Latest Sensor Data
```ftp
ftp> RETR se_data_20241201_1440.csv
150-Connected to port 50009
150 2891 bytes to download
226-File successfully transferred
226 1250 ms, 2.31 kbytes/s
```

### 3. Creating a Backup Directory
```ftp
ftp> MKD backup_20241201
257 "backup_20241201" - Directory successfully created
ftp> CWD backup_20241201
250 CWD Ok. Current directory is "/backup_20241201"
```

### 4. Uploading Configuration Files
```ftp
ftp> TYPE I
200 TYPE is now 8-bit binary
ftp> STOR sensor_config.json
150 Connected to port 50009
226 File successfully transferred
```

### 5. Getting File Information
```ftp
ftp> SIZE se_data_20241201_1440.csv
213 2891
```

---

## 🔧 **System Status and Monitoring**

### ESP32 Serial Monitor Output
The ESP32 provides detailed status information:

```
=== System Status ===
ESP-NOW: Connected - Peer: 68:25:DD:33:A0:C4
STA: Connected (IP: 192.168.1.100)
=== SD Card Statistics ===
Total Writes: 156
Successful: 155
Failed: 1
Success Rate: 99.4%
Current File: /se_data_20241201_1440.csv
```

### FTP Server Status
Monitor FTP server activity through Serial Monitor:

```
🔗 FTP Client connected
📥 FTP RETR: se_data_20241201_1440.csv
📊 FTP Transfer complete: 2891 bytes in 1250 ms (2.31 kbytes/s)
```

---

## ⚠️ **Troubleshooting**

### Connection Issues

#### Problem: "Connection refused"
**Solutions:**
1. Check ESP32 is powered on and connected to WiFi
2. Verify correct IP address from Serial Monitor
3. Ensure no firewall blocking port 21
4. Try connecting from different network if on public WiFi

#### Problem: "Login failed"
**Solutions:**
1. Verify credentials: username=`esp32`, password=`esp32`
2. Check for typos in username/password
3. Restart ESP32 if authentication issues persist

#### Problem: "No data connection"
**Solutions:**
1. Use passive mode (PASV) - should be automatic
2. Check firewall allows port 50009
3. Try different FTP client with better passive mode support

### File Access Issues

#### Problem: "Permission denied"
**Solutions:**
1. File may be currently written by ESP-NOW system
2. Wait a moment and retry (ESP-NOW writes are brief)
3. Check file isn't open in another application

#### Problem: "File not found"
**Solutions:**
1. Use `LIST` command to see available files
2. Check file naming format: `se_data_YYYYMMDD_HHMM.csv`
3. Verify correct directory with `PWD` command

### Performance Issues

#### Problem: Slow transfers
**Solutions:**
1. Check WiFi signal strength
2. Close other network applications
3. Try transferring smaller files first
4. Monitor ESP32 Serial for error messages

#### Problem: Connection timeouts
**Solutions:**
1. Use `NOOP` command periodically to keep connection alive
2. Increase timeout settings in FTP client
3. Check ESP32 isn't overloaded with ESP-NOW processing

---

## 🔒 **Security Best Practices**

### Network Security
1. **Use on Trusted Networks**: Only use FTP on secure, trusted networks
2. **Change Default Credentials**: Modify username/password in `ftp_server_config.h`
3. **Monitor Access**: Watch Serial Monitor for unexpected connections
4. **Firewall Configuration**: Restrict access to port 21 from external networks

### File Security
1. **Backup Important Data**: Always backup sensor data before deletion
2. **Verify File Integrity**: Check downloaded files aren't corrupted
3. **Limit Write Access**: Be cautious with upload/append operations
4. **Regular Cleanup**: Remove unnecessary files to preserve SD card space

### System Security
1. **Monitor System Logs**: Check Serial output for suspicious activity
2. **Update Credentials**: Change default FTP credentials for production use
3. **Limit Access Time**: Disconnect FTP sessions when not needed
4. **SD Card Health**: Monitor SD card space and performance

---

## 📊 **Data File Format**

### Sensor Data CSV Structure
```csv
Timestamp,AHT21_Temp,AHT21_Humidity,AHT21_Valid,DHT22_Temp,DHT22_Humidity,DHT22_Valid,Soil_Moisture_Raw,DS18B20_Temp,ENS_TVOC,ENS_ECO2,ENS_AQI,LDR_Light_Percent,LDR_Raw_Value,Status
2024-12-01 14:30:01,24.5,65.2,1,25.1,64.8,1,1843,24.2,120,400,75,78.5,2048.0,ACTIVE
2024-12-01 14:30:06,24.6,65.1,1,25.2,64.7,1,1838,24.3,125,405,76,78.3,2050.0,ACTIVE
```

### Field Descriptions
- **Timestamp**: ISO format date and time
- **AHT21_Temp/Humidity**: Temperature and humidity from AHT21 sensor
- **DHT22_Temp/Humidity**: Temperature and humidity from DHT22 sensor  
- **Soil_Moisture_Raw**: Raw soil moisture ADC value (0-4095; 0 = dry, 4095 = saturated)
- **DS18B20_Temp**: Temperature from DS18B20 waterproof sensor
- **ENS_TVOC/ECO2/AQI**: Air quality measurements
- **LDR_Light_Percent**: Light level percentage (derived from the raw value)
- **LDR_Raw_Value**: Raw LDR ADC value (0-4095) - the digital 0/1 field was removed (LDR v2)
- **Status**: System status (ACTIVE/ERROR/SLEEP)

---

## 🆘 **Support and Maintenance**

### Getting Help
1. **Check Serial Monitor**: Most errors and status messages appear here
2. **Review This Guide**: Most common issues are covered above
3. **Test with Different Clients**: Try multiple FTP clients to isolate issues
4. **Monitor System Resources**: Check ESP32 memory and SD card space

### Regular Maintenance
1. **Backup Data**: Regularly download and backup sensor data
2. **Clean Old Files**: Remove old CSV files to free SD card space
3. **Monitor Performance**: Watch for slow transfers or connection issues
4. **Update Configuration**: Modify FTP settings as needed

### System Recovery
If FTP server becomes unresponsive:
1. Power cycle the ESP32
2. Check WiFi connectivity
3. Verify SD card is properly inserted
4. Monitor Serial output for error messages

---

## 📈 **Advanced Usage**

### Batch Data Collection Script (Linux/macOS)
```bash
#!/bin/bash
ESP32_IP="192.168.1.100"
BACKUP_DIR="./sensor_data_backup_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$BACKUP_DIR"

ftp -n $ESP32_IP << EOF
user esp32 esp32
binary
cd /
mget se_data_*.csv
bye
EOF

mv se_data_*.csv "$BACKUP_DIR"/
echo "Data backed up to: $BACKUP_DIR"
```

### PowerShell Script (Windows)
```powershell
$ESP32_IP = "192.168.1.100"
$BackupDir = ".\sensor_data_backup_$(Get-Date -Format 'yyyyMMdd_HHmmss')"
New-Item -ItemType Directory -Path $BackupDir -Force

ftp $ESP32_IP << EOF
esp32
esp32
binary
cd /
mget se_data_*.csv
bye
EOF

Move-Item se_data_*.csv $BackupDir\
Write-Host "Data backed up to: $BackupDir"
```

### Automated Data Processing
```python
import pandas as pd
import ftplib
from datetime import datetime, timedelta

def download_latest_sensor_data():
    ftp = ftplib.FTP('192.168.1.100', 'esp32', 'esp32')
    ftp.cwd('/')
    
    # Get list of CSV files
    files = ftp.nlst('se_data_*.csv')
    
    # Download latest file
    latest_file = max(files)
    with open(latest_file, 'wb') as f:
        ftp.retrbinary('RETR ' + latest_file, f.write)
    
    # Process data
    df = pd.read_csv(latest_file)
    print(f"Downloaded {len(df)} records from {latest_file}")
    
    ftp.quit()
    return df

# Run data collection
sensor_data = download_latest_sensor_data()
```

---

## 🎯 **Quick Reference Card**

```
┌─────────────────────────────────────────────────────┐
│              ESP32 FTP SERVER QUICK REFERENCE       │
├─────────────────────────────────────────────────────┤
│ Connection:  ftp [IP_ADDRESS]                       │
│ Username:    esp32                                  │
│ Password:    esp32                                  │
│ Port:        21                                     │
├─────────────────────────────────────────────────────┤
│ Essential Commands:                                 │
│   LIST        - List files                          │
│   RETR file   - Download file                       │
│   STOR file   - Upload file                         │
│   DELE file   - Delete file                         │
│   CWD dir     - Change directory                    │
│   PWD         - Show current directory              │
│   SIZE file   - Get file size                       │
│   QUIT        - Disconnect                          │
├─────────────────────────────────────────────────────┤
│ File Format:  se_data_YYYYMMDD_HHMM.csv            │
│ Data Type:    CSV with sensor readings             │
│ Auto-Rotate:  Every 5 minutes                      │
└─────────────────────────────────────────────────────┘
```

---

**End of FTP Server User Guide**

For technical support or questions, check the ESP32 Serial Monitor output and refer to the troubleshooting section above.