// Display helpers. Missing values render as an en dash, never as a made-up number.
import { LDR_MAX, type Telemetry } from "@solar/protocol";
import type { Sample } from "./session.svelte";

export const DASH = "–";

export const fmt = (n: number | undefined, digits: number): string =>
  n === undefined || !Number.isFinite(n) ? DASH : n.toFixed(digits);

export const coord = (n: number | undefined, pos: string, neg: string): string =>
  n === undefined ? DASH : `${Math.abs(n).toFixed(4)}° ${n >= 0 ? pos : neg}`;

export type Level = "ok" | "warn" | "bad" | "off";

export function signal(rssi: number | undefined): { text: string; level: Level } {
  if (rssi === undefined) return { text: DASH, level: "off" };
  if (rssi === 0) return { text: "Not on a router", level: "off" };
  if (rssi >= -55) return { text: "Excellent", level: "ok" };
  if (rssi >= -67) return { text: "Good", level: "ok" };
  if (rssi >= -75) return { text: "Fair", level: "warn" };
  return { text: "Weak", level: "bad" };
}

export function ago(ms: number): string {
  const s = Math.max(0, Math.round(ms / 1000));
  if (s < 60) return `${s} s ago`;
  const m = Math.round(s / 60);
  return m < 60 ? `${m} min ago` : `${Math.round(m / 60)} h ago`;
}

export const clock = (t: number): string =>
  new Date(t).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" });

/** Same maths as the firmware (tracker.h): darkness threshold and per-axis imbalance. */
export const DARK_TOTAL = 400;
export const DEADBAND = 0.06;

export type Light = { dark: boolean; x: number; y: number; error: number };

export function light(ldr: Telemetry["ldr"]): Light | undefined {
  if (!ldr) return undefined;
  const c = (v: number) => Math.min(v, LDR_MAX);
  const [tl, tr, bl, br] = [c(ldr[0]), c(ldr[1]), c(ldr[2]), c(ldr[3])];
  const total = tl + tr + bl + br;
  const axis = (a: number, b: number) => (a + b > 0 ? (a - b) / (a + b) : 0);
  const x = axis(tr + br, tl + bl);
  const y = axis(tl + tr, bl + br);
  return { dark: total < DARK_TOTAL, x, y, error: Math.max(Math.abs(x), Math.abs(y)) };
}

/** Whether a servo angle changed in the last couple of frames. */
export function moving(history: readonly Sample[], key: "pan" | "tilt"): boolean | undefined {
  const n = history.length;
  if (n < 2) return undefined;
  const a = history[n - 1]?.tel[key];
  const b = history[Math.max(0, n - 3)]?.tel[key];
  if (a === undefined || b === undefined) return undefined;
  return Math.abs(a - b) > 0.4;
}

/** Peak, average and energy (Wh) over the samples we have. Gaps over 5 s are not counted. */
export function powerStats(history: readonly Sample[]) {
  let peak: number | undefined;
  let sum = 0;
  let count = 0;
  let wh = 0;
  for (let k = 0; k < history.length; k++) {
    const s = history[k];
    const p = s?.tel.p;
    if (s === undefined || p === undefined) continue;
    peak = peak === undefined ? p : Math.max(peak, p);
    sum += p;
    count++;
    const prev = history[k - 1];
    if (prev?.tel.p !== undefined) {
      const dt = (s.t - prev.t) / 1000;
      if (dt > 0 && dt < 5) wh += ((p + prev.tel.p) / 2) * (dt / 3600);
    }
  }
  return { peak, avg: count ? sum / count : undefined, wh: count ? wh : undefined };
}
