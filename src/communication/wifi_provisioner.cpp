#include "wifi_provisioner.h"

#include <WebServer.h>
#include <DNSServer.h>
#include <WiFi.h>
#include <Preferences.h>
#include "secrets.h"   // WIFI_SSID / WIFI_PASSWORD firmware defaults (first-boot
                       // seed + "WIFI CLEAR" revert) and MQTT_BROKER_SSID (farm AP name)

namespace WifiProvision {

// ============================================================================
// NVS credential store (Preferences namespace "farmwifi" - same pattern as
// the GrowingConfig "farmcfg" setpoints). Keys: ssid, pass.
// ============================================================================
static const char* NVS_NAMESPACE = "farmwifi";
static const char* KEY_SSID      = "ssid";
static const char* KEY_PASS      = "pass";

// 802.11 SSID <= 32 bytes, WPA2 passphrase <= 64 bytes (+ NUL)
static char s_ssid[33] = "";
static char s_pass[65] = "";
static bool s_loaded   = false;

// Portal state (started by startPortal(), serviced by handle())
static bool s_portalUp = false;

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------

// Escape a string for embedding inside a JSON string value
static String jsonEscape(const String& in) {
    String out;
    out.reserve(in.length() + 8);
    for (unsigned int i = 0; i < in.length(); ++i) {
        const char c = in.charAt(i);
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n':
            case '\r': break;  // line breaks are illegal in SSIDs anyway
            default:
                if (static_cast<unsigned char>(c) >= 0x20) out += c;
                break;
        }
    }
    return out;
}

// Escape a string for embedding inside an HTML text node / attribute
static String htmlEscape(const String& in) {
    String out;
    out.reserve(in.length() + 16);
    for (unsigned int i = 0; i < in.length(); ++i) {
        const char c = in.charAt(i);
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            default:   out += c;        break;
        }
    }
    return out;
}

// true while the STA interface is associated to a router
static bool staConnected() {
    return (WiFi.getMode() & WIFI_STA) && WiFi.status() == WL_CONNECTED;
}

// ----------------------------------------------------------------------------
// NVS credential store
// ----------------------------------------------------------------------------

void load() {
    if (s_loaded) {
        return;
    }

    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);

    if (prefs.isKey(KEY_SSID)) {
        strlcpy(s_ssid, prefs.getString(KEY_SSID, "").c_str(), sizeof(s_ssid));
        strlcpy(s_pass, prefs.getString(KEY_PASS, "").c_str(), sizeof(s_pass));
        Serial.printf("📶 [WifiProvision] Uplink credentials loaded from NVS: SSID '%s'\n", s_ssid);
    } else {
        // First boot with empty NVS: seed the compile-time defaults from
        // secrets.h so an existing install keeps connecting unchanged. From
        // now on the portal / serial CLI can change them without a reflash.
        strlcpy(s_ssid, WIFI_SSID, sizeof(s_ssid));
        strlcpy(s_pass, WIFI_PASSWORD, sizeof(s_pass));
        prefs.putString(KEY_SSID, s_ssid);
        prefs.putString(KEY_PASS, s_pass);
        Serial.printf("📶 [WifiProvision] NVS empty - seeded uplink credentials from firmware defaults (SSID '%s')\n", s_ssid);
    }

    prefs.end();
    s_loaded = true;
}

const char* getSsid() {
    return s_ssid;
}

const char* getPassword() {
    return s_pass;
}

bool setCredentials(const String& ssid, const String& password) {
    String cleanSsid = ssid;
    cleanSsid.trim();

    if (cleanSsid.isEmpty() || cleanSsid.length() > 32) {
        Serial.println("❌ [WifiProvision] Invalid SSID (empty or longer than 32 chars)");
        return false;
    }
    if (password.length() > 64) {  // empty = open network
        Serial.println("❌ [WifiProvision] Invalid password (longer than 64 chars)");
        return false;
    }

    strlcpy(s_ssid, cleanSsid.c_str(), sizeof(s_ssid));
    strlcpy(s_pass, password.c_str(), sizeof(s_pass));

    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putString(KEY_SSID, s_ssid);
    prefs.putString(KEY_PASS, s_pass);
    prefs.end();

    Serial.printf("💾 [WifiProvision] Uplink credentials saved to NVS: SSID '%s'\n", s_ssid);

    // Apply immediately. wifi_manager owns the Wi-Fi mode (AP_STA is always
    // on), so this only re-associates the STA uplink - the farm AP and the
    // broker are not touched. WiFi.persistent stays false: NVS storage is
    // handled here, not by the ESP32 auto-persist.
    WiFi.persistent(false);
    if (WiFi.getMode() & WIFI_STA) {
        WiFi.begin(s_ssid, s_pass);
    } else {
        Serial.println("⚠️ [WifiProvision] STA interface down - credentials stored, wifi_manager will apply them on recovery");
    }
    return true;
}

