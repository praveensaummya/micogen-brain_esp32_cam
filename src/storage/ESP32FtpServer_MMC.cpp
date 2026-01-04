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

#include "ESP32FtpServer_MMC.h"

WiFiServer ftpServer(FTP_CTRL_PORT);
WiFiServer dataServer(FTP_DATA_PORT_PASV);

FtpServer::FtpServer()
{
  serverInitialized = false;
  totalConnections = 0;
  totalTransfers = 0;
  totalBytesTransferred = 0;
}

void FtpServer::begin(String uname, String pword)
{
  _FTP_USER = uname;
  _FTP_PASS = pword;

  // Check if SD_MMC is available (assuming it's already initialized by main system)
  uint8_t cardType = SD_MMC.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("❌ FTP Server: No SD card found");
    return;
  }

  Serial.print("📁 FTP Server: SD Card Type: ");
  if (cardType == CARD_MMC) {
    Serial.println("MMC");
  } else if (cardType == CARD_SD) {
    Serial.println("SDSC");
  } else if (cardType == CARD_SDHC) {
    Serial.println("SDHC");
  } else {
    Serial.println("UNKNOWN");
  }

  // Initialize FTP servers
  ftpServer.begin();
  delay(10);
  dataServer.begin();
  delay(10);
  
  millisTimeOut = (uint32_t)FTP_TIME_OUT * 60 * 1000;
  millisDelay = 0;
  cmdStatus = 0;
  iniVariables();
  
  serverInitialized = true;
  
  Serial.println("✅ FTP Server initialized successfully!");
  Serial.println("🌐 FTP Server listening on port: " + String(FTP_CTRL_PORT));
  Serial.println("📡 Data port (passive): " + String(FTP_DATA_PORT_PASV));
  Serial.println("🔑 Username: " + _FTP_USER);
  Serial.println("⏱️ Timeout: " + String(FTP_TIME_OUT) + " minutes");
}

void FtpServer::iniVariables()
{
  dataPort = FTP_DATA_PORT_PASV;
  dataPassiveConn = true;
  strcpy(cwdName, "/");
  rnfrCmd = false;
  transferStatus = 0;
}

int FtpServer::handleFTP()
{
  if (!serverInitialized) {
    return 0;
  }
  
  if ((int32_t)(millisDelay - millis()) > 0)
    return 0;

  if (ftpServer.hasClient()) {
    client.stop();
    client = ftpServer.available();
  }
  
  if (cmdStatus == 0)
  {
    if (client.connected())
      disconnectClient();
    cmdStatus = 1;
  }
  else if (cmdStatus == 1) // Ftp server waiting for connection
  {
    abortTransfer();
    iniVariables();
    if (FTP_DEBUG) {
      Serial.println("🔌 FTP server waiting for connection on port " + String(FTP_CTRL_PORT));
    }
    cmdStatus = 2;
  }
  else if (cmdStatus == 2) // Ftp server idle
  {
    if (client.connected()) // A client connected
    {
      clientConnected();
      totalConnections++;
      millisEndConnection = millis() + 10 * 1000; // wait client id during 10 s.
      cmdStatus = 3;
    }
  }
  else if (readChar() > 0) // got response
  {
    if (cmdStatus == 3) // Ftp server waiting for user identity
      if (userIdentity())
        cmdStatus = 4;
      else
        cmdStatus = 0;
    else if (cmdStatus == 4) // Ftp server waiting for user registration
      if (userPassword())
      {
        cmdStatus = 5;
        millisEndConnection = millis() + millisTimeOut;
      }
      else
        cmdStatus = 0;
    else if (cmdStatus == 5) // Ftp server waiting for user command
    {
      if (!processCommand())
        cmdStatus = 0;
      else
        millisEndConnection = millis() + millisTimeOut;
    }
  }
  else if (!client.connected() || !client)
  {
    cmdStatus = 1;
    if (FTP_DEBUG) {
      Serial.println("👋 FTP client disconnected");
    }
  }

  if (transferStatus == 1) // Retrieve data
  {
    if (!doRetrieve())
      transferStatus = 0;
  }
  else if (transferStatus == 2) // Store data
  {
    if (!doStore())
      transferStatus = 0;
  }
  else if (cmdStatus > 2 && !((int32_t)(millisEndConnection - millis()) > 0))
  {
    client.println("530 Timeout");
    millisDelay = millis() + 200; // delay of 200 ms
    cmdStatus = 0;
  }

  return transferStatus != 0 || cmdStatus != 0;
}

