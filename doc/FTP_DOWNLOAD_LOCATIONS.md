# FTP Download Locations Guide

## 📁 Where Do FTP Downloads Go?

### Default Download Location
By default, **FTP downloads go to your current working directory** on your computer.

#### Check Your Current Directory:
```bash
pwd
```
This shows where you are currently located.

#### Check What Files Were Downloaded:
```bash
ls -la
```
This lists all files in your current directory.

## 🎯 How to Control Download Location

### Method 1: Change Directory Before FTP (Recommended)

#### Step 1: Create and Navigate to Download Folder
```bash
# Create a dedicated folder for ESP32 data
mkdir -p ~/Downloads/esp32_data
cd ~/Downloads/esp32_data

# Now start FTP from this directory
ftp 192.168.1.24
```

#### Step 2: Download Files
```ftp
ftp> binary
ftp> prompt off
ftp> mget sensor_data_*.csv
ftp> quit
```

#### Result:
- All downloaded files will be in: `/home/yourusername/Downloads/esp32_data/`
- Check with: `ls -la`

### Method 2: Download to Specific Location During FTP

#### Use `lcd` Command (Local Change Directory):
```ftp
# After connecting to FTP
ftp> lcd /path/to/your/desired/folder
ftp> binary
ftp> prompt off
ftp> mget sensor_data_*.csv
```

### Method 3: Organize by Date

```bash
# Create date-based folder
mkdir -p ~/Downloads/esp32_data/$(date +%Y-%m-%d)
cd ~/Downloads/esp32_data/$(date +%Y-%m-%d)

# Download files
ftp 192.168.1.24
ftp> binary
ftp> prompt off
ftp> mget sensor_data_*.csv
ftp> quit
```

## 📊 Common Download Locations

### Desktop
```bash
cd ~/Desktop
ftp 192.168.1.24
# Files download to Desktop
```

### Downloads Folder
```bash
cd ~/Downloads
ftp 192.168.1.24
# Files download to Downloads folder
```

### Documents
```bash
cd ~/Documents/esp32_data
ftp 192.168.1.24
# Files download to Documents/esp32_data/
```

### Current Directory (Whatever You're In)
```bash
# Wherever you run this command from
pwd  # Shows your current location
ftp 192.168.1.24
# Files download to this location
```

## 🔍 Verify Download Location

### Check Where You Are:
```bash
pwd
```

### List Downloaded Files:
```bash
ls -la sensor_data_*.csv
ls -la se_data_*.csv
```

### Check File Details:
```bash
ls -lh sensor_data_*.csv
```

## 📁 Recommended Folder Structure

```
~/Downloads/
├── esp32_data/
│   ├── 2026-01-03/
│   │   ├── sensor_data_20260103_1227.csv
│   │   ├── se_data_20260103_1227.csv
│   │   └── ...
│   ├── 2026-01-02/
│   │   ├── sensor_data_20260102_1417.csv
│   │   └── ...
│   └── latest/
│       ├── sensor_data_latest.csv
│       └── se_data_latest.csv
```

### Script for Organized Downloads:
```bash
#!/bin/bash
# create_download_folder.sh

DATE=$(date +%Y-%m-%d)
FOLDER="~/Downloads/esp32_data/$DATE"
mkdir -p "$FOLDER"
cd "$FOLDER"

echo "Downloading ESP32 data to: $(pwd)"
ftp 192.168.1.24 << EOF
binary
prompt off
mget sensor_data_*.csv
mget se_data_*.csv
quit
EOF

echo "Download complete! Files saved to: $(pwd)"
ls -la
```

## 🗂️ Quick Commands Reference

| Task | Command |
|------|---------|
| Check current location | `pwd` |
| List downloaded files | `ls -la *.csv` |
| Change to Downloads | `cd ~/Downloads` |
| Create ESP32 folder | `mkdir -p ~/Downloads/esp32_data` |
| Check file sizes | `ls -lh *.csv` |
| View file content | `head -5 filename.csv` |

## 🎯 Pro Tips

1. **Always check your current directory** before starting FTP
2. **Create organized folder structure** with dates
3. **Use meaningful names** for your download folders
4. **Verify downloads** by listing files after FTP
5. **Keep backups** of important data files

## 📋 Complete Workflow Example

```bash
# Step 1: Create organized folder
mkdir -p ~/Downloads/esp32_data/$(date +%Y-%m-%d)
cd ~/Downloads/esp32_data/$(date +%Y-%m-%d)

# Step 2: Verify location
echo "Downloading to: $(pwd)"

# Step 3: Download from ESP32
ftp 192.168.1.24 << EOF
binary
prompt off
mget sensor_data_*.csv
mget se_data_*.csv
quit
EOF

# Step 4: Verify download
echo "Downloaded files:"
ls -la *.csv

# Step 5: Quick preview
echo "First file preview:"
head -3 *.csv | head -10
```

This way, your ESP32 data will always be organized and easy to find!