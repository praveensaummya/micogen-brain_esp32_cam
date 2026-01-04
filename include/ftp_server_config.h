#ifndef FTP_SERVER_CONFIG_H
#define FTP_SERVER_CONFIG_H

#include <Arduino.h>

// FTP Server Configuration
#define FTP_SERVER_ENABLED true
#define FTP_CTRL_PORT 21
#define FTP_DATA_PORT_PASV 50009
#define FTP_TIME_OUT 5  // 5 minutes timeout
#define FTP_CMD_SIZE 255 + 8
#define FTP_CWD_SIZE 255 + 8
#define FTP_FIL_SIZE 255
#define FTP_BUF_SIZE 8192

// FTP Authentication Credentials
#define FTP_USERNAME "esp32"
#define FTP_PASSWORD "esp32"

// FTP Server Status
#define FTP_SERVER_VERSION "ESP32-FTP-v1.0-Enhanced"

// Debug settings
#define FTP_DEBUG true
#define FTP_VERBOSE_LOGGING true

// Encoding and Character Support
#define FTP_UTF8_SUPPORT true

#endif // FTP_SERVER_CONFIG_H