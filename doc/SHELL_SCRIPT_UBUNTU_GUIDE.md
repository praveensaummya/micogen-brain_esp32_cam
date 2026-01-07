# Shell Scripts (.sh) on Ubuntu - Complete Guide

## ✅ Yes, .sh Scripts Work on Ubuntu!

Shell scripts (.sh) are **native to Ubuntu and all Linux distributions**. Ubuntu was built around shell scripting, so .sh scripts work seamlessly.

## 🚀 How to Use .sh Scripts

### 1. Make Script Executable
```bash
chmod +x script_name.sh
```

### 2. Run the Script
```bash
# Method 1: Direct execution
./script_name.sh

# Method 2: Explicit shell
bash script_name.sh
sh script_name.sh

# Method 3: Full path
/home/username/path/to/script_name.sh
```

## 📋 Your ESP32 Download Script

### Run the Script I Created:
```bash
# Navigate to the script location
cd /home/rouger/Documents/PlatformIO/Projects/brain_esp32_cam

# Make sure it's executable (already done)
chmod +x download_esp32_data.sh

# Run the script
./download_esp32_data.sh
```

### What the Script Does:
- ✅ Creates organized download folder by date
- ✅ Tests connection to ESP32
- ✅ Downloads all sensor data files
- ✅ Shows download progress and results
- ✅ Previews file content

## 🔧 Common Shell Script Commands

| Command | Purpose | Example |
|---------|---------|---------|
| `chmod +x` | Make executable | `chmod +x script.sh` |
| `./script.sh` | Run script | `./download_esp32_data.sh` |
| `bash script.sh` | Run with bash | `bash script.sh` |
| `ls -la script.sh` | Check permissions | `ls -la download_esp32_data.sh` |

## 📊 Script Permissions

### Check Current Permissions:
```bash
ls -la download_esp32_data.sh
```

### Expected Output:
```
-rwxr-xr-x 1 rouger rouger 2048 Jan  3 07:20 download_esp32_data.sh
```

### Permission Breakdown:
- **`-rwxr-xr-x`**: 
  - `-`: Regular file
  - `rwx`: Owner can Read, Write, Execute
  - `r-x`: Group can Read, Execute (no Write)
  - `r-x`: Others can Read, Execute (no Write)

## 🎯 Quick Test

### Test if Scripts Work:
```bash
# Create a simple test script
echo 'echo "Shell scripts work on Ubuntu!"' > test.sh
chmod +x test.sh
./test.sh
```

### Expected Output:
```
Shell scripts work on Ubuntu!
```

## 🛠️ Troubleshooting

### Problem: "Permission denied"
```bash
# Solution: Make executable
chmod +x script_name.sh
```

### Problem: "Command not found"
```bash
# Solution: Add to PATH or use full path
./script_name.sh
# or
bash script_name.sh
```

### Problem: Script doesn't run
```bash
# Check if file exists
ls -la script_name.sh

# Check if it's executable
test -x script_name.sh && echo "Executable" || echo "Not executable"
```

## 📁 Script Locations

### Common Locations for Scripts:
- **`~/Scripts/`** - User scripts folder
- **`/usr/local/bin/`** - System-wide scripts
- **Current directory** - Where you run the script from
- **`/opt/`** - Optional application scripts

### Add Script to PATH (Optional):
```bash
# Copy script to bin folder
sudo cp script_name.sh /usr/local/bin/
sudo chmod +x /usr/local/bin/script_name.sh

# Now you can run from anywhere
script_name.sh
```

## 🔄 Advanced Usage

### Run Script with Arguments:
```bash
./script.sh arg1 arg2 arg3
```

### Run Script in Background:
```bash
./script.sh &
```

### Run Script with Output Redirect:
```bash
./script.sh > output.log 2>&1
```

### Run Script with Timeout:
```bash
timeout 30 ./script.sh
```

## 📝 Your ESP32 Script Features

The `download_esp32_data.sh` script includes:

1. **Connection Testing** - Checks if ESP32 is reachable
2. **Automatic Folder Creation** - Creates date-based folders
3. **Progress Feedback** - Shows download progress
4. **Error Handling** - Provides helpful error messages
5. **File Verification** - Lists downloaded files
6. **Content Preview** - Shows sample of downloaded data

## ✅ Benefits of Using Scripts

- **Automation** - No need to remember commands
- **Consistency** - Same process every time
- **Error Handling** - Scripts can handle problems gracefully
- **Reusability** - Run the same process multiple times
- **Organization** - Scripts keep your workflow structured

## 🎯 Next Steps

1. **Test the script:**
   ```bash
   cd /home/rouger/Documents/PlatformIO/Projects/brain_esp32_cam
   ./download_esp32_data.sh
   ```

2. **Customize if needed:**
   - Edit the script to match your preferences
   - Change download locations
   - Add more features

3. **Create more scripts:**
   - Backup scripts
   - Data processing scripts
   - System maintenance scripts

## 📋 Summary

- ✅ **.sh scripts work perfectly on Ubuntu**
- ✅ **Native to Linux systems**
- ✅ **Easy to create and use**
- ✅ **Great for automation**
- ✅ **Your ESP32 download script is ready to use**

Shell scripts are one of Ubuntu's strongest features - they make complex tasks simple and repeatable!