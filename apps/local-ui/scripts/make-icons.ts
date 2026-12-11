// Draws the Solvane app icon (sky arc, sun and tilted panel on a white tile) as PNGs with no
// image libraries, for the PWA, the Android launcher and the Windows exe. The shapes are the
// logo's own geometry (viewBox 4 10 56 44). Run `pnpm icons` after changing it.
import { mkdirSync, writeFileSync } from "node:fs";
import { crc32, deflateSync } from "node:zlib";

type Rgb = [number, number, number];
const WHITE: Rgb = [255, 255, 255];
const GREEN: Rgb = [0x12, 0x92, 0x5e];
const SUN: Rgb = [0xf4, 0xb7, 0x40];
const INK: Rgb = [0x17, 0x19, 0x1c];

const DEG = Math.PI / 180;

// ---- Logo geometry, in logo units ---------------------------------------------------------

/** Angle in degrees 0..360, SVG orientation (y down, clockwise). */
const angle = (x: number, y: number) => (((Math.atan2(y - 38, x - 32) / DEG) % 360) + 360) % 360;

function arc(x: number, y: number): boolean {
  const d = Math.hypot(x - 32, y - 38);
  if (Math.abs(d - 22) > 2.5) return false;
  const a = angle(x, y);
  // Left arc runs 180° → 283.7°, the short right arc 336.3° → 360°.
  return (a >= 180 && a <= 283.7) || a >= 336.3;
}

const sun = (x: number, y: number) => Math.hypot(x - 46.14, y - 21.15) <= 7;

const COS = Math.cos(-40 * DEG);
const SIN = Math.sin(-40 * DEG);
function panel(x: number, y: number): boolean {
  const dx = x - 32;
  const dy = y - 38;
  const u = dx * COS - dy * SIN;
  const v = dx * SIN + dy * COS;
  if (Math.abs(v) > 2.5) return false;
  return (u >= -13 && u <= -5.33) || (u >= -3.83 && u <= 3.83) || (u >= 5.33 && u <= 13);
}

function post(x: number, y: number): boolean {
  if (x < 30 || x > 34 || y > 51) return false;
  // Top edge runs from (30, 42.1) to (34, 45.45).
  return y >= 42.1 + ((x - 30) * (45.45 - 42.1)) / 4;
}

// ---- Rasteriser -----------------------------------------------------------------------------

type Tile = "rounded" | "square" | "circle" | "none";

/** art: fraction of the canvas width the 56-unit-wide symbol spans. */
function png(size: number, art: number, tile: Tile): Buffer {
  const scale = (size * art) / 56;
  const toLogo = (p: number) => 32 + (p - size / 2) / scale;
  const radius = size * 0.22;
  const inTile = (px: number, py: number): boolean => {
    if (tile === "none") return false;
    if (tile === "square") return true;
    if (tile === "circle") return Math.hypot(px - size / 2, py - size / 2) <= size / 2;
    const cx = Math.min(Math.max(px, radius), size - radius);
    const cy = Math.min(Math.max(py, radius), size - radius);
    return Math.hypot(px - cx, py - cy) <= radius;
  };
  const N = 4; // 4×4 supersampling
  const rows: Buffer[] = [];
  for (let y = 0; y < size; y++) {
    const row = Buffer.alloc(1 + size * 4);
    for (let x = 0; x < size; x++) {
      let r = 0;
      let g = 0;
      let b = 0;
      let a = 0;
      for (let sy = 0; sy < N; sy++)
        for (let sx = 0; sx < N; sx++) {
          const px = x + (sx + 0.5) / N;
          const py = y + (sy + 0.5) / N;
          const lx = toLogo(px);
          const ly = toLogo(py) + 0; // symbol centre is (32, 32)
          // Topmost layer first.
          const c: Rgb | undefined =
            panel(lx, ly) || post(lx, ly)
              ? INK
              : sun(lx, ly)
                ? SUN
                : arc(lx, ly)
                  ? GREEN
                  : inTile(px, py)
                    ? WHITE
                    : undefined;
          if (c) {
            r += c[0];
            g += c[1];
            b += c[2];
            a++;
          }
        }
      const o = 1 + x * 4;
      row[o] = a ? Math.round(r / a) : 0;
      row[o + 1] = a ? Math.round(g / a) : 0;
      row[o + 2] = a ? Math.round(b / a) : 0;
      row[o + 3] = Math.round((a / (N * N)) * 255);
    }
    rows.push(row);
  }
  const chunk = (type: string, data: Buffer) => {
    const len = Buffer.alloc(4);
    len.writeUInt32BE(data.length);
    const td = Buffer.concat([Buffer.from(type, "ascii"), data]);
    const crc = Buffer.alloc(4);
    crc.writeUInt32BE(crc32(td));
    return Buffer.concat([len, td, crc]);
  };
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(size, 0);
  ihdr.writeUInt32BE(size, 4);
  ihdr[8] = 8; // bit depth
  ihdr[9] = 6; // RGBA
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr),
    chunk("IDAT", deflateSync(Buffer.concat(rows), { level: 9 })),
    chunk("IEND", Buffer.alloc(0)),
  ]);
}

function write(url: URL, data: Buffer) {
  mkdirSync(new URL("./", url), { recursive: true });
  writeFileSync(url, data);
}

// PWA. Maskable icons may be cropped to an 80% circle, so their art stays smaller.
const pwa = new URL("../pwa-public/icons/", import.meta.url);
write(new URL("icon-192.png", pwa), png(192, 0.72, "rounded"));
write(new URL("icon-512.png", pwa), png(512, 0.72, "rounded"));
write(new URL("maskable-512.png", pwa), png(512, 0.56, "square"));

// Windows exe (electron-builder turns this into the .ico).
write(new URL("../../desktop/build/icon.png", import.meta.url), png(512, 0.72, "rounded"));

// Android launcher. Adaptive foreground is 108dp with a 66dp safe zone (61%).
const res = new URL("../../mobile/android/app/src/main/res/", import.meta.url);
const densities = { mdpi: 1, hdpi: 1.5, xhdpi: 2, xxhdpi: 3, xxxhdpi: 4 };
for (const [name, k] of Object.entries(densities)) {
  const dir = new URL(`mipmap-${name}/`, res);
  write(new URL("ic_launcher.png", dir), png(48 * k, 0.72, "rounded"));
  write(new URL("ic_launcher_round.png", dir), png(48 * k, 0.6, "circle"));
  write(new URL("ic_launcher_foreground.png", dir), png(108 * k, 0.5, "none"));
}
write(
  new URL("values/ic_launcher_background.xml", res),
  Buffer.from(
    '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="ic_launcher_background">#FFFFFF</color>\n</resources>\n',
  ),
);
console.log("icons written: PWA (3), Windows (1), Android (15 + background color)");
