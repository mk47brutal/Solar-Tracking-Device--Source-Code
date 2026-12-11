# Decisions

Short records. Newest last. Each: what, why, consequences.

## 001 Monorepo: pnpm workspaces + Turborepo

`packages/protocol` is the single source of truth for frames and rates. Firmware mirrors it by hand in
`firmware/lib/core/src/protocol.h`; the Unity tests decode bytes produced by the TS encoder so drift shows up.

## 002 Joystick axes are integers in permille (-1000..1000)

Integers keep joy frames at ~16 bytes and let the firmware decoder skip float parsing on the hot path.
`toAxis()` converts the UI's normalized -1..1. The schema rejects non-integers and out-of-range values.

## 003 Joystick is a rate command

Axis deflection sets angular speed (max 60 deg/s), integrated in the 50 Hz control loop and clamped to 0..180.
Releasing the stick (or losing the link) holds position instead of snapping back.

## 004 Failsafe: 1 s, fed only by valid joy/ping frames

The device zeroes motion when no valid joy or ping arrives for 1000 ms, and starts tripped until the first frame.
Clients send `ping` every 250 ms while connected, so an idle but connected UI does not trip it.
Uses unsigned wrap-safe arithmetic on `millis()`.

## 005 Firmware decoder is strict

Unknown keys, unknown `t`, trailing bytes, or truncated input are rejected, matching the Zod schemas.
Clients cannot send `tel`.

## 006 Sensors on ADC1 only

ADC2 is unusable while Wi-Fi is active. Pins in `firmware/include/pins.h`.

## 007 Shared state between tasks is lock-free atomics

The control task never takes a mutex or waits on a queue, so a stalled net task cannot stall the servos.

## 008 Local auth is a PIN frame; cloud auth is the session cookie

Local transports send `{t:"auth",pin}` first; the device answers `hello` (with role) or `denied` and closes.
Joy frames before `hello` are ignored. Cloud skips `auth`: the API checks the cookie on upgrade and sends `hello`.
The PIN crosses the local link in clear text (plain `ws://` on the device AP); acceptable for a LAN/AP device, not
for anything routed.

## 009 Transport implementations live in `packages/transport`

`FrameTransport` implements `Transport` over a byte `Link`; WebSocket, Cloud and Web Bluetooth only differ in how the
Link is built. `JoyPump` owns rate limiting (20 Hz while deflected, one zero frame on release, ping every 250 ms
while centered), so every UI gets the same failsafe behaviour. Viewers never start the pump.

## 010 BLE uses one custom GATT service with RX (write) and TX (notify)

Same MessagePack frames as WebSocket. UUIDs in `packages/protocol/src/frames.ts`.

## 011 `zod/mini` in the protocol package

The full Zod build put local-ui at 52 KB gzip against a 60 KB budget; `zod/mini` brought it to 34.5 KB.
Server code uses the same schemas, so there is one source of truth.

## 012 local-ui typechecks with TypeScript 6

svelte-check needs the TypeScript JS API, which TypeScript 7 does not ship. Other packages use TypeScript 7.
Revisit when svelte-check supports 7.

## 013 Net task owns all connection state; library callbacks only enqueue

AsyncTCP, NimBLE and the cloud client call back on different tasks. Each callback copies the frame (max 64 bytes)
into one FreeRTOS queue; the net task (core 0) is the only code that touches `net::Router`. Data frames are dropped
if the queue is full (the failsafe covers it); connect/disconnect wait up to 50 ms.

## 014 One controller at a time

`net::Router` gives control to the client that sends joy while nobody else is actively steering (deflected stick and
frames within the failsafe window). Only the holder's frames feed the failsafe, so another client's pings cannot keep
a vanished holder's last command alive. When the holder disconnects, motion is zeroed immediately.

## 015 Local login: username + password, with lockout

Local transports send `{t:"auth",user,pass}` (user 1..32, password 8..64 chars). Both are compared in constant
time on every attempt, so timing does not reveal a correct username. 5 consecutive failures (any client) lock local
login for 30 s. Credentials come from the gitignored `firmware/include/secrets.h` (template:
`secrets.example.h`); provisioning into NVS is not built yet. Supersedes the PIN in 008.

## 016 Local UI is one inline, gzipped page with a hash-based CSP

