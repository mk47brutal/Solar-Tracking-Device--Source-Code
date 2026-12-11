import {
  type ClientFrame,
  type Credentials,
  decodeDeviceFrame,
  encodeFrame,
  type Mode,
  type Role,
  type Telemetry,
  type Transport,
  type TransportState,
} from "@solar/protocol";
import { JoyPump } from "./joy-pump.js";
import type { Link } from "./link.js";

export const LOGIN_TIMEOUT_MS = 5000;

export class AuthError extends Error {
  override name = "AuthError";
}

/** Implements Transport over any Link. WS, BLE and Cloud differ only in how the Link is made. */
export class FrameTransport implements Transport {
  #state: TransportState = "open";
  #role: Role | undefined;
  #tel = new Set<(t: Telemetry) => void>();
  #stateL = new Set<(s: TransportState) => void>();
  #pending: { resolve: (r: Role) => void; reject: (e: Error) => void } | undefined;
  #pump = new JoyPump((f) => this.#send(f));

  constructor(
    readonly kind: Transport["kind"],
    private readonly link: Link,
  ) {
    link.onMessage((bytes) => this.#onBytes(bytes));
    link.onClose(() => this.#closed());
  }

  login(credentials: Credentials): Promise<{ role: Role }> {
    if (this.#state === "closed") return Promise.reject(new Error("transport closed"));
    if (this.#role) return Promise.resolve({ role: this.#role });
    if (this.#pending) return Promise.reject(new Error("login already in progress"));
    return new Promise<{ role: Role }>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.#pending = undefined;
        reject(new Error("login timed out"));
      }, LOGIN_TIMEOUT_MS);
      this.#pending = {
        resolve: (role) => {
          clearTimeout(timer);
          resolve({ role });
        },
        reject: (e) => {
          clearTimeout(timer);
          reject(e);
        },
      };
      // Cloud: the server authenticates the cookie on upgrade and sends hello unprompted.
      if (credentials.kind === "device-local")
        this.#send({ t: "auth", user: credentials.user, pass: credentials.pass });
      else if (credentials.kind === "guest") this.#send({ t: "view" });
    });
  }

  joy(x: number, y: number): void {
    if (this.#role === "admin") this.#pump.set(x, y);
  }

  setMode(mode: Mode): void {
    if (this.#role === "admin") this.#send({ t: "mode", m: mode });
  }

  setLocation(lat: number, lon: number): void {
    if (this.#role === "admin") this.#send({ t: "loc", lat, lon });
  }

  onTelemetry(listener: (t: Telemetry) => void): () => void {
    this.#tel.add(listener);
    return () => this.#tel.delete(listener);
  }

  onState(listener: (s: TransportState) => void): () => void {
    this.#stateL.add(listener);
    listener(this.#state);
    return () => this.#stateL.delete(listener);
  }

  close(): void {
    this.link.close();
    this.#closed();
  }

  #send(f: ClientFrame): void {
    if (this.#state === "open") this.link.send(encodeFrame(f));
  }

  #onBytes(bytes: Uint8Array): void {
    const r = decodeDeviceFrame(bytes);
    if (!r.ok) return; // untrusted input; drop silently
    const f = r.frame;
    switch (f.t) {
      case "tel": {
        const { t: _, ...tel } = f;
        for (const l of this.#tel) l(tel);
        break;
      }
      case "hello":
        this.#role = f.role;
        if (f.role === "admin") this.#pump.start();
        this.#pending?.resolve(f.role);
        this.#pending = undefined;
        break;
      case "denied":
        this.#pending?.reject(new AuthError("wrong username or password"));
        this.#pending = undefined;
        break;
    }
  }

  #closed(): void {
    if (this.#state === "closed") return;
    this.#state = "closed";
    this.#pump.stop();
    this.#pending?.reject(new Error("connection closed"));
    this.#pending = undefined;
    for (const l of this.#stateL) l("closed");
  }
}