void FtpServer::clientConnected()
{
  if (FTP_DEBUG) {
    Serial.println("🔗 FTP Client connected!");
  }
  client.println("220--- Welcome to ESP32 FTP Server ---");
  client.println("220--- Enhanced for SD_MMC Support ---");
  #if FTP_UTF8_SUPPORT
  client.println("220--- UTF-8 Filename Support Enabled ---");
  #endif
  client.println("220 -- Version " + String(FTP_SERVER_VERSION) + " --");
  iCL = 0;
}

void FtpServer::disconnectClient()
{
  if (FTP_DEBUG) {
    Serial.println("👋 Disconnecting FTP client");
  }
  abortTransfer();
  client.println("221 Goodbye");
  client.stop();
}

boolean FtpServer::userIdentity()
{
  if (strcmp(command, "USER"))
    client.println("500 Syntax error");
  if (strcmp(parameters, _FTP_USER.c_str()))
    client.println("530 User not found");
  else
  {
    client.println("331 OK. Password required");
    strcpy(cwdName, "/");
    return true;
  }
  millisDelay = millis() + 100;
  return false;
}

boolean FtpServer::userPassword()
{
  if (strcmp(command, "PASS"))
    client.println("500 Syntax error");
  else if (strcmp(parameters, _FTP_PASS.c_str()))
    client.println("530 Authentication failed");
  else
  {
    if (FTP_DEBUG) {
      Serial.println("✅ FTP Authentication successful");
    }
    client.println("230 OK.");
    return true;
  }
  millisDelay = millis() + 100;
  return false;
}

