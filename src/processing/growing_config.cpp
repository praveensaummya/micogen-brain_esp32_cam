#include "growing_config.h"
#include <Preferences.h>

namespace GrowingConfig {

// Defaults = the former compile-time OPTIMAL_* constants
static const float DEF_TEMP_MIN = 18.0f;
static const float DEF_TEMP_MAX = 24.0f;
static const float DEF_HUM_MIN = 60.0f;
static const float DEF_HUM_MAX = 80.0f;
static const float DEF_SOIL_MIN = 40.0f;
static const float DEF_SOIL_MAX = 70.0f;

// Runtime setpoints (mirrored to NVS on set())
static float s_tempMin = DEF_TEMP_MIN;
static float s_tempMax = DEF_TEMP_MAX;
static float s_humMin = DEF_HUM_MIN;
static float s_humMax = DEF_HUM_MAX;
static float s_soilMin = DEF_SOIL_MIN;
static float s_soilMax = DEF_SOIL_MAX;

static const char* NVS_NAMESPACE = "farmcfg";

void begin() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);  // read-only
    s_tempMin = prefs.getFloat("oTMin", DEF_TEMP_MIN);
    s_tempMax = prefs.getFloat("oTMax", DEF_TEMP_MAX);
    s_humMin  = prefs.getFloat("oHMin", DEF_HUM_MIN);
    s_humMax  = prefs.getFloat("oHMax", DEF_HUM_MAX);
    s_soilMin = prefs.getFloat("oSMin", DEF_SOIL_MIN);
    s_soilMax = prefs.getFloat("oSMax", DEF_SOIL_MAX);
    prefs.end();

    Serial.printf("🌱 Growing conditions loaded from NVS: temp %.1f-%.1f C, hum %.1f-%.1f%%, soil %.1f-%.1f%%\n",
                  s_tempMin, s_tempMax, s_humMin, s_humMax, s_soilMin, s_soilMax);
}

bool set(float tempMin, float tempMax, float humMin, float humMax,
         float soilMin, float soilMax) {
    // Bounds must be sane and inside the sensor validation ranges
    const bool ok =
        tempMin < tempMax && tempMin >= -40.0f && tempMax <= 85.0f &&
        humMin < humMax && humMin >= 0.0f && humMax <= 100.0f &&
        soilMin < soilMax && soilMin >= 0.0f && soilMax <= 100.0f;
    if (!ok) {
        Serial.println("❌ Invalid growing conditions (min >= max or out of range)");
        return false;
    }

    s_tempMin = tempMin; s_tempMax = tempMax;
    s_humMin = humMin;   s_humMax = humMax;
    s_soilMin = soilMin; s_soilMax = soilMax;

    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putFloat("oTMin", tempMin);
    prefs.putFloat("oTMax", tempMax);
    prefs.putFloat("oHMin", humMin);
    prefs.putFloat("oHMax", humMax);
    prefs.putFloat("oSMin", soilMin);
    prefs.putFloat("oSMax", soilMax);
    prefs.end();

    Serial.printf("🌱 Growing conditions updated + saved to NVS: temp %.1f-%.1f C, hum %.1f-%.1f%%, soil %.1f-%.1f%%\n",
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
