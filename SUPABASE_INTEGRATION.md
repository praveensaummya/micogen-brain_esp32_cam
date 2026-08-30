# ESP32 ↔ Supabase Integration

No VPS, no RPi, no MQTT bridge. Supabase is the only cloud dependency.

## Architecture

```
┌─────────────────┐     REST POST (every 10–30s, batched)
│  ESP32-CAM hub  │ ─────────────────────────────────▶    ┌──────────┐
│  (PicoMQTT      │                                       │          │
│   broker on     │ ◀── REST GET (poll every 5s) ───────  │ Supabase │
│   LAN)          │     (commands table)                  │          │
└────────┬────────┘                                       └────┬─────┘
         │ LAN MQTT                                            │
         ▼                                                     │ Realtime WS
┌─────────────────┐                                            │ (free, hosted)
│  ESP8266 nodes  │                                            ▼
│  (sensors +     │                                     ┌──────────────┐
│   relays/fans)  │                                     │ Next.js      │
└─────────────────┘                                     │ (Vercel)     │
                                                        │ dashboard    │
                                                        └──────────────┘
```

**Data flow**

1. **Sensor → Dashboard:** ESP8266 → PicoMQTT (LAN) → ESP32 hub batches rows → `POST /rest/v1/sensor_readings` → Supabase → Next.js subscribes via Realtime → browser updates instantly.
2. **Dashboard → Actuator:** Browser writes a row to Supabase `commands` table → ESP32 hub polls `GET /rest/v1/commands?status=pending&order=created_at` every 5s → forwards to local PicoMQTT topic → ESP8266 actuator receives and ACKs.

The 5s poll latency is acceptable for relay/schedule control. Add HiveMQ Cloud later only if you need sub-second push.

---

## Supabase schema

Run in the Supabase SQL editor (or `supabase/migrations/*.sql`).

```sql
-- Sensor readings (one row per hub-side batch flush)
create table public.sensor_readings (
  id           bigserial primary key,
  device_id    text        not null,           -- e.g. "esp8266-node-1"
  recorded_at  timestamptz not null,           -- when the node sampled it
  payload      jsonb       not null,           -- { temp, hum, soil, lux, ... }
  received_at  timestamptz not null default now()
);
create index on public.sensor_readings (device_id, recorded_at desc);

-- Commands queued by the dashboard for the ESP32 hub to pick up
create table public.commands (
  id           bigserial primary key,
  device_id    text        not null,           -- target node id, or "hub"
  topic        text        not null,           -- e.g. "farm/relay/2/set"
  payload      jsonb       not null,           -- { "cmd": "on" } or { "on_min": 20, "off_min": 20 }
  status       text        not null default 'pending', -- pending | done | failed
  created_at   timestamptz not null default now(),
  acked_at     timestamptz
);
create index on public.commands (status, created_at) where status = 'pending';

-- Row Level Security
alter table public.sensor_readings enable row level security;
alter table public.commands        enable row level security;

-- Anon key: used by ESP32 + Next.js client. Restrict to insert + select on the columns it needs.
create policy "anon insert sensor_readings"
  on public.sensor_readings for insert to anon with check (true);

create policy "anon select sensor_readings"
  on public.sensor_readings for select to anon using (true);

create policy "anon insert commands"
  on public.commands for insert to anon with check (true);

create policy "anon update commands"
  on public.commands for update to anon using (true) with check (true);

create policy "anon select commands"
  on public.commands for select to anon using (true);

-- Realtime: enable for both tables (Dashboard → Supabase WebSocket subscription)
alter publication supabase_realtime add table public.sensor_readings;
alter publication supabase_realtime add table public.commands;
```

> For a real deployment, swap the `anon` policies for an authenticated role and have the ESP32 use a **service_role** key (never expose to the browser) while the dashboard uses the anon key behind Supabase Auth. Keep it permissive for now and lock down before going public.

---

## ESP32 firmware

### 1. Add config (already partially in `pass_supa.text`)

Move out of the plaintext file into `include/config.h`:

```cpp
// include/supabase_config.h
#pragma once
#define SUPABASE_URL       "https://YOUR-PROJECT.supabase.co"
#define SUPABASE_ANON_KEY  "eyJhbGciOi..."     // anon key from Supabase settings
#define SUPABASE_PUSH_INTERVAL_MS  15000UL     // 15s sensor batch flush
#define SUPABASE_POLL_INTERVAL_MS  5000UL      // 5s command poll
```

### 2. `src/communication/supabase.h`

```cpp
#pragma once
#include <Arduino.h>
#include <vector>

struct SensorRow {
    String   deviceId;
    String   recordedAtIso;   // ISO 8601 UTC, e.g. "2026-08-29T13:24:18Z"
    String   payloadJson;     // pre-serialized JSON object string, no trailing comma
};

struct SupabaseCommand {
    long     id;
    String   deviceId;
    String   topic;
    String   payloadJson;     // pre-serialized
};

class SupabaseClient {
public:
    void begin();                                   // call once in setup()
    void maintain();                                // call every loop()

    // Queue rows from local PicoMQTT; flushed on the push interval.
    void enqueueReading(const SensorRow& row);

    // For debugging / manual flush.
    bool flushNow();

private:
    std::vector<SensorRow>   _queue;
    unsigned long           _lastPush = 0;
    unsigned long           _lastPoll = 0;
    long                    _lastSeenCommandId = 0;

    bool pushBatch();                              // POST /rest/v1/sensor_readings
    bool pollCommands();                           // GET  /rest/v1/commands
    void markCommandDone(long id);
    void markCommandFailed(long id, const String& reason);
    void forwardToLocalMqtt(const SupabaseCommand& cmd);
};
```