boolean FtpServer::processCommand()
{
  // Access Control Commands
  if (!strcmp(command, "CDUP"))
  {
    client.println("250 Ok. Current directory is \"" + String(cwdName) + "\"");
  }
  else if (!strcmp(command, "CWD"))
  {
    if (strcmp(parameters, ".") == 0)
      client.println("257 \"" + String(cwdName) + "\" is your current directory");
    else
    {
      String dir;
      if (parameters[0] == '/')
      {
        dir = parameters;
      }
      else if (!strcmp(cwdName, "/"))
      {
        dir = String("/") + parameters;
      }
      else
      {
        dir = String(cwdName) + "/" + parameters;
      }

      if (SD_MMC.exists(dir))
      {
        strcpy(cwdName, dir.c_str());
        client.println("250 CWD Ok. Current directory is \"" + String(dir) + "\"");
        if (FTP_VERBOSE_LOGGING) {
          Serial.println("📁 FTP CWD: " + String(dir));
        }
      }
      else
      {
        client.println("550 Directory or file does not exist \"" + String(parameters) + "\"");
        Serial.println("❌ FTP CWD failed: " + String(parameters) + " not found");
      }
    }
  }
  else if (!strcmp(command, "PWD"))
    client.println("257 \"" + String(cwdName) + "\" is your current directory");
  else if (!strcmp(command, "QUIT"))
  {
    disconnectClient();
    return false;
  }
  // Transfer Parameter Commands
  else if (!strcmp(command, "MODE"))
  {
    if (!strcmp(parameters, "S"))
      client.println("200 S Ok");
    else
      client.println("504 Only S(tream) is supported");
  }
  else if (!strcmp(command, "PASV"))
  {
    if (data.connected()) data.stop();
    dataIp = WiFi.localIP();
    dataPort = FTP_DATA_PORT_PASV;
    client.println("227 Entering Passive Mode (" + String(dataIp[0]) + "," + String(dataIp[1]) + "," + String(dataIp[2]) + "," + String(dataIp[3]) + "," + String(dataPort >> 8) + "," + String(dataPort & 255) + ").");
    dataPassiveConn = true;
    if (FTP_DEBUG) {
      Serial.println("🔄 FTP PASV mode enabled on port " + String(dataPort));
    }
  }
  else if (!strcmp(command, "PORT"))
  {
    if (data) data.stop();
    dataIp[0] = atoi(parameters);
    char * p = strchr(parameters, ',');
    for (uint8_t i = 1; i < 4; i++)
    {
      dataIp[i] = atoi(++p);
      p = strchr(p, ',');
    }
    dataPort = 256 * atoi(++p);
    p = strchr(p, ',');
    dataPort += atoi(++p);
    if (p == NULL)
      client.println("501 Can't interpret parameters");
    else
    {
      client.println("200 PORT command successful");
      dataPassiveConn = false;
    }
  }
  else if (!strcmp(command, "STRU"))
  {
    if (!strcmp(parameters, "F"))
      client.println("200 F Ok");
    else
      client.println("504 Only F(ile) is supported");
  }
  else if (!strcmp(command, "TYPE"))
  {
    if (!strcmp(parameters, "A"))
      client.println("200 TYPE is now ASCII");
    else if (!strcmp(parameters, "I"))
      client.println("200 TYPE is now 8-bit binary");
    else
      client.println("504 Unknown TYPE");
  }
  // FTP Service Commands
  else if (!strcmp(command, "ABOR"))
  {
    abortTransfer();
    client.println("226 Data connection closed");
  }
  else if (!strcmp(command, "DELE"))
  {
    char path[FTP_CWD_SIZE];
    if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(path))
    {
      if (FTP_VERBOSE_LOGGING) {
        Serial.println("🗑️ FTP DELE: Attempting to delete '" + String(path) + "'");
      }
      
      if (!SD_MMC.exists(path))
        client.println("550 File " + String(parameters) + " not found");
      else
      {
        if (SD_MMC.remove(path))
        {
          client.println("250 Deleted " + String(parameters));
          if (FTP_VERBOSE_LOGGING) {
            Serial.println("🗑️ FTP DELE: Successfully deleted '" + String(path) + "'");
          }
        }
        else
        {
          client.println("450 Can't delete " + String(parameters));
          if (FTP_VERBOSE_LOGGING) {
            Serial.println("❌ FTP DELE: Failed to delete '" + String(path) + "'");
          }
        }
      }
    }
  }
  else if (!strcmp(command, "LIST"))
  {
    if (!dataConnect())
      client.println("425 No data connection");
    else
    {
      client.println("150 Accepted data connection");
      uint16_t nm = 0;
      File dir = SD_MMC.open(cwdName);
      if ((!dir) || (!dir.isDirectory()))
        client.println("550 Can't open directory " + String(cwdName));
      else
      {
        // Small delay to ensure data connection is stable for FileZilla
        delay(50);
        
        File file = dir.openNextFile();
        while (file)
        {
          String fn, fs;
          fn = file.name();
          
          // Clean and sanitize filename for UTF-8 compatibility
          fn = sanitizeFilename(fn);
          
          // Simple filename cleaning - only remove leading slash for root
          if (fn.startsWith("/")) {
            fn = fn.substring(1);
          }
          
          // Skip empty filenames and dot files (.) and (..)
          if (fn.length() == 0 || fn == "." || fn == "..") {
            file = dir.openNextFile();
            continue;
          }
          
          fs = String(file.size());
          
          // Send directory listing with proper encoding
          String listingLine;
          if (file.isDirectory()) {
            listingLine = "01-01-2000  00:00AM <DIR> " + fn;
          } else {
            listingLine = "01-01-2000  00:00AM " + fs + " " + fn;
          }
          
          data.println(listingLine);
          nm++;
          file = dir.openNextFile();
        }
        
        // Ensure all data is flushed before sending completion
        data.flush();
        client.println("226 " + String(nm) + " matches total");
      }
      data.stop();
    }
  }
  else if (!strcmp(command, "MLSD"))
  {
    if (!dataConnect())
    {
      client.println("425 No data connection MLSD");
    }
    else
    {
      client.println("150 Accepted data connection");
      uint16_t nm = 0;
      File dir = SD_MMC.open(cwdName);
      if ((!dir) || (!dir.isDirectory()))
        client.println("550 Can't open directory " + String(cwdName));
      else
      {
        // Small delay to ensure data connection is stable for FileZilla
        delay(50);
        
        File file = dir.openNextFile();
        while (file)
        {
          String fn, fs;
          fn = file.name();
          
          // Clean and sanitize filename for UTF-8 compatibility
          fn = sanitizeFilename(fn);
          
          // Simple filename cleaning - only remove leading slash for root
          if (fn.startsWith("/")) {
            fn = fn.substring(1);
          }
          
          // Skip empty filenames and dot files
          if (fn.length() == 0 || fn == "." || fn == "..") {
            file = dir.openNextFile();
            continue;
          }
          
          fs = String(file.size());
          
          String mlsdLine;
          if (file.isDirectory()) {
            mlsdLine = "Type=dir;Size=" + fs + ";modify=20000101000000; " + fn;
          } else {
            mlsdLine = "Type=file;Size=" + fs + ";modify=20000101000000; " + fn;
          }
          
          data.println(mlsdLine);
          nm++;
          file = dir.openNextFile();
        }
        
        // Ensure all data is flushed before sending completion
        data.flush();
        client.println("226-options: -a -l");
        client.println("226 " + String(nm) + " matches total");
      }
      data.stop();
    }
  }
  else if (!strcmp(command, "NLST"))
  {
    if (!dataConnect())
      client.println("425 No data connection");
    else
    {
      client.println("150 Accepted data connection");
      uint16_t nm = 0;
      File dir = SD_MMC.open(cwdName);
      if (!SD_MMC.exists(cwdName))
        client.println("550 Can't open directory " + String(parameters));
      else
      {
        // Small delay to ensure data connection is stable for FileZilla
        delay(50);
        
        File file = dir.openNextFile();
        while (file)
        {
          String fn = file.name();
          
          // Clean and sanitize filename for UTF-8 compatibility
          fn = sanitizeFilename(fn);
          
          // Remove leading slash if present
          if (fn.startsWith("/")) {
            fn = fn.substring(1);
          }
          
          // Skip empty filenames and dot files
          if (fn.length() > 0 && fn != "." && fn != "..") {
            data.println(fn);
            nm++;
          }
          
          file = dir.openNextFile();
        }
        
        // Ensure all data is flushed before sending completion
        data.flush();
        client.println("226 " + String(nm) + " matches total");
      }
      data.stop();
    }
  }
  else if (!strcmp(command, "NOOP"))
  {
    client.println("200 Zzz...");
  }
  else if (!strcmp(command, "RETR"))
  {
    char path[FTP_CWD_SIZE];
    if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(path))
    {
      file = SD_MMC.open(path, "r");
      if (!file)
        client.println("550 File " + String(parameters) + " not found");
      else if (!dataConnect())
        client.println("425 No data connection");
      else
      {
        // Ensure file position is at the beginning to prevent missing first character
        file.seek(0);
        
        // Debug: Check file state (safe for binary files)
        if (FTP_VERBOSE_LOGGING) {
          Serial.printf("📥 FTP RETR Debug: File size: %d bytes, position after seek: %d\n", 
                        file.size(), file.position());
          
          // Read and display first few characters safely
          char firstBytes[17];
          size_t bytesToRead = min((size_t)16, file.size());
          file.readBytes(firstBytes, bytesToRead);
          
          // Show as hex to avoid encoding issues
          Serial.print("📥 FTP RETR Debug: First bytes (hex): ");
          for (size_t i = 0; i < bytesToRead; i++) {
            Serial.printf("%02X ", (unsigned char)firstBytes[i]);
          }
          Serial.println();
          
          // Show printable characters only
          Serial.print("📥 FTP RETR Debug: First chars (printable): ");
          for (size_t i = 0; i < bytesToRead; i++) {
            if (firstBytes[i] >= 32 && firstBytes[i] <= 126) {
              Serial.print(firstBytes[i]);
            } else {
              Serial.print('.');
            }
          }
          Serial.println();
          
          // Reset position again to be sure
          file.seek(0);
        }
        
        if (FTP_VERBOSE_LOGGING) {
          Serial.println("📥 FTP RETR: " + String(parameters));
        }
        client.println("150-Connected to port " + String(dataPort));
        client.println("150 " + String(file.size()) + " bytes to download");
        millisBeginTrans = millis();
        bytesTransfered = 0;
        transferStatus = 1;
        totalTransfers++;
      }
    }
  }
  else if (!strcmp(command, "STOR"))
  {
    char path[FTP_CWD_SIZE];
    if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(path))
    {
      file = SD_MMC.open(path, "w");
      if (!file)
        client.println("451 Can't open/create " + String(parameters));
      else if (!dataConnect())
      {
        client.println("425 No data connection");
        file.close();
      }
      else
      {
        if (FTP_VERBOSE_LOGGING) {
          Serial.println("📤 FTP STOR: " + String(parameters));
        }
        client.println("150 Connected to port " + String(dataPort));
        millisBeginTrans = millis();
        bytesTransfered = 0;
        transferStatus = 2;
        totalTransfers++;
      }
    }
  }
  else if (!strcmp(command, "MKD"))
  {
    String dir;
    
    // Check if the parameter is already an absolute path
    if (parameters[0] == '/')
    {
      // Absolute path - use as-is
      dir = parameters;
    }
    else if (!strcmp(cwdName, "/"))
    {
      // Relative path from root
      dir = String("/") + parameters;
    }
    else
    {
      // Relative path from current directory
      dir = String(cwdName) + "/" + parameters;
    }

    // Remove trailing slash if present
    if (dir.endsWith("/") && dir.length() > 1) {
      dir = dir.substring(0, dir.length() - 1);
    }

    if (FTP_VERBOSE_LOGGING) {
      Serial.println("📁 FTP MKD: Attempting to create '" + dir + "'");
    }
    
    if (SD_MMC.mkdir(dir.c_str()))
    {
      client.println("257 \"" + String(parameters) + "\" - Directory successfully created");
      if (FTP_VERBOSE_LOGGING) {
        Serial.println("📁 FTP MKD: Successfully created '" + dir + "'");
      }
    }
    else
    {
      client.println("502 Can't create \"" + String(parameters) + "\"");
      if (FTP_VERBOSE_LOGGING) {
        Serial.println("❌ FTP MKD: Failed to create '" + dir + "'");
      }
    }
  }
  else if (!strcmp(command, "RMD"))
  {
    String dir;
    
    // Check if the parameter is already an absolute path
    if (parameters[0] == '/')
    {
      // Absolute path - use as-is
      dir = parameters;
    }
    else if (!strcmp(cwdName, "/"))
    {
      // Relative path from root
      dir = String("/") + parameters;
    }
    else
    {
      // Relative path from current directory
      dir = String(cwdName) + "/" + parameters;
    }

    // Remove trailing slash if present
    if (dir.endsWith("/") && dir.length() > 1) {
      dir = dir.substring(0, dir.length() - 1);
    }

    if (FTP_VERBOSE_LOGGING) {
      Serial.println("🗑️ FTP RMD: Attempting to remove '" + dir + "'");
    }
    
    if (SD_MMC.rmdir(dir.c_str()))
    {
      client.println("250 RMD command successful");
      if (FTP_VERBOSE_LOGGING) {
        Serial.println("🗑️ FTP RMD: Successfully removed '" + dir + "'");
      }
    }
    else
    {
      client.println("502 Can't delete \"" + String(parameters) + "\"");
      if (FTP_VERBOSE_LOGGING) {
        Serial.println("❌ FTP RMD: Failed to remove '" + dir + "'");
      }
    }
  }
  else if (!strcmp(command, "RNFR"))
  {
    buf[0] = 0;
    if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(buf))
    {
      if (!SD_MMC.exists(buf))
        client.println("550 File " + String(parameters) + " not found");
      else
      {
        if (FTP_VERBOSE_LOGGING) {
          Serial.println("✏️ FTP RNFR: " + String(buf));
        }
        client.println("350 RNFR accepted - file exists, ready for destination");
        rnfrCmd = true;
      }
    }
  }
  else if (!strcmp(command, "RNTO"))
  {
    char path[FTP_CWD_SIZE];
    if (strlen(buf) == 0 || !rnfrCmd)
      client.println("503 Need RNFR before RNTO");
    else if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(path))
    {
      if (SD_MMC.exists(path))
        client.println("553 " + String(parameters) + " already exists");
      else
      {
        if (SD_MMC.rename(buf, path))
        {
          client.println("250 File successfully renamed or moved");
          if (FTP_VERBOSE_LOGGING) {
            Serial.println("✏️ FTP RNTO: " + String(buf) + " -> " + String(path));
          }
        }
        else
          client.println("451 Rename/move failure");
      }
    }
    rnfrCmd = false;
  }
  // Extensions Commands
  else if (!strcmp(command, "FEAT"))
  {
    client.println("211-Extensions supported:");
    client.println(" MLSD");
    client.println("211 End.");
  }
  else if (!strcmp(command, "MDTM"))
  {
    client.println("550 Unable to retrieve time");
  }
  else if (!strcmp(command, "SIZE"))
  {
    char path[FTP_CWD_SIZE];
    if (strlen(parameters) == 0)
      client.println("501 No file name");
    else if (makePath(path))
    {
      file = SD_MMC.open(path, "r");
      if (!file)
        client.println("450 Can't open " + String(parameters));
      else
      {
        // Ensure file position is at the beginning for accurate size calculation
        file.seek(0);
        client.println("213 " + String(file.size()));
        file.close();
      }
    }
  }
  else if (!strcmp(command, "SITE"))
  {
    client.println("500 Unknown SITE command " + String(parameters));
  }
  else
    client.println("500 Unknown command");

  return true;
}

