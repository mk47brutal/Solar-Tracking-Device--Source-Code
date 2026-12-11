import type { Mode, Telemetry } from "./frames.js";

export type Role = "admin" | "viewer";

export type Credentials =
  | { kind: "device-local"; user: string; pass: string }
  | { kind: "guest" } // read-only viewer, no password
  | { kind: "session" }; // cloud: httpOnly cookie already set by the API

export type TransportState = "connecting" | "open" | "closed";

/**
 * The only way UI code talks to a tracker. WebSocket (local), Web Bluetooth and Cloud
 * implement this; components never check which one they have.
 */
export interface Transport {
  readonly kind: "ws" | "ble" | "cloud";
  login(credentials: Credentials): Promise<{ role: Role }>;
  /** Normalized axes -1..1. Implementations rate-limit to JOY_HZ and send heartbeats. */
  joy(x: number, y: number): void;
  /** Admin only; ignored for viewers. */
  setMode(mode: Mode): void;
  /** Admin only; ignored for viewers. Degrees. */
  setLocation(lat: number, lon: number): void;
  onTelemetry(listener: (t: Telemetry) => void): () => void;
  onState(listener: (s: TransportState) => void): () => void;
  close(): void;
}
