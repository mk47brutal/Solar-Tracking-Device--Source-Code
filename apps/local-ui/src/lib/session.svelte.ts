// Live connection state. Components read this; only this module touches a Transport.
//
// Everyone starts as a viewer (no password: voltage and coordinates only). The small Admin
// button logs in with a username and password on a fresh connection; if that fails the
// session falls back to viewing, so a wrong password never leaves the dashboard blank.
import type { Credentials, Mode, Role, Telemetry, Transport } from "@solar/protocol";
import { AuthError } from "@solar/transport";
import { canBluetooth, canWifi, openTransport } from "./platform";

export type Phase = "idle" | "connecting" | "connected" | "lost";
type Kind = "ws" | "ble";

/** One received telemetry frame, kept in memory for the charts (nothing is stored on disk). */
export type Sample = { t: number; tel: Telemetry };
/** Telemetry arrives at 2 Hz, so this is the last 5 minutes. */
export const HISTORY_MAX = 600;

class Session {
  phase = $state<Phase>("idle");
  role = $state<Role | undefined>();
  error = $state<string | undefined>();
  /** Shown in the admin login dialog only. */
  loginError = $state<string | undefined>();
  loggingIn = $state(false);
  telemetry = $state<Telemetry | undefined>();
  /** ms since epoch of the last telemetry frame, for staleness display. */
  lastTelemetryAt = $state(0);
  /** Recent frames, oldest first. Survives reconnects and the admin login switch. */
  history = $state.raw<Sample[]>([]);
  readonly canBluetooth = canBluetooth;
  readonly canWifi = canWifi;
  via = $state<Transport["kind"] | undefined>();

  #transport: Transport | undefined;
  #off: Array<() => void> = [];
  #kind: Kind = "ws";
  #host = "";

  /** Read-only connection, no password. */
  view(kind: Kind, host = ""): Promise<void> {
    return this.#open(kind, host, { kind: "guest" });
  }

  /** Upgrade to admin. Resolves true on success; on failure the viewer connection is restored. */
  async adminLogin(user: string, pass: string): Promise<boolean> {
    this.loggingIn = true;
    this.loginError = undefined;
    try {
      await this.#open(this.#kind, this.#host, { kind: "device-local", user, pass }, true);
      return this.role === "admin";
    } catch (e) {
      this.loginError =
        e instanceof AuthError
          ? "Wrong username or password."
          : e instanceof Error
            ? e.message
            : String(e);
      await this.#open(this.#kind, this.#host, { kind: "guest" }).catch(() => {});
      return false;
    } finally {
      this.loggingIn = false;
    }
  }

  /** Back to viewer mode (admin logout). */
  logout(): Promise<void> {
    return this.view(this.#kind, this.#host);
  }

  joy(x: number, y: number): void {
    this.#transport?.joy(x, y);
  }

  setMode(mode: Mode): void {
    this.#transport?.setMode(mode);
  }

  setLocation(lat: number, lon: number): void {
    this.#transport?.setLocation(lat, lon);
  }

  reconnect(): Promise<void> {
    return this.view(this.#kind, this.#host);
  }

  disconnect(): void {
    for (const off of this.#off) off();
    this.#off = [];
    this.#transport?.close();
    this.#transport = undefined;
    this.role = undefined;
    this.telemetry = undefined;
    this.phase = "idle";
  }

  async #open(kind: Kind, host: string, creds: Credentials, rethrow = false): Promise<void> {
    this.disconnect();
    this.#kind = kind;
    this.#host = host;
    this.phase = "connecting";
    this.error = undefined;
    try {
      const t = await openTransport(kind, host);
      this.#transport = t;
      this.#off.push(
        t.onTelemetry((tel) => {
          const t = Date.now();
          this.telemetry = tel;
          this.lastTelemetryAt = t;
          this.history = [...this.history.slice(1 - HISTORY_MAX), { t, tel }];
        }),
        t.onState((s) => {
          if (s === "closed" && this.phase === "connected") this.phase = "lost";
        }),
      );
      const { role } = await t.login(creds);
      this.role = role;
      this.via = t.kind;
      this.phase = "connected";
    } catch (e) {
      this.disconnect();
      if (rethrow) throw e;
      this.error = e instanceof Error ? e.message : String(e);
    }
  }
}

export const session = new Session();