### 3. `src/communication/supabase.cpp` (skeleton)

```cpp
#include "supabase.h"
#include "supabase_config.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "mqtt_broker_pico.h"   // for forwardToLocalMqtt()

static WiFiClientSecure _tls;
static HTTPClient       _https;

extern PicoMQTTBroker   mqttBroker;   // defined in main.cpp

void SupabaseClient::begin() {
    _tls.setInsecure();   // OK for now; replace with setCACert(SUPABASE_CA) for production
    // Pre-fetch the latest command id so we only pick up new ones after a reboot
    _lastSeenCommandId = 0;   // set to 0 on boot; on restart you may replay; or persist in NVS
}

void SupabaseClient::maintain() {
    unsigned long now = millis();
    if (now - _lastPush >= SUPABASE_PUSH_INTERVAL_MS || (_queue.size() >= 32)) {
        _lastPush = now;
        if (!_queue.empty()) pushBatch();
    }
    if (now - _lastPoll >= SUPABASE_POLL_INTERVAL_MS) {
        _lastPoll = now;
        pollCommands();
    }
}

void SupabaseClient::enqueueReading(const SensorRow& row) {
    if (_queue.size() < 512) _queue.push_back(row);
    // else: drop and increment a counter; consider flushing earlier under load
}

bool SupabaseClient::pushBatch() {
    if (_queue.empty()) return true;

    // Build a JSON array body
    DynamicJsonDocument doc(16 * 1024);
    JsonArray arr = doc.to<JsonArray>();
    for (auto& r : _queue) {
        JsonObject o = arr.createNestedObject();
        o["device_id"]   = r.deviceId;
        o["recorded_at"] = r.recordedAtIso;
        DynamicJsonDocument p(1024);
        if (deserializeJson(p, r.payloadJson) == DeserializationError::Ok) {
            o["payload"] = p.as<JsonVariant>();
        } else {
            o["payload"] = r.payloadJson;   // fallback: store as raw string
        }
    }
    String body;
    serializeJson(doc, body);

    String url = String(SUPABASE_URL) + "/rest/v1/sensor_readings";
    _https.begin(_tls, url);
    _https.addHeader("Content-Type", "application/json");
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", "Bearer " String(SUPABASE_ANON_KEY));
    _https.addHeader("Prefer", "return=minimal");

    int code = _https.POST(body);
    _https.end();

    if (code >= 200 && code < 300) {
        _queue.clear();
        return true;
    }
    Serial.printf("Supabase push failed: HTTP %d\n", code);
    return false;
}

bool SupabaseClient::pollCommands() {
    // Fetch up to 25 pending commands newer than the last one we processed
    String url = String(SUPABASE_URL) + "/rest/v1/commands"
                 "?status=eq.pending&order=id.asc&limit=25";
    if (_lastSeenCommandId > 0) {
        url += "&id=gt." + String(_lastSeenCommandId);
    }

    _https.begin(_tls, url);
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", "Bearer " String(SUPABASE_ANON_KEY));

    int code = _https.GET();
    String body;
    if (code == 200) body = _https.getString();
    _https.end();

    if (code != 200) {
        Serial.printf("Supabase poll failed: HTTP %d\n", code);
        return false;
    }

    DynamicJsonDocument doc(8 * 1024);
    if (deserializeJson(doc, body) != DeserializationError::Ok) return false;

    bool any = false;
    for (JsonObject o : doc.as<JsonArray>()) {
        SupabaseCommand c;
        c.id          = o["id"]        | 0L;
        c.deviceId    = o["device_id"] | "";
        c.topic       = o["topic"]     | "";
        String p      = o["payload"]   | "{}";
        // payload may come back as object or string depending on JSONB
        if (o["payload"].is<JsonObject>()) {
            DynamicJsonDocument tmp(512);
            tmp.set(o["payload"].as<JsonVariant>());
            serializeJson(tmp, c.payloadJson);
        } else {
            c.payloadJson = p;
        }
        forwardToLocalMqtt(c);
        markCommandDone(c.id);
        _lastSeenCommandId = c.id;
        any = true;
    }
    return any;
}

void SupabaseClient::markCommandDone(long id) {
    String url = String(SUPABASE_URL) + "/rest/v1/commands?id=eq." + String(id);
    _https.begin(_tls, url);
    _https.addHeader("Content-Type", "application/json");
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", "Bearer " String(SUPABASE_ANON_KEY));
    _https.addHeader("Prefer", "return=minimal");
    String body = "{\"status\":\"done\",\"acked_at\":\"" + isoUtcNow() + "\"}";
    int code = _https.PATCH(body);
    _https.end();
    if (code < 200 || code >= 300) {
        Serial.printf("Supabase markDone failed: HTTP %d\n", code);
    }
}

void SupabaseClient::markCommandFailed(long id, const String& reason) {
    String url = String(SUPABASE_URL) + "/rest/v1/commands?id=eq." + String(id);
    _https.begin(_tls, url);
    _https.addHeader("Content-Type", "application/json");
    _https.addHeader("apikey", SUPABASE_ANON_KEY);
    _https.addHeader("Authorization", "Bearer " String(SUPABASE_ANON_KEY));
    _https.addHeader("Prefer", "return=minimal");
    String body = "{\"status\":\"failed\",\"acked_at\":\"" + isoUtcNow() + "\"}";
    int code = _https.PATCH(body);
    _https.end();
    Serial.printf("Command %ld failed: %s (HTTP %d)\n", id, reason.c_str(), code);
}

void SupabaseClient::forwardToLocalMqtt(const SupabaseCommand& cmd) {
    if (!mqttBroker.isRunning()) return;
    if (!mqttBroker.publishRaw(cmd.topic, cmd.payloadJson, false)) {
        markCommandFailed(cmd.id, "local mqtt publish failed");
    }
}

static String isoUtcNow() {
    time_t t; time(&t);
    struct tm tm;
    gmtime_r(&t, &tm);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return String(buf);
}
```

