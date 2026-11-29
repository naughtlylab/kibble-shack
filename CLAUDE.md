# Kibble Shack

Automated cat feeder. A 3D-printed chassis holds a kibble reservoir that feeds an auger screw. A high-torque 360° continuous-rotation servo turns the auger. An ESP32 runs the firmware and serves a web UI on the local network. First-time Wi-Fi setup is done over Bluetooth LE.

## Repository layout

| Path | What it is |
|---|---|
| `src/` | ESP32 firmware (PlatformIO, Arduino framework, C++17) |
| `src/hardware/` | Hardware setup: pin assignments (`Pins.h`) and low-level device drivers (`ContinuousServoController`). No feeding rules here |
| `src/feeder/` | Feeder logic: `FeederService` (queue, state machine, safety limits, settings) `FeedScheduler` (daily meal slots), `FeedEvent` (typed events) and `FeedHistory` (RAM log). Talks to hardware only through the drivers in `src/hardware/` |
| `src/clock/` | `ClockService`: NTP wall-clock time and the stored time zone |
| `src/pageHandlers/` | One class per HTTP/WebSocket route group, each derived from `BasePageHandler` |
| `frontend/` | Device web UI: Preact, `@preact/signals`, Tailwind v4, TypeScript. Builds gzipped files into `data/` |
| `data/` | LittleFS image served by the ESP32. **Build output, do not edit by hand** |
| `pages/` | BLE provisioning page (Lit + Web Bluetooth), hosted on GitHub Pages from `docs/` |
| `docs/` | GitHub Pages output for `pages/`. **Build output** |

## Commands

```sh
pio run                      # compile firmware
pio run -t upload            # flash firmware (/dev/ttyUSB0)
pio run -t uploadfs          # flash data/ to LittleFS
pio device monitor           # serial log, 115200 baud, exception decoder on
cd frontend && npm run build # tsc -b + vite build -> ../data
cd frontend && npm run dev   # UI dev server; proxies /api and /ws to DEVICE_URL (default http://kibbleshack.local)
cd pages && npm run build    # vite build -> ../docs (GitHub Pages); never point it at ../data
```

After changing firmware, `pio run` must succeed. After changing the frontend, `npm run build` (which type-checks) must succeed.

## Hardware constraints

- **Board:** ESP32 DevKit (`esp32dev`), partition table `huge_app.csv`, LittleFS.
- **Servo:** 360° continuous-rotation servo, signal on **GPIO 13** (`Pins::kServo`), 50 Hz, 500–2500 µs pulses. The pulse sets speed and direction, not position. There is **no position feedback**.
- **Stop point:** the neutral pulse varies from servo to servo and drifts, so `90` may still creep. Store a calibrated stop value in NVS, and **detach the servo signal when idle** so it can't creep or hum.
- **Power:** the servo has its own 5–6 V supply, with ground shared with the ESP32. Never power the servo from the ESP32's 5 V/3.3 V pins. Put a bulk capacitor (470–1000 µF) near the servo. A stalled auger draws high current, so firmware must assume brown-outs and resets can happen in the middle of a dispense.
- **Reset button:** the DevKit's BOOT button (GPIO 0, `Pins::kResetButton`). Holding it 5 s while running forgets the Wi-Fi settings (clears the `network` namespace) and restarts into BLE setup. Feeder settings, schedule and clock are kept. Holding it during power-on or reset enters the ROM flashing mode instead, so it can only be used after boot.
- **Sensors:** none yet. Portions are given in **grams** and converted to forward run time using a hand-calibrated `gramsPerSecond`. Safety limits stay in motor time (ms), so a wrong calibration can't defeat them. The rate depends on `feedSpeed`, the pulse settings, the stop point and the kibble, so **recalibrate after changing any of them or switching food**. The design must let a sensor-based strategy be added later (auger turn counter, bowl load cell, reservoir level) without rewriting the feeder logic.

## Firmware architecture rules

