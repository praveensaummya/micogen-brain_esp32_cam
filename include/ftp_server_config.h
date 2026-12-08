#ifndef FTP_SERVER_CONFIG_H
#define FTP_SERVER_CONFIG_H

#include <Arduino.h>

// FTP Server Configuration
// Classic FTP is unencrypted. Keep it disabled unless testing on a
// trusted, isolated LAN. Enable explicitly with a local build flag.
#ifndef FTP_SERVER_ENABLED
#define FTP_SERVER_ENABLED 0
#endif

#if FTP_SERVER_ENABLED
#include "secrets.h"
#ifndef FTP_USERNAME
#error "FTP_SERVER_ENABLED requires FTP_USERNAME in ignored include/secrets.h"
#endif
#ifndef FTP_PASSWORD
#error "FTP_SERVER_ENABLED requires FTP_PASSWORD in ignored include/secrets.h"
#endif
#endif
#define FTP_CTRL_PORT 21
#define FTP_DATA_PORT_PASV 50009
#define FTP_TIME_OUT 5  // 5 minutes timeout
#define FTP_CMD_SIZE 255 + 8
#define FTP_CWD_SIZE 255 + 8
#define FTP_FIL_SIZE 255
#define FTP_BUF_SIZE 8192

// FTP credentials are supplied only by ignored include/secrets.h.

// FTP Server Status
#define FTP_SERVER_VERSION "ESP32-FTP-v1.0-Enhanced"

// Debug settings
#define FTP_DEBUG true
#define FTP_VERBOSE_LOGGING true

// Encoding and Character Support
#define FTP_UTF8_SUPPORT true

#endif // FTP_SERVER_CONFIG_H