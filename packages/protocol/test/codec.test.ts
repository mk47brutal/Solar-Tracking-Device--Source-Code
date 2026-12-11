import { encode } from "@msgpack/msgpack";
import { describe, expect, it } from "vitest";
import {
  decodeClientFrame,
  decodeDeviceFrame,
  decodeFrame,
  encodeFrame,
  type Frame,
  toAxis,
} from "../src/index.js";

describe("codec", () => {
  const frames: Frame[] = [
    { t: "joy", x: -1000, y: 250 },
    { t: "ping" },
    { t: "tel", v: 18.2, i: 0.41, p: 7.46, pan: 92, tilt: 45.5, rssi: -61 },
    {
      t: "tel",
      v: 18.2,
      i: 0.41,
      p: 7.46,
      pan: 92,
      tilt: 45.5,
      rssi: -61,
      mode: "auto",
      ldr: [100, 2000, 4095, 0],
      pitch: -12.5,
      roll: 3,
      chip: 48.5,
      air: 31.2,
      lat: 33.6844,
      lon: 73.0479,
      ip: "192.168.4.1",
    },
    { t: "tel", v: 12.1, lat: -33.9, lon: 151.2 }, // viewer subset
    { t: "view" },
    { t: "mode", m: "manual" },
    { t: "loc", lat: 33.6844, lon: 73.0479 },
  ];

  it.each(frames)("round-trips %o", (f) => {
    expect(decodeFrame(encodeFrame(f))).toEqual({ ok: true, frame: f });
  });

  it("keeps joy frames small", () => {
    expect(encodeFrame({ t: "joy", x: -1000, y: 1000 }).byteLength).toBeLessThanOrEqual(20);
  });

  it("rejects out-of-range axes", () => {
    expect(decodeFrame(encode({ t: "joy", x: 1001, y: 0 })).ok).toBe(false);
  });

  it("rejects unknown frame types", () => {
    expect(decodeFrame(encode({ t: "reboot" })).ok).toBe(false);
  });

  it("does not throw on garbage bytes", () => {
    expect(decodeFrame(new Uint8Array([0xc1])).ok).toBe(false);
  });

  it("throws when encoding an invalid frame", () => {
    expect(() => encodeFrame({ t: "joy", x: 0.5, y: 0 })).toThrow();
  });
});

describe("toAxis", () => {
  it("clamps, quantizes and zeroes NaN", () => {
    expect(toAxis(2)).toBe(1000);
    expect(toAxis(-0.5004)).toBe(-500);
    expect(toAxis(Number.NaN)).toBe(0);
  });
});

describe("direction-specific decoders", () => {
  it("UI side rejects client frames", () => {
    expect(decodeDeviceFrame(encodeFrame({ t: "joy", x: 0, y: 0 })).ok).toBe(false);
    expect(decodeDeviceFrame(encodeFrame({ t: "hello", role: "admin" })).ok).toBe(true);
  });
  it("device side rejects device frames", () => {
    expect(decodeClientFrame(encodeFrame({ t: "denied" })).ok).toBe(false);
    expect(
      decodeClientFrame(encodeFrame({ t: "auth", user: "admin", pass: "correct-horse" })).ok,
    ).toBe(true);
  });
});

describe("schema edges", () => {
  it("rejects non-finite telemetry and positive rssi", () => {
    const base = { t: "tel", v: 1, i: 1, p: 1, pan: 0, tilt: 0, rssi: -1 };
    expect(decodeFrame(encode({ ...base, v: Number.POSITIVE_INFINITY })).ok).toBe(false);
    expect(decodeFrame(encode({ ...base, rssi: 3 })).ok).toBe(false);
    expect(decodeFrame(encode({ ...base, pan: 181 })).ok).toBe(false);
  });
  it("rejects bad coordinates, modes and LDR values", () => {
    expect(decodeFrame(encode({ t: "loc", lat: 91, lon: 0 })).ok).toBe(false);
    expect(decodeFrame(encode({ t: "loc", lat: 0, lon: -181 })).ok).toBe(false);
    expect(decodeFrame(encode({ t: "mode", m: "turbo" })).ok).toBe(false);
    expect(decodeFrame(encode({ t: "tel", v: 1, ldr: [1, 2, 3] })).ok).toBe(false);
    expect(decodeFrame(encode({ t: "tel", v: 1, ldr: [1, 2, 3, 4096] })).ok).toBe(false);
  });
  it("rejects short passwords and empty usernames", () => {
    expect(decodeFrame(encode({ t: "auth", user: "admin", pass: "short" })).ok).toBe(false);
    expect(decodeFrame(encode({ t: "auth", user: "", pass: "long-enough" })).ok).toBe(false);
  });
});