bool clearCredentials() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.clear();  // the namespace only holds ssid/pass
    prefs.end();

    strlcpy(s_ssid, WIFI_SSID, sizeof(s_ssid));
    strlcpy(s_pass, WIFI_PASSWORD, sizeof(s_pass));

    Serial.printf("♻️ [WifiProvision] NVS cleared - reverted to firmware default SSID '%s'\n", s_ssid);

    WiFi.persistent(false);
    if (WiFi.getMode() & WIFI_STA) {
        WiFi.begin(s_ssid, s_pass);
    }
    return true;
}

// ----------------------------------------------------------------------------
// Status / scan (shared by the HTTP portal and the serial CLI)
// ----------------------------------------------------------------------------

String statusJson() {
    const bool staUp = staConnected();

    String json = "{\"uptime_s\":" + String(millis() / 1000UL);
    json += ",\"free_heap\":" + String(ESP.getFreeHeap());
    json += ",\"custom_creds\":" + String(strcmp(s_ssid, WIFI_SSID) != 0 ? "true" : "false");
    json += ",\"ap\":{\"ssid\":\"" + jsonEscape(String(MQTT_BROKER_SSID)) + "\"";
    json += ",\"ip\":\"" + WiFi.softAPIP().toString() + "\"";
    json += ",\"stations\":" + String(WiFi.softAPgetStationNum()) + "}";
    json += ",\"sta\":{\"connected\":" + String(staUp ? "true" : "false");
    json += ",\"ssid\":\"" + jsonEscape(String(s_ssid)) + "\"";
    json += ",\"ip\":\"" + (staUp ? WiFi.localIP().toString() : String()) + "\"";
    json += ",\"rssi\":" + String(staUp ? WiFi.RSSI() : 0);
    json += ",\"channel\":" + String(WiFi.channel()) + "}";
    json += ",\"portal\":" + String(s_portalUp ? "true" : "false");
    json += "}";
    return json;
}

String scanJson() {
    Serial.println("📶 [WifiProvision] Wi-Fi scan started (radio hops channels for ~2 s)");
    // Synchronous scan. In AP_STA mode this briefly moves the radio across
    // channels - farm MQTT may blip for a second. Only triggered on demand.
    const int found = WiFi.scanNetworks(false /* synchronous */, true /* show hidden */);

    String json = "[";
    for (int i = 0; i < found; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.isEmpty()) {
            continue;  // hidden networks cannot be joined by name anyway
        }
        if (json.length() > 1) {
            json += ",";
        }
        json += "{\"ssid\":\"" + jsonEscape(ssid) + "\"";
        json += ",\"rssi\":" + String(WiFi.RSSI(i));
        json += ",\"locked\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false");
        json += "}";
    }
    json += "]";

    WiFi.scanDelete();
    Serial.printf("📶 [WifiProvision] Wi-Fi scan done - %d networks in range\n", found);
    return json;
}

// ----------------------------------------------------------------------------
// Config portal (HTTP :80 + wildcard-DNS captive portal on the farm AP)
// ----------------------------------------------------------------------------

static WebServer* s_server = nullptr;
static DNSServer* s_dns    = nullptr;

