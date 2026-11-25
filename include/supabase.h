#pragma once

#include <Arduino.h>
#include <vector>
#include "sensor_data.h"

class SupabaseClient {
public:
    void begin();
    void maintain();
    void enqueue(const sensor_data_t& data);
    bool flushNow();
    void onActuatorConnected();

private:
    struct QueuedRow {
        sensor_data_t data;
    };

    struct CachedSchedule {
        bool valid = false;
        bool enabled = false;
        int onMin = 0;
        int offMin = 0;
        int fanIdx = 0;
        int speed = 0;
        int startTime = -1;
        int endTime = -1;
    };

    std::vector<QueuedRow> _queue;
    unsigned long _lastPush = 0;
    unsigned long _lastPoll = 0;
    CachedSchedule _sched[8];
    int _lastRelayState = -1;
    int _lastFanSpeed = -1;

    bool pushBatch();
    bool pollRelaySchedules();
    bool pollDeviceState();
    static String isoUtcFromEpoch(unsigned long epochSeconds);
};

// Log a received command/schedule to SD card (+ NVS) with a timestamp.
void logReceivedCommand(const String& source, const String& payload);
