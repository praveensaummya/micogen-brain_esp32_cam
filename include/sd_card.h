#ifndef SD_CARD_H
#define SD_CARD_H

#include <Arduino.h>
#include "sensor_data.h"

// Function declarations
void initMicroSDCard();
void saveDataToSD(sensor_data_t receivedData);
String getCurrentFileName();
void forceFlushBuffer();
bool isWiFiStatusConnected();
void initWiFiAfterESPNOW();
bool syncWiFiChannelWithESPNOW();
String getAPStatus();
String getSTAStatus();

// New enhanced functions for better data integrity
String getSDCardStatistics();
bool verifySDCardSpace();
String getSDCardInfo();

#endif // SD_CARD_H