boolean FtpServer::dataConnect()
{
  unsigned long startTime = millis();
  if (!data.connected())
  {
    while (!dataServer.hasClient() && millis() - startTime < 10000)
    {
      yield();
      // Small delay to prevent excessive CPU usage
      delayMicroseconds(100);
    }
    if (dataServer.hasClient()) {
      data.stop();
      data = dataServer.available();
      
      // Additional setup for better compatibility
      data.setTimeout(1000); // 1 second timeout
      
      if (FTP_DEBUG) {
        Serial.println("📡 FTP data connection established");
      }
      
      // Small delay to ensure connection is stable
      delay(10);
    }
  }
  return data.connected();
}

boolean FtpServer::doRetrieve()
{
  // Clear buffer to prevent any garbage data
  memset(buf, 0, FTP_BUF_SIZE);
  
  int16_t nb = file.readBytes(buf, FTP_BUF_SIZE);
  if (nb > 0)
  {
    if (FTP_VERBOSE_LOGGING) {
      // Safe debugging output that handles encoding issues
      Serial.printf("📥 FTP: Reading %d bytes\n", nb);
      
      // Show first few bytes as hex for debugging (safer for binary data)
      Serial.print("📥 FTP: First 16 bytes (hex): ");
      int maxBytes = (nb < 16) ? nb : 16;
      for (int i = 0; i < maxBytes; i++) {
        Serial.printf("%02X ", (unsigned char)buf[i]);
      }
      Serial.println();
      
      // Show printable characters only (avoid encoding issues)
      Serial.print("📥 FTP: First 16 chars (printable only): ");
      for (int i = 0; i < maxBytes; i++) {
        if (buf[i] >= 32 && buf[i] <= 126) {
          Serial.print(buf[i]);
        } else {
          Serial.print('.');
        }
      }
      Serial.println();
    }
    
    // Ensure data client is connected before writing
    if (data.connected()) {
      size_t written = data.write((uint8_t*)buf, nb);
      if (FTP_VERBOSE_LOGGING) {
        Serial.printf("📥 FTP: Transmitted %d bytes (written %d)\n", nb, written);
      }
      bytesTransfered += nb;
      totalBytesTransferred += nb;
      return true;
    } else {
      Serial.println("❌ FTP: Data connection lost during transfer");
      closeTransfer();
      return false;
    }
  }
  closeTransfer();
  return false;
}

