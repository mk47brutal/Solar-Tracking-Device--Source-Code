import type { Transport } from "@solar/protocol";
import { FrameTransport } from "./frame-transport.js";
import type { Link } from "./link.js";

export const CONNECT_TIMEOUT_MS = 5000;

function openSocket(url: string): Promise<Link> {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket(url);
    ws.binaryType = "arraybuffer";
    const timer = setTimeout(() => {
      ws.close();
      reject(new Error("connect timed out"));
    }, CONNECT_TIMEOUT_MS);
    ws.addEventListener("error", () => reject(new Error("could not connect")), { once: true });
    ws.addEventListener(
      "open",
      () => {
        clearTimeout(timer);
        resolve({
          // msgpack output is never a SharedArrayBuffer view.
          send: (b) => ws.send(b as Uint8Array<ArrayBuffer>),
          close: () => ws.close(),
          onMessage: (l) =>
            ws.addEventListener("message", (e) => {
              if (e.data instanceof ArrayBuffer) l(new Uint8Array(e.data));
            }),
          onClose: (l) => ws.addEventListener("close", () => l(), { once: true }),
        });
      },
      { once: true },
    );
  });
}

/** Local mode: the ESP32 serves the page and the socket, so same origin. */
export function localSocketUrl(loc: Pick<Location, "protocol" | "host"> = location): string {
  return `${loc.protocol === "https:" ? "wss" : "ws"}://${loc.host}/ws`;
}

export async function connectWebSocket(url = localSocketUrl()): Promise<Transport> {
  return new FrameTransport("ws", await openSocket(url));
}

/** Cloud mode: same frames, relayed by the device's Durable Object. Auth is the session cookie. */
export async function connectCloud(url: string): Promise<Transport> {
  return new FrameTransport("cloud", await openSocket(url));
}
