#ifndef WIFI_PROVISIONER_H
#define WIFI_PROVISIONER_H

#include <Arduino.h>

/**
 * @brief NVS-backed Wi-Fi uplink credentials + captive config portal for the
 *        mushroom-farm hub.
 *
 * The internet-uplink (STA) credentials used to be compile-time constants in
 * include/secrets.h. They are now stored in real NVS (Preferences, namespace
 * "farmwifi") and can be changed at any time - without a reflash - from a
 * browser:
 *
 *   1. Join the farm AP "MushroomFarm_AP" (password = MQTT_BROKER_PASSWORD)
 *   2. Open http://192.168.4.1/ (phones/laptops usually pop the page
 *      automatically - the portal answers the OS captive-portal probes)
 *   3. SCAN for networks, enter the password, SAVE
 *
 * The new credentials are written to NVS AND applied immediately (non-blocking
 * WiFi.begin). The farm AP, the PicoMQTT broker and every farm node keep
 * running throughout - only the STA uplink re-associates.
 *
 * On the very first boot (empty NVS) the compile-time WIFI_SSID /
 * WIFI_PASSWORD from secrets.h are seeded into NVS, so an existing install
 * keeps connecting exactly as before until the credentials are changed.
 *
 * WHY HTTP AND NOT AN MQTT "CONFIG ENDPOINT":
 *   - Provisioning is chicken-and-egg: the uplink being configured may be
 *     down; the farm softAP + a plain browser page always work.
 *   - Phones/tablets cannot speak MQTT; captive-portal auto-open is HTTP.
 *   - An MQTT endpoint open to farm clients would let any node rewrite the
 *     router credentials. MQTT stays the data plane (sensor data, commands,
 *     system status); this module is the control plane for the uplink.
 */
namespace WifiProvision {

    /**
     * @brief Load uplink credentials from NVS; on first boot seed the
     *        compile-time defaults from secrets.h and persist them.
     *        Call ONCE in setup(), BEFORE FarmWiFi::init() (wifi_manager
     *        reads the stored SSID/password from here).
     */
    void load();

    /** @brief Stored uplink SSID (persisted in NVS, changeable at runtime) */
    const char* getSsid();

    /** @brief Stored uplink password (never exposed over HTTP or serial) */
    const char* getPassword();

    /**
     * @brief Start the HTTP config portal on the farm AP (http://192.168.4.1)
     *        plus a wildcard-DNS captive portal. Call once AFTER
     *        FarmWiFi::init() - the softAP must be up.
     * @return true when the web server + DNS are serving
     */
    bool startPortal();

    /** @brief Service the portal (HTTP + DNS). Call every loop(). */
    void handle();

    /**
     * @brief Validate + persist new uplink credentials and apply them
     *        immediately (non-blocking WiFi.begin; the farm AP is untouched).
     * @param ssid     1-32 characters
     * @param password 0-64 characters (empty = open network)
     * @return false on invalid input
     */
    bool setCredentials(const String& ssid, const String& password);

    /** @brief Wipe the NVS credentials and re-seed the firmware defaults */
    bool clearCredentials();

    /** @brief Wi-Fi state as one JSON line (portal /status + serial CLI) */
    String statusJson();

    /**
     * @brief One blocking Wi-Fi scan serialized as
     *        [{"ssid","rssi","locked"}]. In AP_STA mode the radio hops
     *        channels for ~2 s (farm MQTT may blip) - on-demand only.
     */
    String scanJson();

} // namespace WifiProvision

#endif // WIFI_PROVISIONER_H