boolean FtpServer::doStore()
{
  if (data.connected())
  {
    int16_t nb = data.readBytes((uint8_t*)buf, FTP_BUF_SIZE);
    if (nb > 0)
    {
      size_t written = file.write((uint8_t*)buf, nb);
      bytesTransfered += nb;
      totalBytesTransferred += nb;
    }
    else
    {
      if (FTP_DEBUG) {
        Serial.print(".");
      }
    }
    return true;
  }
  closeTransfer();
  return false;
}

void FtpServer::closeTransfer()
{
  uint32_t deltaT = (int32_t)(millis() - millisBeginTrans);
  if (deltaT > 0 && bytesTransfered > 0)
  {
    float speed = (float)bytesTransfered / deltaT;
    client.println("226-File successfully transferred");
    client.println("226 " + String(deltaT) + " ms, " + String(speed, 2) + " kbytes/s");
    if (FTP_VERBOSE_LOGGING) {
      Serial.printf("📊 FTP Transfer complete: %u bytes in %u ms (%.2f kbytes/s)\n", 
                    bytesTransfered, deltaT, speed);
    }
  }
  else
    client.println("226 File successfully transferred");
  
  file.close();
  data.stop();
}

void FtpServer::abortTransfer()
{
  if (transferStatus > 0)
  {
    file.close();
    data.stop();
    client.println("426 Transfer aborted");
    if (FTP_DEBUG) {
      Serial.println("⚠️ FTP Transfer aborted!");
    }
  }
  transferStatus = 0;
}