You'll need a `publishRaw(topic, payload, retained)` method on `PicoMQTTBroker` (one-liner wrapper over the existing publish).

### 4. Hook it into `main.cpp`

```cpp
#include "communication/supabase.h"
static SupabaseClient supabase;

void setup() {
    // ... existing init ...
    supabase.begin();
}

void loop() {
    // ... existing handlers ...
    supabase.maintain();
}
```

### 5. Enqueue from `data_processor.cpp`

Wherever you currently log a reading to SD, also enqueue it:

```cpp
SensorRow r;
r.deviceId      = data.deviceId;
r.recordedAtIso = isoUtcNow();
r.payloadJson   = serializeSensor(data);   // existing helper
supabase.enqueueReading(r);
```

---

## Next.js dashboard (Vercel)

`app/lib/supabase.ts`:

```ts
import { createClient } from '@supabase/supabase-js'

export const supabase = createClient(
  process.env.NEXT_PUBLIC_SUPABASE_URL!,
  process.env.NEXT_PUBLIC_SUPABASE_ANON_KEY!
)
```

Live sensor feed (Realtime → free WebSockets hosted by Supabase):

```ts
'use client'
import { useEffect, useState } from 'react'
import { supabase } from '@/lib/supabase'

export function useSensorReadings(deviceId: string) {
  const [rows, setRows] = useState<any[]>([])
  useEffect(() => {
    const fetchInitial = async () => {
      const { data } = await supabase
        .from('sensor_readings')
        .select('*')
        .eq('device_id', deviceId)
        .order('recorded_at', { ascending: false })
        .limit(50)
      if (data) setRows(data)
    }
    fetchInitial()

    const channel = supabase
      .channel(`sensors:${deviceId}`)
      .on('postgres_changes',
          { event: 'INSERT', schema: 'public', table: 'sensor_readings',
            filter: `device_id=eq.${deviceId}` },
          (payload) => setRows((prev) => [payload.new, ...prev].slice(0, 200)))
      .subscribe()

    return () => { supabase.removeChannel(channel) }
  }, [deviceId])
  return rows
}
```

Send a command (dashboard → Supabase → polled by ESP32):

```ts
// app/api/relay/route.ts
import { NextResponse } from 'next/server'
import { supabase } from '@/lib/supabase'

export async function POST(req: Request) {
  const { deviceId, topic, payload } = await req.json()
  const { error } = await supabase.from('commands').insert({
    device_id: deviceId, topic, payload, status: 'pending',
  })
  if (error) return NextResponse.json({ error }, { status: 500 })
  return NextResponse.json({ ok: true })
}
```

> The browser never has to hold an MQTT socket. Realtime is push; commands are write-and-poll. The ESP32 does the transport work.

---

## Secrets hygiene

- `pass_supa.text` in the repo root must be in `.gitignore` (it currently is in the open tabs — verify it's ignored). Use it only as a working scratch pad, never commit it.
- For production, move the anon key into a build flag `-DSUPABASE_ANON_KEY=\"...\"` in `platformio.ini` under `[env:esp32dev] build_flags` so it isn't checked into source.
- Lock down RLS policies before exposing the project URL publicly.

---

## Why no WebSockets on the ESP32

Supabase Realtime is WebSocket-based but needs a persistent, authenticated connection with heartbeat and JWT refresh. That competes with PicoMQTT, FTP, and `WiFiClientSecure` for the limited RAM of an AI-Thinker ESP32-CAM and is the #1 source of mysterious reboots on that board. The REST + poll split above uses ~6 KB of heap per request and reconnects cleanly on failure.

Add HiveMQ Cloud later only if you find 5s command latency unacceptable.
