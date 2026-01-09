#include <Arduino.h>
#include "espnow_relay.h"
#include "relay_command.h"

// Relay configuration
// GPIO pins for ESP8266 (NodeMCU)
// D1 = GPIO5, D2 = GPIO4, D3 = GPIO0, D4 = GPIO2, D5 = GPIO14, D6 = GPIO12, D7 = GPIO13, D8 = GPIO15
constexpr int RELAY_PINS[MAX_RELAYS] = {
    5,   // Relay 0 - D1
    4,   // Relay 1 - D2
    0,   // Relay 2 - D3
    2,   // Relay 3 - D4
    14,  // Relay 4 - D5
    12,  // Relay 5 - D6
    13,  // Relay 6 - D7
    15   // Relay 7 - D8
};

// Relay states
bool relayStates[MAX_RELAYS] = {false};
unsigned long relayEndTimes[MAX_RELAYS] = {0};

// ESP-NOW Relay handler
ESPNowRelayHandler espNowRelayHandler;

/**
 * @brief Set relay state
 * @param relayIndex Relay index (0-7)
 * @param state true = ON, false = OFF
 */
void setRelayState(uint8_t relayIndex, bool state) {
    if (relayIndex >= MAX_RELAYS) {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
        return;
    }
    
    digitalWrite(RELAY_PINS[relayIndex], state ? LOW : HIGH);  // Relays are active LOW
    relayStates[relayIndex] = state;
    Serial.printf("Relay %u: %s\n", relayIndex, state ? "ON" : "OFF");
}

/**
 * @brief Handle relay command callback from ESP-NOW
 * @param relayIndex Relay index (0-7 or 255 for all)
 * @param durationMs Duration in milliseconds (0 = turn off)
 * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
 */
void handleRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    Serial.printf("Relay command: index=%u, duration=%ums, cmd=%u\n", 
                 relayIndex, durationMs, command);
    
    if (relayIndex == RELAY_INDEX_ALL) {
        // Control all relays
        for (int i = 0; i < MAX_RELAYS; i++) {
            relayIndex = i;
            // Fall through to individual handling
            switch (command) {
                case CMD_OFF:
                    setRelayState(relayIndex, false);
                    relayEndTimes[relayIndex] = 0;
                    break;
                case CMD_ON:
                    setRelayState(relayIndex, true);
                    relayEndTimes[relayIndex] = 0;  // No timeout
                    break;
                case CMD_PULSE:
                    if (durationMs > 0) {
                        setRelayState(relayIndex, true);
                        relayEndTimes[relayIndex] = millis() + durationMs;
                    }
                    break;
            }
        }
    } else {
        // Control single relay
        switch (command) {
            case CMD_OFF:
                setRelayState(relayIndex, false);
                relayEndTimes[relayIndex] = 0;
                break;
            case CMD_ON:
                setRelayState(relayIndex, true);
                relayEndTimes[relayIndex] = 0;  // No timeout
                break;
            case CMD_PULSE:
                if (durationMs > 0) {
                    setRelayState(relayIndex, true);
                    relayEndTimes[relayIndex] = millis() + durationMs;
                    Serial.printf("Pulse relay %u for %u ms\n", relayIndex, durationMs);
                } else {
                    setRelayState(relayIndex, false);
                }
                break;
        }
    }
}

/**
 * @brief Initialize relay pins
 */
void initializeRelays() {
    for (int i = 0; i < MAX_RELAYS; i++) {
        pinMode(RELAY_PINS[i], OUTPUT);
        digitalWrite(RELAY_PINS[i], HIGH);  // Start with all relays OFF (active LOW)
        relayStates[i] = false;
    }
    Serial.println("Relays initialized");
}

/**
 * @brief Check relay timers for pulse commands
 */
void checkRelayTimers() {
    unsigned long currentTime = millis();
    
    for (int i = 0; i < MAX_RELAYS; i++) {
        if (relayEndTimes[i] > 0 && currentTime >= relayEndTimes[i]) {
            // Timer expired, turn off relay
            setRelayState(i, false);
            relayEndTimes[i] = 0;
            Serial.printf("Relay %u pulse complete\n", i);
        }
    }
}

void setup() {
    // Initialize Serial
    Serial.begin(115200);
    Serial.println("\n=== ESP8266 Suvo Relay Controller ===");
    
    // Initialize relay pins
    initializeRelays();
    
    // Initialize ESP-NOW relay handler
    Serial.println("Initializing ESP-NOW...");
    if (!espNowRelayHandler.initialize()) {
        Serial.println("ESP-NOW initialization failed!");
    } else {
        Serial.println("ESP-NOW initialized successfully");
        
        // Set the relay command callback
        espNowRelayHandler.setCallback(handleRelayCommand);
        
        // Print status
        espNowRelayHandler.printStatus();
    }
    
    Serial.println("=== Setup Complete ===");
}

void loop() {
    // Check relay timers for pulse commands
    checkRelayTimers();
    
    // Small delay to prevent excessive CPU usage
    delay(10);
}
