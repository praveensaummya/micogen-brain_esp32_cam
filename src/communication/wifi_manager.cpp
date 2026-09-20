#include "wifi_manager.h"
#include <WiFi.h>
#include "mqtt_config.h"
#include "wifi_provisioner.h"
#include "time.h"

namespace FarmWiFi {

static bool initialized = false;
static unsigned long lastMaintainTime = 0;

// Periodic checks are rate-limited so loop() can hammer maintain() freely
static const unsigned long MAINTAIN_INTERVAL_MS = 10000;

bool init() {
    if (initialized) {
        return isApUp();
    }

    Serial.println("📶 [WiFiManager] Initializing Wi-Fi (AP_STA)...");
    Serial.printf("   ├─ Farm AP SSID : %s\n", MQTT_BROKER_SSID);
    Serial.printf("   └─ Uplink SSID  : %s (from NVS)\n", WifiProvision::getSsid());

    // Avoid silently restoring stale credentials from NVS
    WiFi.persistent(false);

    // *** THE ONLY PLACE IN THE FIRMWARE THAT SETS THE WI-FI MODE ***
    // AP_STA: host the farm AP and keep an STA uplink available. Never called
    // again anywhere else so the farm AP can never be torn down by accident.
    WiFi.mode(WIFI_AP_STA);

    // Bring up the farm network FIRST - client nodes depend on this AP
    bool apStarted = WiFi.softAP(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD);
    if (!apStarted) {
        Serial.println("❌ [WiFiManager] Failed to start farm softAP");
        return false;
    }

    // Wait briefly until the softAP actually has an address (192.168.4.1)
    unsigned long startTime = millis();
    while (millis() - startTime < 5000) {
        if (WiFi.softAPIP() != IPAddress(0, 0, 0, 0)) {
            break;
        }
        delay(100);
    }
    Serial.println("✅ [WiFiManager] Farm AP ready: " + WiFi.softAPIP().toString());

    // Kick off the home-router uplink NON-BLOCKING with the credentials
    // stored in NVS (WifiProvision; seeded from secrets.h on first boot).
    // If the router is absent this simply stays disconnected and maintain()
    // keeps retrying - the AP and the broker are unaffected either way.
    if (WifiProvision::getSsid()[0] != '\0') {
        WiFi.begin(WifiProvision::getSsid(), WifiProvision::getPassword());
    } else {
        Serial.println("⚠️ [WiFiManager] No uplink credentials stored - "
                       "configure at http://192.168.4.1 (farm AP) or serial 'WIFI SET'");
    }

    // Configure NTP as soon as we have a clock source available over the link
    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);

    initialized = true;
    return true;
}

bool isApUp() {
    return WiFi.getMode() & WIFI_AP &&
           WiFi.softAPIP() != IPAddress(0, 0, 0, 0);
}

bool isStaConnected() {
    return (WiFi.getMode() & WIFI_STA) && WiFi.status() == WL_CONNECTED;
}

bool ensureStaConnected(uint32_t timeoutMs) {
    if (!initialized) {
        // Defensive: something called us before init() - never let that
        // caller configure Wi-Fi on its own.
        init();
    }
    if (isStaConnected()) {
        return true;
    }

    unsigned long startTime = millis();
    while ((millis() - startTime < timeoutMs)) {
        delay(250);
        if (isStaConnected()) {
            return true;
        }
    }
    return isStaConnected();
}

void maintain() {
    unsigned long now = millis();
    if (now - lastMaintainTime < MAINTAIN_INTERVAL_MS) {
        return;
    }
    lastMaintainTime = now;

    if (!initialized) {
        return;
    }

    // 1. Keep the farm AP alive - this is what every client node connects to
    if (!(WiFi.getMode() & WIFI_AP)) {
        Serial.println("⚠️ [WiFiManager] Farm AP interface missing - forcing AP_STA recovery");
        WiFi.enableAP(true);
    } else if (WiFi.softAPIP() == IPAddress(0, 0, 0, 0)) {
        Serial.println("⚠️ [WiFiManager] Farm AP lost its address - restarting softAP");
        if (!WiFi.softAP(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD)) {
            Serial.println("❌ [WiFiManager] SoftAP restart failed");
        } else {
            Serial.println("✅ [WiFiManager] SoftAP restarted");
        }
    }

    // 2. Reconnect the internet uplink without disturbing the AP.
    //    WiFi.reconnect() re-associates only the STA interface.
    if (!(WiFi.getMode() & WIFI_STA)) {
        Serial.println("⚠️ [WiFiManager] STA interface off - re-enabling (AP untouched)");
        WiFi.enableSTA(true);
    } else if (WiFi.status() != WL_CONNECTED) {
        if (WifiProvision::getSsid()[0] == '\0') {
            // No uplink credentials configured - stay idle; the farm AP and
            // the config portal remain reachable for provisioning.
        } else {
            Serial.println("⚠️ [WiFiManager] STA not connected - triggering reconnect");
            WiFi.reconnect();
        }
    }
}

} // namespace FarmWiFi
