#ifndef NODE_STATUS_H
#define NODE_STATUS_H

#include <Arduino.h>

/**
 * @brief Live registry of the other two farm nodes, owned by the brain.
 *
 * Tracks:
 *  - Liveness of the sensor node (mr_farm): LWT on mushroom_farm/sensors/status
 *    ("connected"/"disconnected", retained) + freshness of sensors/data.
 *  - Liveness of the actuator node (swor): presence of its status traffic
 *    (relays/status, fans/status every 10 s, relays/schedule/status).
 *  - Latest known actuator state: 8 relay states, fan targets + RPM, and the
 *    per-relay periodic schedule configs (incl. current phase).
 *
 * Everything here is runtime state only (not persisted) - it reflects what
 * the hub has most recently heard over MQTT. The CSV logger appends these
 * values to every saved row so each reading captures the farm state at the
 * time it was taken.
 */
namespace NodeStatus {

    // Freshness timeouts (ms) before a node is considered offline
    static const unsigned long SENSOR_TIMEOUT_MS = 60000;   // sensor publishes every 20 s
    static const unsigned long ACTUATOR_TIMEOUT_MS = 45000; // fans/status every 10 s

    /** @brief Sensor node marked alive (call on every sensors/data message) */
    void markSensorSeen();

    /**
     * @brief Apply the sensor node's LWT state.
     * @param connected true for payload "connected", false for "disconnected"
     */
    void setSensorLwt(bool connected);

    /** @brief Actuator node marked alive (call on any of its status messages) */
    void markActuatorSeen();

    /** @brief Update a relay's state (relays/status confirmation) */
    void setRelay(uint8_t relayIndex, bool on);

    /** @brief Update a fan's target % and measured RPM (fans/status) */
    void setFan(uint8_t fanIndex, int targetPercent, int rpm);

    /**
     * @brief Parse a relays/schedule/status payload
     *        ({"schedules":[{"relay":0,"enabled":true,...,"phase":"on"},...]})
     *        and update the stored per-relay schedule configs.
     * @return true if the payload parsed and updated state
     */
    bool setSchedulesFromJson(const char* payload);

    bool isSensorOnline();
    bool isActuatorOnline();

    /** @brief true if relay @p relayIndex was last reported ON */
    bool isRelayOn(uint8_t relayIndex);

    /** @brief true if relay @p relayIndex has an enabled schedule */
    bool isScheduleActive(uint8_t relayIndex);

    /** @brief true if relay @p relayIndex's schedule is currently in its ON phase */
    bool isSchedulePhaseOn(uint8_t relayIndex);

    /** @brief Columns appended to the CSV header (no leading comma handling: caller adds nothing; fragment starts with a comma) */
    String csvHeaderFragment();

    /** @brief Values appended to every CSV row (fragment starts with a comma) */
    String csvRowFragment();

    /** @brief Fan target %% for fan 1 or 2 (0 if unknown) */
    int getFanTarget(uint8_t fanIndex);
    /** @brief Fan RPM for fan 1 or 2 (0 if unknown) */
    int getFanRpm(uint8_t fanIndex);

    /** @brief Human-readable multi-line status block for the STATUS CLI command */
    String statusString();

} // namespace NodeStatus

#endif // NODE_STATUS_H
