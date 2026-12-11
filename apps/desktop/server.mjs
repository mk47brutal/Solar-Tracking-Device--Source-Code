// Local viewer server. Serves the same dashboard the ESP32 serves, and relays its WebSocket to
// the tracker, so anyone on this network can open http://<this PC>:8080 to watch (and the admin
// can log in) without joining the tracker's Wi-Fi.
//
// Standalone:  node server.mjs --device 192.168.1.50 [--port 8080]
// In the app:  main.mjs calls startServer().
import { readFileSync } from "node:fs";
import { createServer } from "node:http";
import { networkInterfaces } from "node:os";
import { pathToFileURL } from "node:url";
import { WebSocket, WebSocketServer } from "ws";

const HOST_RE = /^(?=.{1,253}(?::\d{1,5})?$)[a-z0-9](?:[a-z0-9.-]*[a-z0-9])?(?::\d{1,5})?$/i;
export const isValidHost = (h) => typeof h === "string" && HOST_RE.test(h);
const MAX_FRAME = 256; // client frames are < 64 bytes; device frames < 200

const isLoopback = (addr) => addr === "127.0.0.1" || addr === "::1" || addr === "::ffff:127.0.0.1";

/** IPv4 addresses other devices on the network can use to reach this PC. */
export function lanAddresses() {
  return Object.values(networkInterfaces())
    .flat()
    .filter((a) => a && a.family === "IPv4" && !a.internal)
    .map((a) => a.address);
}

/**
 * @param {{ uiDir: URL, port?: number, getDevice: () => string, setDevice?: (h: string) => void, settingsHtml?: URL }} opts
 */
export function startServer({ uiDir, port = 8080, getDevice, setDevice, settingsHtml }) {
  const page = readFileSync(new URL("index.html.gz", uiDir));
  const csp = readFileSync(new URL("csp.txt", uiDir), "utf8").trim();
  const security = { "X-Content-Type-Options": "nosniff", "Referrer-Policy": "no-referrer" };

  const http = createServer((req, res) => {
    const url = new URL(req.url ?? "/", "http://x");
    if (req.method === "GET" && url.pathname === "/") {
      res.writeHead(200, {
        "Content-Type": "text/html",
        "Content-Encoding": "gzip",
        "Cache-Control": "no-cache",
        "Content-Security-Policy": csp,
        ...security,
      });
      res.end(page);
      return;
    }
    // Settings only from this PC itself: other people on the network must not repoint the relay.
    const local = isLoopback(req.socket.remoteAddress);
    if (url.pathname === "/settings" && settingsHtml && local) {
      if (req.method === "GET") {
        res.writeHead(200, {
          "Content-Type": "text/html; charset=utf-8",
          "Cache-Control": "no-store",
          "Content-Security-Policy":
            "default-src 'none'; style-src 'unsafe-inline'; form-action 'self'",
          ...security,
        });
        const html = readFileSync(settingsHtml, "utf8")
          .replace("{{DEVICE}}", escapeHtml(getDevice()))
          .replace("{{PORT}}", String(port))
          .replace(
            "{{LAN}}",
            lanAddresses()
              .map((a) => `<li>http://${a}:${port}</li>`)
              .join("") || "<li>No network found</li>",
          );
        res.end(html);
        return;
      }
      if (req.method === "POST" && setDevice) {
        let body = "";
        req.on("data", (c) => {
          body += c;
          if (body.length > 1024) req.destroy();
        });
        req.on("end", () => {
          const host = new URLSearchParams(body).get("device")?.trim() ?? "";
          if (!isValidHost(host)) {
            res.writeHead(400, { "Content-Type": "text/plain" }).end("Invalid address");
            return;
          }
          setDevice(host);
          res.writeHead(303, { Location: "/" }).end();
        });
        return;
      }
    }
    res.writeHead(404, { "Content-Type": "text/plain", ...security }).end("Not found");
  });

  // Relay: one upstream connection to the tracker per browser connection. Bytes are passed
  // through unchanged; the tracker does the auth and decides what each role may see.
  const wss = new WebSocketServer({ server: http, path: "/ws", maxPayload: MAX_FRAME });
  wss.on("connection", (client) => {
    const upstream = new WebSocket(`ws://${getDevice()}/ws`, {
      maxPayload: MAX_FRAME,
      handshakeTimeout: 5000,
    });
    const queue = [];
    upstream.binaryType = "nodebuffer";
    upstream.on("open", () => {
      for (const m of queue.splice(0)) upstream.send(m);
    });
    upstream.on("message", (data, isBinary) => {
      if (isBinary && client.readyState === WebSocket.OPEN) client.send(data, { binary: true });
    });
    client.on("message", (data, isBinary) => {
      if (!isBinary) return;
      if (upstream.readyState === WebSocket.OPEN) upstream.send(data);
      else if (upstream.readyState === WebSocket.CONNECTING && queue.length < 8) queue.push(data);
    });
    const closeBoth = () => {
      client.terminate();
      upstream.terminate();
    };
    upstream.on("close", closeBoth);
    upstream.on("error", closeBoth);
    client.on("close", closeBoth);
    client.on("error", closeBoth);
  });

  return new Promise((resolve, reject) => {
    http.once("error", reject);
    http.listen(port, "0.0.0.0", () => resolve({ port, close: () => http.close() }));
  });
}

function escapeHtml(s) {
  return s.replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
}

// Standalone mode (node server.mjs); not when imported by the Electron app.
if (process.argv[1] && pathToFileURL(process.argv[1]).href === import.meta.url) {
  const arg = (name, def) => {
    const k = process.argv.indexOf(`--${name}`);
    return k > 0 ? process.argv[k + 1] : def;
  };
  let device = arg("device", "solar.local");
  if (!isValidHost(device)) throw new Error(`invalid --device ${device}`);
  const port = Number(arg("port", "8080"));
  await startServer({
    uiDir: new URL("./ui/", import.meta.url),
    port,
    getDevice: () => device,
    setDevice: (h) => (device = h),
    settingsHtml: new URL("./settings.html", import.meta.url),
  });
  console.log(`Solvane viewer server on port ${port}, relaying to ${device}`);
  for (const a of lanAddresses()) console.log(`  http://${a}:${port}`);
}
