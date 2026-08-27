#ifndef SECRETS_TEMPLATE_H
#define SECRETS_TEMPLATE_H

// =====================================================================
//  CREDENTIALS TEMPLATE
//
//  How to use:
//    1. cp include/secrets_template.h include/secrets.h
//    2. Fill in your real credentials below.
//    3. include/secrets.h is gitignored - your secrets never leave
//       your machine.
// =====================================================================

// --- Home router / internet uplink (STA interface) ---
#define WIFI_SSID "YOUR_HOME_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_HOME_WIFI_PASSWORD"

// --- Farm network softAP hosted by this hub (sensor + actuator nodes join it).
//     These MUST match the values compiled into mr_farm_ccp and swor_esp8266. ---
#define MQTT_BROKER_SSID "MushroomFarm_AP"
#define MQTT_BROKER_PASSWORD "CHANGE_ME_AP_PASSWORD"

// --- MQTT credentials expected by the PicoMQTT broker / clients ---
#define MQTT_USERNAME "mushroom"
#define MQTT_PASSWORD "CHANGE_ME_MQTT_PASSWORD"

#endif // SECRETS_TEMPLATE_H
