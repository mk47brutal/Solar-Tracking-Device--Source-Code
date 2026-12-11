import { type ClientFrame, HEARTBEAT_INTERVAL_MS, JOY_INTERVAL_MS, toAxis } from "@solar/protocol";

/**
 * Turns joystick updates (any rate) into wire frames:
 * - while the stick is off-center, a joy frame every JOY_INTERVAL_MS (20 Hz), latest value wins;
 * - on return to center, one zero frame;
 * - while centered, a ping every HEARTBEAT_INTERVAL_MS so the failsafe stays fed.
 * The device failsafe trips if this pump stops (tab hidden, link dropped).
 */
export class JoyPump {
  #x = 0;
  #y = 0;
  #sentZero = true;
  #sinceBeat = 0;
  #timer: ReturnType<typeof setInterval> | undefined;

  constructor(private readonly send: (f: ClientFrame) => void) {}

  set(x: number, y: number): void {
    this.#x = toAxis(x);
    this.#y = toAxis(y);
  }

  start(): void {
    if (this.#timer) return;
    this.#timer = setInterval(() => this.#tick(), JOY_INTERVAL_MS);
  }

  stop(): void {
    clearInterval(this.#timer);
    this.#timer = undefined;
    this.#x = this.#y = 0;
    this.#sentZero = true;
  }

  #tick(): void {
    if (this.#x !== 0 || this.#y !== 0) {
      this.send({ t: "joy", x: this.#x, y: this.#y });
      this.#sentZero = false;
      this.#sinceBeat = 0;
    } else if (!this.#sentZero) {
      this.send({ t: "joy", x: 0, y: 0 });
      this.#sentZero = true;
      this.#sinceBeat = 0;
    } else {
      this.#sinceBeat += JOY_INTERVAL_MS;
      if (this.#sinceBeat >= HEARTBEAT_INTERVAL_MS) {
        this.send({ t: "ping" });
        this.#sinceBeat = 0;
      }
    }
  }
}