- **Only one thing moves the motor.** All dispensing goes through `FeederService` (`src/feeder/`), which owns `ContinuousServoController`. HTTP handlers, the scheduler and buttons *request* a feed and never call the servo directly.
- **Web handlers never do the work themselves.** ESPAsyncWebServer callbacks run on the `async_tcp` task, not in `loop()`. A handler checks its input, puts a command on a FreeRTOS queue (or another thread-safe hand-off), and replies immediately with `202 Accepted`. The feeder service drains the queue from `loop()`. Never block or `delay()` inside a handler.
- **New hardware goes in `src/hardware/`:** add its pin to `Pins.h` and keep the driver free of feeding policy. Policy (limits, timing, scheduling) goes in `src/feeder/`.
- **Non-blocking `loop()`.** Use `millis()`-based state machines. Do not add `delay()` calls in the feeding path.
- **Feeder state machine:** `Idle → Dispensing ↔ Reversing → Idle`. Dispense in pulses (run forward for `pulseForwardMs`, then reverse for `pulseReverseMs`) to reduce jams, because jams can't be detected without a sensor. Only forward time counts as dispensed. Add a `Fault` state when sensors arrive. Only one motion can be queued or running at a time: further requests get `busy`, and a stop cancels the queued one.
- **Safety limits, enforced in firmware, not the UI:**
  - a hard cap on any single continuous run (reject or truncate anything longer)
  - no grams-based feed until calibrated (`not_calibrated`)
  - a daily maximum of grams or seconds dispensed, which manual feeds also count against. This is a rolling 24 h window in hourly buckets. Usage while the clock is synced is saved to NVS (`feeder/usage24h`, one write per feed), so it survives reboots. Saved usage counts in full until the clock syncs again, because its age is unknown. Usage before the first sync is RAM-only
  - a minimum interval between feeds
  - the daily limit can be lifted deliberately with a usage reset; it's recorded in `FeedHistory` and emitted as `usage_reset`, and the UI asks for confirmation
  - the one exception: calibration runs go into a cup, not the bowl, so they skip the daily limit and minimum interval but still obey `maxRunMs`
  - the servo is stopped and detached at boot, before Wi-Fi or BLE start
  - a safety net that stops the motor after `kHardMaxActiveMs` of continuous activity, whatever the settings
- **Missed meals are skipped, never caught up.** A slot fires once per local day, up to `kLateToleranceMinutes` (2) after its time, so a busy motor or a reboot in that minute doesn't lose it. Past that, or if the device was off, rebooting or had no synced clock, the meal is skipped and reported as `feed_missed` (`reason: "late"`). A slot that a limit refuses (`too_soon`, `daily_limit`, `not_calibrated`, ...) is also skipped with that reason, not retried. Each slot saves the date it last ran or was skipped (`lastRunDate`, in NVS), so a reboot can never feed it twice in a day. A slot created, moved or enabled after its time today starts tomorrow.
- **Time:** `ClockService` runs NTP via `configTzTime()` (pool.ntp.org, time.google.com) with a POSIX TZ string stored in NVS (default `UTC0`). There is no RTC, so after every boot the clock is unknown until the first sync: anything date-based must check `isValid()`, and the scheduler does nothing until then. Read the wall clock outside `portENTER_CRITICAL` sections, because it may block.
- **Persistence:** NVS through `ConfigurationManager`. Use one namespace per concern: `network` (ssid, password, hostname), `feeder` (settings, `usage24h` blob), `schedule` (`slots` blob, versioned), `clock` (`tz`). Fixed-layout structs are stored as blobs with `getBytes`/`putBytes`; bump the version when a layout changes. NVS keys are at most 15 characters. Keep frequently changing data (feed history) in a RAM ring buffer. Write to flash only on config changes and at most once per feed, never per tick, to limit flash wear. Do NVS writes from the loop task: handlers set a dirty flag.
- **API shape:** REST JSON under `/api/*`, and push events over WebSocket `/ws` as `{"event": "...", ...}` (`feed_started`, `feed_done`, `feed_missed`, `fault`). `GET` requests must not move the motor. Build JSON with ArduinoJson rather than string concatenation.
- **Provisioning:** if NVS has no network credentials, the device advertises over BLE as `Kibble Shack`. The page writes `ssid;;;password;;;hostname`. The BLE callback only parses it; the loop task then tries to join Wi-Fi with Bluetooth still up, and reports on the status characteristic: `CONNECTING`, then `OK:<ip>` or `ERROR:INVALID|NO_NETWORK|FAILED` (20 s timeout). Credentials are saved only after a successful connection, followed by a restart 2 s later, so a mistake can simply be retried. Hostnames are mDNS-safe: lowercase letters, digits and hyphens, at most 32. The protocol is documented in `BluetoothProvisioningService.h`; change the firmware and `pages/src/main.js` together. Web Bluetooth needs HTTPS, which is why the provisioning page lives on GitHub Pages rather than on the device.