int8_t FtpServer::readChar()
{
  int8_t rc = -1;

  if (client.available())
  {
    char c = client.read();
    if (FTP_DEBUG && c != '\r' && c != '\n') {
      Serial.print(c);
    }
    if (c == '\\')
    {
      c = '/';
    }
    if (c != '\r')
    {
      if (c != '\n')
      {
        if (iCL < FTP_CMD_SIZE)
          cmdLine[iCL++] = c;
        else
          rc = -2; // Line too long
      }
      else
      {
        cmdLine[iCL] = 0;
        command[0] = 0;
        parameters = NULL;
        if (iCL == 0)
          rc = 0;
        else
        {
          rc = iCL;
          parameters = strchr(cmdLine, ' ');
          if (parameters != NULL)
          {
            if (parameters - cmdLine > 4)
            {
              rc = -2;
            }
            else
            {
              strncpy(command, cmdLine, parameters - cmdLine);
              command[parameters - cmdLine] = 0;
              while (*(++parameters) == ' ')
                ;
            }
          }
          else if (strlen(cmdLine) > 4)
            rc = -2;
          else
            strcpy(command, cmdLine);
          iCL = 0;
        }
      }
    }
    if (rc > 0)
    {
      for (uint8_t i = 0; i < strlen(command); i++)
      {
        command[i] = toupper(command[i]);
      }
    }
    if (rc == -2)
    {
      iCL = 0;
      client.println("500 Syntax error");
    }
  }
  return rc;
}

