#ifndef SERIAL_HANDLER_H
#define SERIAL_HANDLER_H

#include <Arduino.h>
#include "sensor_data.h"
#include "data_processor.h"

/**
 * @brief Serial communication and command handler
 * @details Manages serial input/output and user commands
 */
class SerialHandler {
private:
    DataProcessor* dataProcessor;
    sensor_data_t* receivedData;
    bool* dataReceived;
    unsigned long* lastDataTime;
    
    void showStatus() const;
    void showHelp() const;
    void showTestData();
    
public:
    SerialHandler(DataProcessor* processor,
                  sensor_data_t* data, bool* received, unsigned long* lastTime);
    
    /**
     * @brief Process incoming serial commands
     * @return true if a command was processed
     */
    bool processCommands();
    
    /**
     * @brief Show welcome message and initialization status
     */
    void showWelcome() const;
    
    /**
     * @brief Check for data timeout and show warning if needed
     */
    void checkDataTimeout();
};

#endif