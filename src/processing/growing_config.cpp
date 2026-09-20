#include "growing_config.h"
#include <Preferences.h>

namespace GrowingConfig {

// Defaults = the former compile-time OPTIMAL_* constants.
// Soil setpoints use the Soil Moisture v2 raw ADC scale (0-4095 on the
// ESP32 12-bit ADC; 0 = dry soil, 4095 = saturated soil). The defaults are
// the raw-scale equivalents of the former 40-70 % setpoints.
static const float DEF_TEMP_MIN = 18.0f;
static const float DEF_TEMP_MAX = 24.0f;
static const float DEF_HUM_MIN = 60.0f;
static const float DEF_HUM_MAX = 80.0f;
static const float DEF_SOIL_MIN = 1600.0f;  // raw ADC ~= old 40 %
static const float DEF_SOIL_MAX = 2900.0f;  // raw ADC ~= old 70 %

// Runtime setpoints (mirrored to NVS on set())
static float s_tempMin = DEF_TEMP_MIN;
static float s_tempMax = DEF_TEMP_MAX;
static float s_humMin = DEF_HUM_MIN;
static float s_humMax = DEF_HUM_MAX;
static float s_soilMin = DEF_SOIL_MIN;
static float s_soilMax = DEF_SOIL_MAX;

static const char* NVS_NAMESPACE = "farmcfg";
// Stamp marking that the stored soil setpoints are already on the raw ADC
// scale (Soil Moisture v2). A missing stamp means legacy percent setpoints.
static const char* NVS_SOIL_RAW_FLAG = "soilRaw";

// Upper bound of the Soil Moisture v2 raw scale (12-bit ESP32 ADC)
static const float SOIL_RAW_MAX = 4095.0f;

// Convert a legacy percent setpoint (0-100) to the raw ADC scale (0-4095)
static float soilPercentToRaw(float percent) {
    if (percent < 0.0f)   percent = 0.0f;
    if (percent > 100.0f) percent = 100.0f;
    return (percent / 100.0f) * SOIL_RAW_MAX;
}

// Write the current setpoints (+ the raw-scale stamp) to NVS
static void saveToNvs() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putFloat("oTMin", s_tempMin);
    prefs.putFloat("oTMax", s_tempMax);
    prefs.putFloat("oHMin", s_humMin);
    prefs.putFloat("oHMax", s_humMax);
    prefs.putFloat("oSMin", s_soilMin);
    prefs.putFloat("oSMax", s_soilMax);
    prefs.putBool(NVS_SOIL_RAW_FLAG, true);
    prefs.end();
}

void begin() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);  // read-only
    s_tempMin = prefs.getFloat("oTMin", DEF_TEMP_MIN);
    s_tempMax = prefs.getFloat("oTMax", DEF_TEMP_MAX);
    s_humMin  = prefs.getFloat("oHMin", DEF_HUM_MIN);
    s_humMax  = prefs.getFloat("oHMax", DEF_HUM_MAX);
    s_soilMin = prefs.getFloat("oSMin", DEF_SOIL_MIN);
    s_soilMax = prefs.getFloat("oSMax", DEF_SOIL_MAX);
    const bool soilRawStamped = prefs.getBool(NVS_SOIL_RAW_FLAG, false);
    // Legacy percent setpoints only exist if the keys were written by an
    // older firmware. On a fresh device the defaults above are already raw.
    const bool soilKeysExist = prefs.isKey("oSMin") && prefs.isKey("oSMax");
    prefs.end();

    // One-time migration: setpoints stored before Soil Moisture v2 are on the
    // percent scale (0-100). Convert them to the raw ADC scale so stale NVS
    // values don't silently break the growing-conditions scoring.
    if (!soilRawStamped) {
        if (soilKeysExist) {
            s_soilMin = soilPercentToRaw(s_soilMin);
            s_soilMax = soilPercentToRaw(s_soilMax);
            Serial.println("🌱 Soil setpoints migrated from % to raw ADC scale (Soil Moisture v2)");
        }
        // Fresh NVS (keys absent): defaults are already on the raw scale -
        // just write the stamp so this block never runs again.
        saveToNvs();
    }

    Serial.printf("🌱 Growing conditions loaded from NVS: temp %.1f-%.1f C, hum %.1f-%.1f%%, soil %.0f-%.0f (raw ADC)\n",
                  s_tempMin, s_tempMax, s_humMin, s_humMax, s_soilMin, s_soilMax);
}

bool set(float tempMin, float tempMax, float humMin, float humMax,
         float soilMin, float soilMax) {
    // Bounds must be sane and inside the sensor validation ranges.
    // Soil Moisture v2 sends raw ADC counts (0-4095), so soil setpoints use
    // the same raw scale instead of the former 0-100 %.
    const bool ok =
        tempMin < tempMax && tempMin >= -40.0f && tempMax <= 85.0f &&
        humMin < humMax && humMin >= 0.0f && humMax <= 100.0f &&
        soilMin < soilMax && soilMin >= 0.0f && soilMax <= SOIL_RAW_MAX;
    if (!ok) {
        Serial.println("❌ Invalid growing conditions (min >= max or out of range)");
        return false;
    }

    s_tempMin = tempMin; s_tempMax = tempMax;
    s_humMin = humMin;   s_humMax = humMax;
    s_soilMin = soilMin; s_soilMax = soilMax;
    saveToNvs();

    Serial.printf("🌱 Growing conditions updated + saved to NVS: temp %.1f-%.1f C, hum %.1f-%.1f%%, soil %.0f-%.0f (raw ADC)\n",
                  tempMin, tempMax, humMin, humMax, soilMin, soilMax);
    return true;
}

Ranges get() {
    return {s_tempMin, s_tempMax, s_humMin, s_humMax, s_soilMin, s_soilMax};
}

float tempMin() { return s_tempMin; }
float tempMax() { return s_tempMax; }
float humMin()  { return s_humMin; }
float humMax()  { return s_humMax; }
float soilMin() { return s_soilMin; }
float soilMax() { return s_soilMax; }

String statusJson() {
    String json = "{\"temp_min\":" + String(s_tempMin, 1);
    json += ",\"temp_max\":" + String(s_tempMax, 1);
    json += ",\"hum_min\":" + String(s_humMin, 1);
    json += ",\"hum_max\":" + String(s_humMax, 1);
    json += ",\"soil_min\":" + String(s_soilMin, 1);
    json += ",\"soil_max\":" + String(s_soilMax, 1);
    json += "}";
    return json;
}

} // namespace GrowingConfig