boolean FtpServer::makePath(char * fullName)
{
  return makePath(fullName, parameters);
}

boolean FtpServer::makePath(char * fullName, char * param)
{
  if (param == NULL)
    param = parameters;
    
  if (strcmp(param, "/") == 0 || strlen(param) == 0)
  {
    strcpy(fullName, "/");
    return true;
  }
  
  if (param[0] != '/') 
  {
    strcpy(fullName, cwdName);
    if (fullName[strlen(fullName) - 1] != '/')
      strncat(fullName, "/", FTP_CWD_SIZE);
    strncat(fullName, param, FTP_CWD_SIZE);
  }
  else
    strcpy(fullName, param);
    
  uint16_t strl = strlen(fullName) - 1;
  if (fullName[strl] == '/' && strl > 1)
    fullName[strl] = 0;
    
  if (strlen(fullName) < FTP_CWD_SIZE)
    return true;

  client.println("500 Command line too long");
  return false;
}

uint8_t FtpServer::getDateTime(uint16_t * pyear, uint8_t * pmonth, uint8_t * pday,
                               uint8_t * phour, uint8_t * pminute, uint8_t * psecond)
{
  char dt[15];
  if (strlen(parameters) < 15 || parameters[14] != ' ')
    return 0;
  for (uint8_t i = 0; i < 14; i++)
    if (!isdigit(parameters[i]))
      return 0;

  strncpy(dt, parameters, 14);
  dt[14] = 0;
  *psecond = atoi(dt + 12);
  dt[12] = 0;
  *pminute = atoi(dt + 10);
  dt[10] = 0;
  *phour = atoi(dt + 8);
  dt[8] = 0;
  *pday = atoi(dt + 6);
  dt[6] = 0;
  *pmonth = atoi(dt + 4);
  dt[4] = 0;
  *pyear = atoi(dt);
  return 15;
}