## Feeder API

| Endpoint | Body | Result |
|---|---|---|
| `GET /api/feeder/status` | | the dashboard snapshot: state, current feed progress in ms and grams (and `slotId` if scheduled), `last24hMs`/`last24hGrams`, `msSinceLastFeed`, `clockSynced`, `nextMeal` (`{slotId, time, grams, tomorrow}` or null), `calibration`, settings |
| `POST /api/feeder/meal` | | dispenses `mealGrams`: `202`, or `409` `not_calibrated`/`busy`/`too_soon`/`daily_limit` |
| `POST /api/feeder/snack` | | dispenses `snackGrams`, same results as meal |
| `POST /api/feeder/dispense` | `{"grams": >0}` | same results as meal |
| `POST /api/feeder/stop` | | `202`, stops at once and cancels a queued feed |
| `POST /api/feeder/usage/reset` | | `202`, clears the rolling 24 h usage (both bucket sets and the `usage24h` blob); `409 busy` while a feed runs or is queued |
| `POST /api/feeder/jog` | `{"speed": -100..100, "durationMs": ≤3000}` | for testing direction; `speed: 0` holds the stop pulse to calibrate it. Skips the minimum interval; forward jogs count toward the daily limit |
| `POST /api/feeder/settings` | any subset of the settings fields | `202` with the merged settings, or `400` with the invalid field |
| `POST /api/feeder/calibration/run` | `{}` or `{"durationMs": ≥3000}` (default 10000) | dispenses for that time with the normal pulse pattern, into a cup |
| `POST /api/feeder/calibration/result` | `{"grams": weight}` | sets `gramsPerSecond` = grams ÷ forward time of the last run; `409` if there's no completed run |

JSON endpoints need `Content-Type: application/json` and a body (send `{}` if there are no fields), or the web server replies `400`. Handlers share `src/pageHandlers/JsonHelpers.h`.

### Schedule and clock

| Endpoint | Body | Result |
|---|---|---|
| `GET /api/schedule` | | `{"clockSynced", "slots": [{"id", "time": "HH:MM", "grams", "enabled", "lastRunDate": "YYYY-MM-DD" \| null}]}`, sorted by time |
| `POST /api/schedule` | `{"time": "HH:MM", "grams": 1-500, "enabled"?: true}` | `201` slot; `409` if full (8 slots) or the time is taken |
| `PUT /api/schedule` | `{"id", "time"?, "grams"?, "enabled"?}` | `200` slot, `404` unknown id |
| `DELETE /api/schedule?id=N` | | `200`, `404` unknown id |
| `GET /api/clock` | | `{"synced", "epoch", "localTime", "timeZone"}` |
| `POST /api/clock` | `{"timeZone": "CET-1CEST,M3.5.0,M10.5.0/3"}` | `202`, applied and saved on the next loop tick |
| `GET /api/history?limit=N` | | newest first: `{"capacity", "entries": [{"seq", "type": "fed"\|"rejected"\|"missed"\|"usage_reset", "time" (local ISO or null), "uptimeMs", "source", "slotId"?, "slotTime"?, "targetMs", "dispensedMs", "grams"?, "stoppedEarly", "reason"?}]}` |

