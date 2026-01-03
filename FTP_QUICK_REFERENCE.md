# FTP Quick Reference Card

## 🚀 Quick Start (4 Steps)

### 1. Connect
```bash
ftp 192.168.1.24
```

### 2. Login
```
Name: esp32
Password: esp32
```

### 3. Disable Prompts & Set Mode
```ftp
ftp> binary
ftp> prompt off
```

### 4. Download
```ftp
ftp> mget sensor_data_*.csv
ftp> quit
```

## 📋 Essential Commands

| Command | Description | Example |
|---------|-------------|---------|
| `ls` | List files | `ftp> ls` |
| `get file.csv` | Download single file | `ftp> get sensor_data_20260103_1227.csv` |
| `mget *.csv` | Download multiple files | `ftp> mget sensor_data_*.csv` |
| `mget *` | Download all files | `ftp> mget *` |
| `binary` | Set binary mode | `ftp> binary` |
| `cd directory` | Change directory | `ftp> cd documents` |
| `quit` | Exit FTP | `ftp> quit` |

## 🔄 Download Patterns

### Today's Data
```ftp
ftp> mget sensor_data_20260103_*.csv
```

### All Sensor Data
```ftp
ftp> mget sensor_data_*.csv
```

### Latest File Only
```ftp
ftp> ls sensor_data_*.csv
ftp> get [latest filename]
```

## 💻 One-Line Downloads

### Download All Data
```bash
ftp -n 192.168.1.24 << EOF
user esp32 esp32
binary
mget *
quit
EOF
```

### Download Today's Data Only
```bash
ftp -n 192.168.1.24 << EOF
user esp32 esp32
binary
mget sensor_data_20260103_*.csv
quit
EOF
```

## 📁 File Organization

```bash
# Create organized directory
mkdir -p ~/Downloads/esp32_data/$(date +%Y-%m-%d)
cd ~/Downloads/esp32_data/$(date +%Y-%m-%d)

# Download files
ftp 192.168.1.24
ftp> binary
ftp> mget sensor_data_*.csv
ftp> quit
```

## ✅ Verification

```bash
# Check downloaded files
ls -la sensor_data_*.csv

# View file content
head -5 sensor_data_20260103_1227.csv

# Count lines
wc -l sensor_data_20260103_1227.csv
```

## 🛠️ Troubleshooting

| Issue | Solution |
|-------|----------|
| Can't connect | Check IP: `ping 192.168.1.24` |
| Login fails | Verify credentials: esp32/esp32 |
| File incomplete | Use binary mode: `ftp> binary` |
| Permission denied | Check file exists: `ftp> ls filename` |

## 📊 ESP32 Details

- **IP**: Check Serial Monitor during ESP32 startup
- **Port**: 21 (FTP control), 50009 (data)
- **Timeout**: 5 minutes
- **Format**: CSV files with sensor data
- **Location**: Root directory of SD card

## 🎯 Pro Tips

1. **Always use `binary` mode** for data files
2. **Use `prompt off`** to avoid download confirmation prompts
3. **Download to specific directory** to stay organized
4. **Use wildcards** for batch downloads: `*.csv`
5. **Check ESP32 IP** in Serial Monitor
6. **Verify downloads** with `head` and `wc` commands
7. **Use file patterns** (`*.csv`) instead of `*` to avoid directories