#ifndef GROWING_CONFIG_H
#define GROWING_CONFIG_H

#include <Arduino.h>

/**
 * @brief Dashboard-configurable optimal growing conditions, persisted on the
 *        hub in real NVS (ESP32 Preferences, namespace "farmcfg").
 *
 * Replaces the former compile-time OPTIMAL_* constants: the dashboard (via
 * the cloud MQTT bridge) publishes
 *   mushroom_farm/config/optimal
 *     {"temp_min":18,"temp_max":24,"hum_min":60,"hum_max":80,
 *      "soil_min":1600,"soil_max":2900}
 *   Soil setpoints are on the Soil Moisture v2 raw ADC scale (0-4095 on the
 *   ESP32 12-bit ADC; 0 = dry soil, 4095 = saturated soil - higher is wetter).
 *   or {"get":true} to read back the current setpoints, which are published
 *     (retained) on mushroom_farm/config/optimal/status.
 * Values survive hub reboot and are applied to the growing-conditions score
 * immediately - no reflash needed.
 */
namespace GrowingConfig {

    struct Ranges {
        float tempMin;
        float tempMax;
        float humMin;
        float humMax;
        float soilMin;
        float soilMax;
    };

    /** @brief Load from NVS or write defaults (call once in setup()) */
    void begin();

    /**
     * @brief Validate + save new setpoints to NVS.
     * @return true if saved; false if any range is invalid (min>=max, out of
     *         sensor validation bounds)
     */
    bool set(float tempMin, float tempMax, float humMin, float humMax,
             float soilMin, float soilMax);

    /** @brief Current setpoints */
    Ranges get();

    // Individual getters used by the growing-conditions scoring
    float tempMin();
    float tempMax();
    float humMin();
    float humMax();
    float soilMin();
    float soilMax();

    /** @brief Serialize current setpoints as JSON for config/optimal/status */
    String statusJson();

} // namespace GrowingConfig

#endif // GROWING_CONFIG_H