Settings (NVS namespace `feeder`): `stopPulseUs`, `feedSpeed` (sign = dispensing direction), `pulseForwardMs`, `pulseReverseMs`, `gramsPerSecond` (0 = not calibrated; can also be set directly), `mealGrams`, `snackGrams`, `maxRunMs`, `dailyMaxMs`, `minIntervalMs`. Ranges are checked in `FeederService::validate()`.

WebSocket events: `feed_started`, `feed_done` (with `dispensedMs`, `dispensedGrams` once calibrated, `stoppedEarly`), `feed_rejected` (with `reason`), `feed_missed` (with `time`, `grams`, `reason`), `settings_updated`, `usage_reset` (with `clearedMs`, `clearedGrams` once calibrated). Scheduled feeds also carry `slotId`.

**Events flow one way:** `FeederService` and `FeedScheduler` emit typed `FeedEvent`s, and the sink in `main.cpp` records each one in `FeedHistory` and broadcasts `toJson(event)` on `/ws`. Add new event kinds to `FeedEvent`, not as ad-hoc JSON. `FeedHistory` keeps the last 64 completed, rejected and missed feeds (not jogs) and usage resets since boot, in RAM only.

## Frontend rules

- **Layout:** `src/api/` (`request.ts` fetch wrapper, `feeder.ts` one function per endpoint), `src/state.ts` (shared signals and syncing), `src/views/` (one per tab; Setup cards in `views/setup/`), `src/components/` (small shared UI pieces), `src/lib/` (formatting, time-zone presets, `useAction`).
- **State:** device data lives in global signals in `state.ts` (`status`, `schedule`, `history`, `clock`). Views read them; they don't fetch on their own. `startSync()` polls status (every 400 ms while the motor runs, otherwise 5 s, paused when the tab is hidden) and listens on `/ws`, refreshing whatever an event affects. After a mutation, call the matching `refresh*()`.
- **Actions:** wrap button handlers in `useAction` (busy flag, no double submits, failures shown as toasts). Firmware reason codes (`too_soon`, ...) are shown via `describeReason()` in `lib/format.ts`; add new codes there.
- **Tabs** follow the URL hash (`#schedule`, `#history`, `#setup`).
- **App install:** `public/manifest.json` (served as `application/json`; the web server has no MIME type for `.webmanifest`), icons in `public/`, iOS meta tags in `index.html`. The icons are drawn in `public/favicon.svg`; the PNGs (`icon-192`, `icon-512`, `icon-maskable-512` full-bleed with the artwork inside the 80% safe zone, `apple-touch-icon` 180 px) are rendered from it with ImageMagick as 8-bit palette PNGs to stay small. Fixed or top-of-page elements pad with `env(safe-area-inset-*)`, because the app runs full screen.
- Preact function components and Tailwind utility classes, dark zinc palette with amber accents, mobile-first (`max-w-md`).
- `tsconfig` has `erasableSyntaxOnly` enabled: no `enum`, no constructor parameter properties, no namespaces.
- The whole UI is served from the ESP32's LittleFS. Keep the bundle small (about 23 KB gzipped now) and avoid heavy dependencies: icons are inline SVG paths in `components/Icon.tsx`. Vite gzips everything, and the device serves the `.gz` files. `ApiHost` caches `/assets/*` forever (hashed names) and serves `index.html` with `no-cache`, so a newly flashed UI shows up straight away.
- Type the API in `src/types.ts` to match the firmware's JSON exactly.

## Roadmap