char * FtpServer::makeDateTimeStr(char * tstr, uint16_t date, uint16_t time)
{
  sprintf(tstr, "%04u%02u%02u%02u%02u%02u",
          ((date & 0xFE00) >> 9) + 1980, (date & 0x01E0) >> 5, date & 0x001F,
          (time & 0xF800) >> 11, (time & 0x07E0) >> 5, (time & 0x001F) << 1);
  return tstr;
}

void FtpServer::stop()
{
  if (serverInitialized) {
    disconnectClient();
    ftpServer.stop();
    dataServer.stop();
    serverInitialized = false;
    Serial.println("🛑 FTP Server stopped");
  }
}

bool FtpServer::isConnected()
{
  return client.connected() && serverInitialized;
}

String FtpServer::getStatus()
{
  String status = "=== FTP Server Status ===\n";
  status += "Server: " + String(serverInitialized ? "Running" : "Stopped") + "\n";
  status += "Control Port: " + String(FTP_CTRL_PORT) + "\n";
  status += "Data Port: " + String(FTP_DATA_PORT_PASV) + "\n";
  status += "Client Connected: " + String(client.connected() ? "Yes" : "No") + "\n";
  status += "Total Connections: " + String(totalConnections) + "\n";
  status += "Total Transfers: " + String(totalTransfers) + "\n";
  status += "Total Bytes: " + String(totalBytesTransferred) + "\n";
  status += "Current Dir: " + String(cwdName) + "\n";
  status += "========================";
  return status;
}

void FtpServer::logFTPEvent(const String& message)
{
  if (FTP_VERBOSE_LOGGING) {
    Serial.println("[FTP] " + message);
  }
}

String FtpServer::sanitizeFilename(const String& filename)
{
  String sanitized = filename;
  
  // Remove or replace problematic UTF-8 characters
  for (int i = 0; i < sanitized.length(); i++) {
    char c = sanitized.charAt(i);
    
    // Replace problematic control characters (except tab, newline, carriage return)
    if (c < 32 && c != '\t' && c != '\n' && c != '\r') {
      sanitized.setCharAt(i, '_');
    }
    // Replace characters that can cause encoding issues in filenames
    else if (c == '?' || c == '*' || c == '"' || c == '<' || c == '>' || c == '|' || c == ':') {
      sanitized.setCharAt(i, '_');
    }
    // Replace extended ASCII that might be misinterpreted as UTF-8
    else if (c > 126 && c < 160) {
      sanitized.setCharAt(i, '_');
    }
    #if !FTP_UTF8_SUPPORT
    // Replace non-ASCII characters if UTF-8 support is disabled
    else if (c > 127) {
      sanitized.setCharAt(i, '_');
    }
    #endif
  }
  
  // Trim leading and trailing whitespace
  sanitized.trim();
  
  // Ensure filename is not empty after sanitization
  if (sanitized.length() == 0) {
    sanitized = "unnamed_file";
  }
  
  return sanitized;
}