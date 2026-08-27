#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>

/**
 * @brief Centralized Wi-Fi lifecycle manager for the mushroom-farm hub.
 *
 * The hub hosts BOTH networks simultaneously:
 *   - softAP  "MushroomFarm_AP" -> farm network for sensor / actuator nodes
 *     (the PicoMQTT broker address 192.168.4.1 is this softAP IP)
 *   - STA join to the home router for internet / NTP / FTP reachability
 *
 * RULES enforced by this module:
 *   1. WiFi.mode(WIFI_AP_STA) is set exactly once, by init(), BEFORE any other
 *      subsystem touches Wi-Fi. Nothing may ever downgrade the mode afterwards,
 *      or the farm AP dies and both client nodes lose connectivity.
 *   2. STA (re)connection attempts must never change the mode.
 *   3. maintain() periodically verifies the AP is still up and recovers it if
 *      needed; it also nudges a disconnected STA without touching the AP.
 */
namespace FarmWiFi {

    /**
     * @brief One-time initialization. Call FIRST in setup(), before SD card
     *        logging, the MQTT broker, or the FTP server touch Wi-Fi.
     * @return true when the AP is up (STA result is irrelevant here - the
     *         router link comes up asynchronously and is monitored later)
     */
    bool init();

    /** @brief true while the farm softAP interface is up and has an IP */
    bool isApUp();

    /** @brief true while the home-router STA link is connected */
    bool isStaConnected();

    /**
     * @brief Blocking wait for the router link. NEVER changes the Wi-Fi mode -
     *        safe to call from anywhere at any time.
     * @param timeoutMs maximum milliseconds to wait
     * @return true if connected within the timeout
     */
    bool ensureStaConnected(uint32_t timeoutMs);

    /**
     * @brief Periodic maintenance - call every loop(). Verifies the AP is up,
     *        restarts it if it ever went away, and reconnects the STA when
     *        dropped. Rate-limited internally; cheap to call.
     */
    void maintain();

} // namespace FarmWiFi

#endif // WIFI_MANAGER_H