// --- Single-page portal UI (vanilla JS, no build step - same style as the
//     farm dashboard). %BANNERHIDE% / %BANNER% / %SSID% replaced per request.
static const char PORTAL_PAGE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mushroom Farm Hub - Wi-Fi Setup</title>
<style>
body{font-family:system-ui,sans-serif;background:#101418;color:#e6e6e6;margin:0;padding:16px;max-width:520px;margin-inline:auto}
h1{font-size:1.25rem}
.card{background:#1a2129;border:1px solid #2c3947;border-radius:10px;padding:14px;margin:12px 0}
label{display:block;margin:10px 0 4px;font-size:.9rem;color:#9fb3c8}
input[type=text],input[type=password]{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #2c3947;background:#0d1116;color:#e6e6e6;font-size:1rem}
button{padding:10px 14px;border-radius:8px;border:0;background:#2d8f4e;color:#fff;font-size:1rem;margin-top:10px;width:100%;cursor:pointer}
button.warn{background:#8f2d2d}
.ok{color:#7ee787}.bad{color:#ff7b72}.muted{color:#9fb3c8;font-size:.85rem}
#banner{background:#20402a;border:1px solid #2d8f4e;border-radius:8px;padding:10px;margin:12px 0}
table{width:100%;font-size:.9rem;border-collapse:collapse}
td{padding:4px 6px;border-top:1px solid #2c3947}
.network-list{margin-top:12px;display:grid;gap:8px}
.network-item{display:flex;justify-content:space-between;align-items:center;text-align:left;width:100%;margin:0;padding:12px;background:#0d1116;border:1px solid #354657;border-radius:8px;color:#e6e6e6}
.network-item.selected{border-color:#2d8f4e;background:#183323}
.network-name{font-weight:600;overflow-wrap:anywhere}
.network-meta{font-size:.8rem;color:#9fb3c8;white-space:nowrap;margin-left:10px}
#scanStatus{margin-top:10px}
</style>
</head><body>
<h1>🍄 Mushroom Farm Hub - Wi-Fi Setup</h1>
<div id="banner" style="%BANNERHIDE%">%BANNER%</div>
<div class="card"><b>Internet uplink (STA)</b><table><tbody id="sta"></tbody></table></div>
<div class="card"><b>Farm network (AP)</b>
<div class="muted">Sensor/actuator nodes and this portal live here. Changing the uplink never touches it.</div>
<table><tbody id="ap"></tbody></table></div>
<div class="card"><b>Change uplink Wi-Fi</b>
<form method="POST" action="/save">
<label>Network name (SSID)</label>
<input type="text" id="ssid" name="ssid" maxlength="32" required value="%SSID%" placeholder="Click a network below or enter its name">
<label>Password <span class="muted">(leave empty for an open network)</span></label>
<input type="password" id="pass" name="pass" maxlength="64" autocomplete="new-password">
<button type="submit">💾 Save &amp; connect</button>
</form>
<button class="warn" onclick="clearCreds()">♻️ Revert to firmware-default Wi-Fi</button>
<div class="muted" style="margin-top:14px"><b>Available Wi-Fi networks</b><br>Tap a network to select it, then enter its password above.</div>
<button type="button" onclick="scan(this)">🔄 Refresh network list</button>
<div id="scanStatus" class="muted">Tap “Refresh network list” to scan for nearby networks.</div>
<div id="networkList" class="network-list"></div>
<div class="muted" style="margin-top:12px">Saving writes the credentials to NVS and connects immediately - no reboot needed. Farm nodes, the MQTT broker and CSV logging are not interrupted.</div>
</div>
<script>
function esc(s){return s==null?"":String(s).replace(/[&<>"]/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;","\"":"&quot;"}[c]})}
async function refresh(){
try{
const s=await(await fetch("/status")).json();
const st=s.sta,ap=s.ap;
document.getElementById("sta").innerHTML=
"<tr><td>State</td><td class='"+(st.connected?"ok":"bad")+"'>"+(st.connected?"✅ connected":"❌ not connected")+"</td></tr>"+
"<tr><td>SSID</td><td>"+esc(st.ssid||"-")+"</td></tr>"+
"<tr><td>IP</td><td>"+esc(st.ip||"-")+"</td></tr>"+
"<tr><td>Signal</td><td>"+(st.connected?st.rssi+" dBm (channel "+st.channel+")":"-")+"</td></tr>"+
"<tr><td>Uptime</td><td>"+s.uptime_s+" s - free heap "+s.free_heap+"</td></tr>";
document.getElementById("ap").innerHTML=
"<tr><td>SSID</td><td>"+esc(ap.ssid)+"</td></tr>"+
"<tr><td>Hub IP</td><td>"+esc(ap.ip)+"</td></tr>"+
"<tr><td>Clients</td><td>"+ap.stations+"</td></tr>";
}catch(e){document.getElementById("sta").innerHTML="<tr><td colspan=2 class=bad>status unavailable</td></tr>"}}
async function scan(button){
const btn=button||null;
const status=document.getElementById("scanStatus");
const list=document.getElementById("networkList");
if(btn){btn.textContent="Scanning...";btn.disabled=true;}
status.textContent="Scanning nearby Wi-Fi networks...";
list.innerHTML="";
try{
const nets=await(await fetch("/scan")).json();
if(!Array.isArray(nets)||!nets.length){
status.textContent="No networks found. Move closer to the router and refresh.";
return;
}
status.textContent="Found "+nets.length+" network"+(nets.length===1?"":"s")+". Tap one to select it.";
list.innerHTML=nets.map(function(n){
const safe=esc(n.ssid);
const quality=n.rssi>=-60?"Strong":(n.rssi>=-75?"Good":"Weak");
return "<button type='button' class='network-item' data-ssid='"+safe+"' onclick='selectNetwork(this)'>"+
"<span class='network-name'>"+safe+"</span>"+
"<span class='network-meta'>"+n.rssi+" dBm · "+quality+(n.locked?" · 🔒":" · Open")+"</span></button>";
}).join("");
}catch(e){status.textContent="Network scan failed. Please refresh and try again.";}
finally{if(btn){btn.textContent="🔄 Refresh network list";btn.disabled=false;}}
}
function selectNetwork(button){
document.querySelectorAll(".network-item").forEach(function(item){item.classList.remove("selected");});
button.classList.add("selected");
document.getElementById("ssid").value=button.dataset.ssid;
document.getElementById("pass").focus();
document.getElementById("scanStatus").textContent="Selected "+button.dataset.ssid+". Enter its password and tap Save & Connect.";
}
async function clearCreds(){
if(!confirm("Revert the uplink to the firmware-default Wi-Fi credentials?"))return;
const r=await fetch("/clear",{method:"POST"});
alert(await r.text());location.reload();}
refresh();setInterval(refresh,3000);
</script>
</body></html>
)rawliteral";

static String buildPortalPage(const String& banner) {
    String html = (const char*)PORTAL_PAGE_HTML;
    html.replace("%BANNER%", htmlEscape(banner));
    html.replace("%BANNERHIDE%", banner.isEmpty() ? "display:none" : "display:block");
    html.replace("%SSID%", htmlEscape(String(s_ssid)));
    return html;
}

static void handleRoot() {
    s_server->send(200, "text/html", buildPortalPage(String()));
}

static void handleStatus() {
    s_server->send(200, "application/json", statusJson());
}

static void handleScan() {
    s_server->send(200, "application/json", scanJson());
}

static void handleSave() {
    const String ssid = s_server->arg("ssid");
    const String pass = s_server->arg("pass");

    if (!setCredentials(ssid, pass)) {
        s_server->send(400, "text/html",
                       "<html><body><h3>Invalid credentials</h3>"
                       "<p>SSID must be 1-32 characters, password max 64 "
                       "(leave empty only for open networks).</p>"
                       "<p><a href=\"/\">&larr; back</a></p></body></html>");
        return;
    }

    const String banner = "✅ Saved - connecting to '" + String(s_ssid) +
                          "'. The uplink status below refreshes every 3 s. " +
                          "If it stays 'not connected', check the password or " +
                          "pick another network. The farm network and the MQTT " +
                          "broker were never interrupted.";
    Serial.printf("🌐 [WifiProvision] New uplink SSID '%s' saved from the portal\n", s_ssid);
    s_server->send(200, "text/html", buildPortalPage(banner));
}

static void handleClear() {
    clearCredentials();
    s_server->send(200, "text/plain",
                   "Reverted to firmware default Wi-Fi '" + String(WIFI_SSID) +
                   "'. The hub is reconnecting now.");
}

// Captive-portal catch-all: OS probe URLs (/generate_204, /hotspot-detect.html,
// /connecttest.txt, ...) and every unknown host redirect to the setup page, so
// joining the farm AP usually pops the portal automatically.
static void handleNotFound() {
    s_server->sendHeader("Location",
                         String("http://") + WiFi.softAPIP().toString() + "/", true);
    s_server->send(302, "text/plain", "");
}

bool startPortal() {
    if (s_portalUp) {
        return true;
    }
    if (s_server != nullptr) {
        return false;  // allocation happened but start failed - don't retry blindly
    }

    // The portal is served on the farm softAP interface; make sure it is up
    // (wifi_manager::init() waits for the softAP address before returning).
    const unsigned long startTime = millis();
    while (WiFi.softAPIP() == IPAddress(0, 0, 0, 0)) {
        if (millis() - startTime > 3000) {
            Serial.println("❌ [WifiProvision] Farm AP has no IP yet - portal not started");
            return false;
        }
        delay(50);
    }

    s_server = new WebServer(80);
    s_server->on("/", HTTP_GET, handleRoot);
    s_server->on("/status", HTTP_GET, handleStatus);
    s_server->on("/scan", HTTP_GET, handleScan);
    s_server->on("/save", HTTP_POST, handleSave);
    s_server->on("/clear", HTTP_POST, handleClear);
    s_server->onNotFound(handleNotFound);
    s_server->begin();

    // Wildcard DNS: every hostname queried by a captive device resolves to the
    // hub. Farm nodes talk to 192.168.4.1 directly and never use DNS - safe.
    s_dns = new DNSServer();
    s_dns->start(53, "*", WiFi.softAPIP());

    s_portalUp = true;
    Serial.println("🌐 [WifiProvision] Config portal ready: http://" +
                   WiFi.softAPIP().toString() + "/ (join '" + MQTT_BROKER_SSID + "')");
    return true;
}

void handle() {
    if (!s_portalUp) {
        return;
    }
    s_dns->processNextRequest();
    s_server->handleClient();
}

} // namespace WifiProvision