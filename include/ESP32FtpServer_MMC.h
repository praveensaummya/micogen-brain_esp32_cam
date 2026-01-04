/*
 *  FTP SERVER FOR ESP32 - Enhanced for SD_MMC compatibility
 *  Based on ESP32-FTP-AP-SRV by David Paiva, modified for SD_MMC support
 * 
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 * 
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 * 
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef ESP32_FTP_SERVER_MMC_H
#define ESP32_FTP_SERVER_MMC_H

#include "ftp_server_config.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <SD_MMC.h>
#include <FS.h>

class FtpServer
{
public:
  FtpServer();
  void begin(String uname, String pword);
  int handleFTP();
  void stop();
  bool isConnected();
  String getStatus();

private:
  void iniVariables();
  void clientConnected();
  void disconnectClient();
  boolean userIdentity();
  boolean userPassword();
  boolean processCommand();
  boolean dataConnect();
  boolean doRetrieve();
  boolean doStore();
  void closeTransfer();
  void abortTransfer();
  boolean makePath(char * fullname);
  boolean makePath(char * fullName, char * param);
  uint8_t getDateTime(uint16_t * pyear, uint8_t * pmonth, uint8_t * pday,
                      uint8_t * phour, uint8_t * pminute, uint8_t * second);
  char * makeDateTimeStr(char * tstr, uint16_t date, uint16_t time);
  int8_t readChar();
  void logFTPEvent(const String& message);
  String sanitizeFilename(const String& filename);

  IPAddress dataIp;
  WiFiClient client;
  WiFiClient data;
  
  File file;
  
  boolean dataPassiveConn;
  uint16_t dataPort;
  char buf[FTP_BUF_SIZE];
  char cmdLine[FTP_CMD_SIZE];
  char cwdName[FTP_CWD_SIZE];
  char command[5];
  boolean rnfrCmd;
  char * parameters;
  uint16_t iCL;
  int8_t cmdStatus;
  int8_t transferStatus;
  uint32_t millisTimeOut;
  uint32_t millisDelay;
  uint32_t millisEndConnection;
  uint32_t millisBeginTrans;
  uint32_t bytesTransfered;
  String _FTP_USER;
  String _FTP_PASS;
  
  // Additional status tracking
  uint32_t totalConnections;
  uint32_t totalTransfers;
  uint32_t totalBytesTransferred;
  bool serverInitialized;
};

#endif // ESP32_FTP_SERVER_MMC_H