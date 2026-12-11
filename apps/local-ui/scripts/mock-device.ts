// Fake ESP32 for UI development: `pnpm mock`, then `pnpm dev` (Vite proxies /ws here).
// After `pnpm build`, http://localhost:8787/ serves the exact gzipped page and CSP the
// firmware embeds, so the production artifact can be checked without hardware.
// Speaks the real protocol, enforces auth and the 1 s failsafe. Credentials from MOCK_USER / MOCK_PASS (defaults admin / test-pass-1, dev only).

import { existsSync, readFileSync } from "node:fs";
import { createServer } from "node:http";
import {
  type DeviceFrame,
  decodeClientFrame,
  encodeFrame,
  FAILSAFE_TIMEOUT_MS,
  JOY_MAX,
  LDR_MAX,
  type Mode,
} from "@solar/protocol";
import { WebSocketServer } from "ws";

const USER = process.env.MOCK_USER ?? "admin";
const PASS = process.env.MOCK_PASS ?? "test-pass-1";
const PORT = 8787;
const MAX_DEG_PER_S = 60;

const fw = new URL("../dist-firmware/", import.meta.url);
const http = createServer((req, res) => {
  const page = new URL("index.html.gz", fw);
  if (req.method !== "GET" || req.url !== "/" || !existsSync(page)) {
    res.writeHead(404).end("run pnpm build first");
    return;
  }
  // Same headers as firmware/src/net.cpp.
  res.writeHead(200, {
    "Content-Type": "text/html",
    "Content-Encoding": "gzip",
    "Cache-Control": "no-cache",
    "Content-Security-Policy": readFileSync(new URL("csp.txt", fw), "utf8"),
    "X-Content-Type-Options": "nosniff",
    "Referrer-Policy": "no-referrer",
  });
  res.end(readFileSync(page));
});
const wss = new WebSocketServer({ server: http, path: "/ws" });
http.listen(PORT, () =>
  console.log(`mock device on http://localhost:${PORT}/ (ws /ws), user ${USER}`),
);

let pan = 90;
let tilt = 45;
let mode: Mode = "auto";
let loc: { lat?: number; lon?: number } = {};

wss.on("connection", (ws) => {
  let authed = false;
  let joy = { x: 0, y: 0 };
  let lastFrame = 0;
  const send = (f: DeviceFrame) => ws.send(encodeFrame(f));

  let admin = false;
  ws.on("message", (data: Buffer) => {
    const r = decodeClientFrame(data);
    if (!r.ok) return;
    const f = r.frame;
    if (f.t === "auth") {
      if (f.user === USER && f.pass === PASS) {
        authed = admin = true;
        send({ t: "hello", role: "admin" });
      } else {
        send({ t: "denied" });
        ws.close();
      }
      return;
    }
    if (f.t === "view") {
      authed = true;
      send({ t: "hello", role: admin ? "admin" : "viewer" });
      return;
    }
    if (!authed || !admin) return;
    if (f.t === "mode") {
      mode = f.m;
      joy = { x: 0, y: 0 };
      return;
    }
    if (f.t === "loc") {
      loc = { lat: f.lat, lon: f.lon };
      return;
    }
    lastFrame = Date.now();
    if (f.t === "joy") joy = { x: f.x, y: f.y };
  });

  // Fake sun at (pan 120, tilt 50): LDRs on the side facing it read brighter.
  const SUN = { pan: 120, tilt: 50 };
  const ldrs = (): [number, number, number, number] => {
    const dx = Math.max(-1, Math.min(1, (SUN.pan - pan) / 30));
    const dy = Math.max(-1, Math.min(1, (SUN.tilt - tilt) / 30));
    const base = 2200;
    const n = () => Math.round(Math.random() * 20);
    return [
      Math.round(base * (1 - 0.4 * dx + 0.4 * dy)) + n(),
      Math.round(base * (1 + 0.4 * dx + 0.4 * dy)) + n(),
      Math.round(base * (1 - 0.4 * dx - 0.4 * dy)) + n(),
      Math.round(base * (1 + 0.4 * dx - 0.4 * dy)) + n(),
    ].map((v) => Math.max(0, Math.min(LDR_MAX, v))) as [number, number, number, number];
  };

  const control = setInterval(() => {
    const dt = 0.02;
    let cmd = joy;
    let rate = MAX_DEG_PER_S;
    if (mode === "auto") {
      const [tl, tr, bl, br] = ldrs();
      const axis = (a: number, b: number) => {
        const e = (a - b) / (a + b || 1);
        return Math.abs(e) < 0.06 ? 0 : Math.max(-1, Math.min(1, e / 0.25)) * JOY_MAX;
      };
      cmd = { x: axis(tr + br, tl + bl), y: axis(tl + tr, bl + br) };
      rate = 15;
    } else if (Date.now() - lastFrame > FAILSAFE_TIMEOUT_MS) cmd = joy = { x: 0, y: 0 };
    pan = Math.min(180, Math.max(0, pan + (cmd.x / JOY_MAX) * rate * dt));
    tilt = Math.min(180, Math.max(0, tilt + (cmd.y / JOY_MAX) * rate * dt));
  }, 20);

  const tel = setInterval(() => {
    if (!authed) return;
    const aim =
      Math.cos(((pan - SUN.pan) * Math.PI) / 180) * Math.cos(((tilt - SUN.tilt) * Math.PI) / 180);
    const v = 12 + 8 * Math.max(0, aim) + Math.random() * 0.2;
    const i = 1.2 * Math.max(0, aim) ** 2 + Math.random() * 0.02;
    if (!admin) {
      send({ t: "tel", v, ...loc });
      return;
    }
    send({
      t: "tel",
      v,
      i,
      p: v * i,
      pan,
      tilt,
      rssi: -55 - Math.round(Math.random() * 10),
      mode,
      ldr: ldrs(),
      pitch: tilt - 90 + Math.random() * 0.5,
      roll: Math.random() * 0.5,
      chip: 47 + Math.random(),
      air: 29 + Math.random() * 0.3,
      ip: "192.168.4.1",
      ...loc,
    });
  }, 500);

  ws.on("close", () => {
    clearInterval(control);
    clearInterval(tel);
  });
});
