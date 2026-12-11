// Frames captured from the real ESP32 (USB serial "tel-admin:" / "tel-viewer:" lines, firmware
// net.cpp). If the firmware encoder and the Zod schemas drift apart, this fails.
import { describe, expect, it } from "vitest";
import { decodeDeviceFrame } from "../src/index.js";

const hex = (s: string) => Uint8Array.from(s.match(/../g) ?? [], (b) => Number.parseInt(b, 16));

// No MPU6050 and no location set on this board: those fields are omitted.
const ADMIN =
  "8ba174a374656ca176ca41536041a169ca3ed3923aa170ca40aeb112a370616eca428aa91ba474696c74ca427d0881" +
  "a47273736900a46d6f6465a46175746fa36c647294cd04decd0432cd0458cd02aba463686970ca426071c7a26970ab" +
  "3139322e3136382e342e31";
const VIEWER = "82a174a374656ca176ca41536041";

describe("frames from the ESP32 firmware", () => {
  it("admin telemetry decodes", () => {
    const r = decodeDeviceFrame(hex(ADMIN));
    expect(r.ok).toBe(true);
    if (!r.ok || r.frame.t !== "tel") return;
    expect(r.frame.mode).toBe("auto");
    expect(r.frame.ldr).toEqual([1246, 1074, 1112, 683]);
    expect(r.frame.ip).toBe("192.168.4.1");
    expect(r.frame.rssi).toBe(0);
    expect(r.frame.chip).toBeCloseTo(56.11, 1);
    expect(r.frame.pitch).toBeUndefined();
    expect(r.frame.lat).toBeUndefined();
  });

  it("viewer telemetry carries only the voltage here", () => {
    const r = decodeDeviceFrame(hex(VIEWER));
    expect(r.ok).toBe(true);
    if (!r.ok || r.frame.t !== "tel") return;
    expect(Object.keys(r.frame).sort()).toEqual(["t", "v"]);
  });
});
