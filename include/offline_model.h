#pragma once
#include <Arduino.h>

// v1 "TinyML-style" heuristic offline model (placeholder until trained).
// Returns a relay bitmask and a fan speed for the given conditions.
struct OfflineDecision {
    uint8_t relayMask;
    uint8_t fanSpeed;
};

inline OfflineDecision offlineModelPredict(float tempC, float humidity, float soilPct) {
    OfflineDecision d{0, 10};
    if (tempC > 29.0f || humidity > 85.0f) {
        d.relayMask |= (1 << 0); // fan/exhaust relay
        d.fanSpeed = 60;
    }
    if (soilPct < 40.0f) {
        d.relayMask |= (1 << 1); // humidifier/mist relay
    }
    return d;
}