`embed-firmware.ts` inlines JS and CSS into `index.html`, gzips it into `firmware/include/local_ui.h` (committed so
the firmware builds without Node) and computes `script-src`/`style-src` hashes. `default-src 'none'`,
`connect-src 'self'`. `pnpm mock` serves the same bytes and headers for testing without hardware.

## 017 Cloud link contract (for the API)

Outbound `wss://SOLAR_CLOUD_HOST/v1/device/ws`, subprotocol `solar.v1`, header `Authorization: Bearer <device token>`,
TLS verified against a pinned root CA (no CA configured means no cloud connection, never unverified TLS).
The device treats the link as pre-authenticated, sends `hello` on connect, accepts `joy`/`ping` relayed from admin
dashboards, and sends `tel` at 2 Hz. The Durable Object must enforce roles; the device cannot tell users apart.

## 018 Wi-Fi modem sleep off

`WiFi.setSleep(false)`: modem sleep adds 100+ ms latency to joystick frames. Costs roughly 100 mA more.

## 019 One UI, three targets: device page, hosted PWA, Android app

`apps/local-ui` builds with `__TARGET__` constant-folded, so each bundle contains only its own code:

- **device** (`dist/`, embedded in firmware): same-origin `ws://`, plus Web Bluetooth where the browser has it.
- **pwa** (`dist-pwa/`, host on HTTPS, e.g. Cloudflare Pages; `_headers` included): installable, works offline,
  Bluetooth only. Browsers block `ws://` from HTTPS pages and only install PWAs from secure origins, so the
  tracker's own HTTP page cannot be the PWA. The Cloud transport will be added here once the API exists.
- **app** (`dist-app/` → `apps/mobile`, Capacitor): Wi-Fi to a user-set address (validated, remembered) and BLE via
  `@capacitor-community/bluetooth-le`, because Android WebView has no Web Bluetooth.

`src/lib/platform.ts` is the only place that branches on target.

## 020 Android app loads over `http://localhost` with cleartext allowed

`androidScheme: "http"` and `cleartext: true` so the app can open `ws://<tracker>` on a LAN or the tracker's AP;
from an `https` origin the WebView would block it as mixed content. Bluetooth scanning is declared
`neverForLocation`; location permission is only requested on Android 11 and older.

## 021 Viewers need no password; admins log in on a fresh connection

`{t:"view"}` gives role `viewer` without credentials and never counts toward the login lockout. Viewers receive a
reduced `tel` frame (`v`, `lat`, `lon` only), encoded separately by the device, so the extra fields never leave it.
Only admins may send `joy`, `mode`, `loc`. The UI starts every visitor as a viewer; the small Admin button opens a
new connection with `auth`, and falls back to viewing if the password is wrong. Supersedes "connect with password"
in 015 for the UI; the device side of 015 (constant-time compare, lockout) is unchanged.

## 022 Auto tracking is a rate command from four LDRs

`tracker.h` turns the LDR imbalance into the same −1000..1000 axis units as the joystick, so auto and manual share
`stepAngle()` and the 0..180° limits. Deadband 6%, full speed at 25% imbalance, auto max 15 °/s. Below `darkTotal`
it holds position (night, heavy cloud). Auto ignores the joystick and the failsafe; manual is unchanged (003, 004).
Mode and location persist in NVS (`solar` namespace). Default mode is auto, so a power cut resumes tracking.

## 023 Telemetry fields are optional

Everything but `v` is optional in `TelemetryFrame`. The device omits fields for hardware that is not fitted (no
MPU6050, no working chip sensor) and a location never set, rather than sending sentinel values. The admin frame
has 16 fields, so the firmware writes a map16 header. The MPU6050 is read with raw I2C registers (no library).

## 024 The PC app is the viewer server

`apps/desktop` is Electron around `server.mjs`: it serves the exact device page (`dist-firmware`, same CSP) on
port 8080 to the whole LAN and relays `/ws` byte-for-byte to the tracker. The tracker still does all auth and
role filtering; the relay adds none and trusts none. The tracker address is changed only from the PC itself
(`/settings` is loopback-only). Reaching the tracker from the PC needs the tracker on the same router (STA,
`SOLAR_STA_SSID` in `secrets.h`) or the PC on the tracker's AP. Ships as a portable exe (`pnpm --filter
@solar/desktop exe`).

## 025 Firmware tests run on the board too

No host C++ compiler on the Windows dev machine, so the Unity tests also build for `esp32dev`
(`pio test -e esp32dev`): `runAllTests()` is called from `setup()` under `ARDUINO`, from `main()` otherwise.