1. ~~**Motor foundation:**~~ *(done)* add a `FeederService` with a command queue, the state machine, anti-jam pulses, safety limits, servo detach when idle, and a calibrated stop point. Remove `GET /api/feeder/test`.
2. ~~**Calibration:**~~ *(done)* run the auger for a fixed time, have the user weigh the output, and store the grams-per-second result. Portions are given in grams and converted to run time.
3. ~~**Clock and schedule:**~~ *(done)* add NTP and a time zone setting. Support creating, listing, updating and deleting schedule slots (time, grams, enabled, last-run date), with skip-and-log for missed meals.
4. ~~**Events and history:**~~ *(done)* typed events to WebSocket and a RAM ring-buffer history, `GET /api/history`, and a dashboard-ready `GET /api/feeder/status`.
5. ~~**Web UI:**~~ *(done)* replace the demo with a dashboard: a feed-now button for meals and snacks, a schedule editor, a calibration wizard, history, and device status.
6. ~~**Provisioning polish:**~~ *(done)* the provisioning page builds into `docs/`; the device tests credentials before saving and reports the IP or an error over BLE; holding BOOT for 5 s forgets the Wi-Fi settings.
7. ~~**Installable web app:**~~ *(done, HTTP-only part)* `frontend/public/manifest.json` (`display: "fullscreen"`, `display_override` falling back to `standalone`), icons and iOS meta tags in `frontend/index.html`, and safe-area padding for notched screens. Over plain HTTP: iOS Safari "Add to Home Screen" opens full screen; Android/desktop Chrome only make a shortcut that opens in a tab, unless `http://kibbleshack.local` is listed under `chrome://flags/#unsafely-treat-insecure-origin-as-secure` on that device. **Still open:** pick an HTTPS approach (self-signed cert, reverse proxy with a real cert, or own domain with Let's Encrypt via DNS-01); that also unblocks a service worker, offline support and Web Push (step 9).
8. ~~**Reset the last 24 hours:**~~ *(done)* `POST /api/feeder/usage/reset` (queued, refused while feeding) clears both bucket sets and saves the empty `usage24h` blob; recorded in history and emitted as `usage_reset`. The Home tab's "Last 24 hours" card has a Reset button with a confirmation.
9. **Push notifications:** notify the user even when the browser is closed, for: a skipped scheduled meal (`feed_missed`), the daily limit being reached, an unexpected restart (brown-out or crash, from `esp_reset_reason()`), and later jams and a low reservoir (step 10). Notifications are triggered from the same `FeedEvent` sink as history and `/ws`.
   - **Blocked by HTTPS (see step 7).** Web Push needs a service worker, which browsers only allow on a secure origin with a *trusted* certificate. A self-signed cert on the ESP32 isn't enough. An HTTPS page on GitHub Pages can't call the device's plain-HTTP API (mixed content). Realistic options: a reverse proxy with a real certificate on a home server, or a real domain with a Let's Encrypt cert issued via DNS-01 and local DNS pointing at the device.
   - **Device side of Web Push:** generate a VAPID key pair once and keep it in NVS. Expose `GET /api/push/key` and `POST`/`DELETE /api/push/subscription`, with up to ~5 subscriptions (endpoint, p256dh, auth) in NVS. Sending means encrypting the payload (RFC 8291 aes128gcm: ECDH P-256, HKDF, AES-GCM via mbedtls), signing an ES256 VAPID JWT, and POSTing over TLS to the browser's push service. Drop a subscription when the push service answers 404/410. TLS posts block for seconds and need about 40 KB heap, so send from a separate low-priority FreeRTOS task fed by a queue, never from the loop task.
   - **Simpler alternative that works over HTTP today:** POST plain-text notifications to an [ntfy](https://ntfy.sh) topic (self-hosted or ntfy.sh), Pushover or Telegram, and receive them in that service's phone app. No service worker, encryption or HTTPS on the device is needed. It still runs from the background task. Consider doing this first and Web Push once HTTPS exists.
10. **Sensors (later):** add an auger turn counter for repeatable portions and jam detection, a bowl load cell, and a reservoir level warning.
