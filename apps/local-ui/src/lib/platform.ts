// The only place that knows which build target is running. Components ask this module
// what is possible; session.svelte.ts asks it for a Transport.
import type { Transport } from "@solar/protocol";
import {
  bluetoothSupported,
  connectBluetooth,
  connectWebSocket,
  localSocketUrl,
} from "@solar/transport";

export const TARGET = __TARGET__;

/**
 * Wi-Fi control needs a plain ws:// connection to the tracker. That works from the page the
 * tracker serves and from the Android app, but browsers block ws:// from an HTTPS page.
 */
export const canWifi = TARGET !== "pwa";

/** Web Bluetooth in browsers; the native plugin in the app (Android WebView has no Web Bluetooth). */
export const canBluetooth = TARGET === "app" || bluetoothSupported();

/** In the app the tracker address is user-set; elsewhere it is the page's own origin. */
export const needsHost = TARGET === "app";

/**
 * The hosted HTTPS site cannot open ws:// itself, but it can send the browser to the
 * tracker's own plain-HTTP page, which then connects over Wi-Fi as usual.
 */
export const canOpenByAddress = TARGET === "pwa";
export const DEFAULT_HOST = "192.168.4.1"; // ESP32 soft-AP default

const HOST_KEY = "solar.host";
// Hostname or IPv4, optional port. Rejects anything that could change the URL's meaning.
const HOST_RE = /^(?=.{1,253}(?::\d{1,5})?$)[a-z0-9](?:[a-z0-9.-]*[a-z0-9])?(?::\d{1,5})?$/i;

export const isValidHost = (h: string): boolean => HOST_RE.test(h);
export const savedHost = (): string => {
  try {
    const h = localStorage.getItem(HOST_KEY);
    return h && isValidHost(h) ? h : DEFAULT_HOST;
  } catch {
    return DEFAULT_HOST;
  }
};

/** Remembers a valid address and returns the tracker's own dashboard URL for it. */
export function trackerPageUrl(host: string): string {
  if (!isValidHost(host)) throw new Error("Enter a valid device address, e.g. 192.168.4.1");
  try {
    localStorage.setItem(HOST_KEY, host);
  } catch {
    // storage unavailable: just don't remember it
  }
  return `http://${host}/`;
}

export async function openTransport(kind: "ws" | "ble", host: string): Promise<Transport> {
  if (kind === "ble") {
    if (TARGET === "app") return (await import("./capacitor-ble")).connectCapacitorBle();
    return connectBluetooth();
  }
  if (!canWifi) throw new Error("Wi-Fi control is not available here. Use Bluetooth.");
  if (TARGET !== "app") return connectWebSocket(localSocketUrl());
  if (!isValidHost(host)) throw new Error("Enter a valid device address, e.g. 192.168.4.1");
  try {
    localStorage.setItem(HOST_KEY, host);
  } catch {
    // storage unavailable: just don't remember it
  }
  return connectWebSocket(`ws://${host}/ws`);
}
