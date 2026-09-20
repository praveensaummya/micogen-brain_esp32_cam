# Wi-Fi Uplink Provisioning (NVS + Config Portal)

The hub's internet-uplink (STA) credentials are **no longer hardcoded** at
build time. They live in real NVS (Preferences, namespace `farmwifi`) and can
be changed any time, without a reflash, from a browser.

## First boot / migration

On the very first boot with an empty NVS the firmware seeds the stored
credentials with the compile-time `WIFI_SSID` / `WIFI_PASSWORD` from
`include/secrets.h`, so an existing install keeps connecting exactly as
before. From that point on the stored values win — reflashing no longer
changes them unless the NVS is cleared.

## Changing the Wi-Fi (config portal)

1. Join the farm AP **`MushroomFarm_AP`** from a phone or laptop.
2. Open **http://192.168.4.1/** — most phones/laptops pop the page
   automatically (the portal answers the OS captive-portal probes; a
   wildcard-DNS server redirects every hostname to the hub).
3. **Scan networks** (optional), pick an SSID, enter the password, **Save**.

Saving writes the credentials to NVS **and** connects immediately
(non-blocking). The farm AP, the PicoMQTT broker, CSV logging and every farm
node keep running — only the STA uplink re-associates. If the connection
fails, the portal stays reachable so you can correct the entry.

A **Revert to firmware-default Wi-Fi** button wipes the NVS keys and re-seeds
the credentials from `secrets.h`.

> Note: the portal web server binds all interfaces, so it is also reachable
> from the home LAN via the STA IP (like the FTP server). Both networks are
> WPA2-protected.

## Serial CLI

| Command | Effect |
| --- | --- |
| `WIFI` | Uplink status summary + `JSON:` status line |
| `WIFI SET <ssid> <password>` | Save + apply new credentials (SSID = first token; the rest of the line is the password, spaces allowed) |
| `WIFI SCAN` | Blocking scan, JSON list of networks |
| `WIFI CLEAR` | Wipe NVS, revert to firmware defaults |

`WIFI` commands are parsed **before** the CLI's upper-casing — SSIDs and
passwords are case-sensitive.

## HTTP endpoints (all on port 80)

| Endpoint | Purpose |
| --- | --- |
| `GET /` | Setup page (status widget, scan, save, revert) |
| `GET /status` | Machine-readable JSON: uptime, free heap, AP (ssid/ip/clients), STA (connected/ssid/ip/rssi/channel), portal state |
| `GET /scan` | On-demand Wi-Fi scan, JSON `[{ssid,rssi,locked}]` |
| `POST /save` | Form-encoded `ssid` + `pass` — validate, persist to NVS, apply |
| `POST /clear` | Reset to firmware-default credentials |
| anything else | `302` → `/` (captive-portal catch-all) |

The stored password is never exposed — not over HTTP, not over serial.

## MQTT vs HTTP?

Provisioning is HTTP-only **by design**: it is chicken-and-egg (the uplink
being configured may be down), phones cannot speak MQTT, and an MQTT config
endpoint would let any farm client rewrite the router credentials. MQTT stays
the data plane (sensor data, relay/fan commands, system status topics);
this portal is the control plane for the uplink link itself.