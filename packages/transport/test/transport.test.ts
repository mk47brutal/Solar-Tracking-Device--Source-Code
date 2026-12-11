import { type ClientFrame, decodeClientFrame, encodeFrame, type Frame } from "@solar/protocol";
import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { AuthError, FrameTransport, type Link } from "../src/index.js";

function fakeLink() {
  let onMsg: (b: Uint8Array) => void = () => {};
  let onClose: () => void = () => {};
  const sent: ClientFrame[] = [];
  const link: Link = {
    send: (b) => {
      const r = decodeClientFrame(b);
      if (!r.ok) throw new Error(r.error);
      sent.push(r.frame);
    },
    close: () => onClose(),
    onMessage: (l) => {
      onMsg = l;
    },
    onClose: (l) => {
      onClose = l;
    },
  };
  return {
    link,
    sent,
    deliver: (f: Frame) => onMsg(encodeFrame(f)),
    remoteClose: () => onClose(),
  };
}

beforeEach(() => vi.useFakeTimers());
afterEach(() => vi.useRealTimers());

async function loggedIn(role: "admin" | "viewer" = "admin") {
  const l = fakeLink();
  const t = new FrameTransport("ws", l.link);
  const p = t.login({ kind: "device-local", user: "admin", pass: "test-pass-1" });
  expect(l.sent).toEqual([{ t: "auth", user: "admin", pass: "test-pass-1" }]);
  l.deliver({ t: "hello", role });
  await expect(p).resolves.toEqual({ role });
  l.sent.length = 0;
  return { ...l, t };
}

describe("login", () => {
  it("rejects with AuthError on denied", async () => {
    const l = fakeLink();
    const t = new FrameTransport("ws", l.link);
    const p = t.login({ kind: "device-local", user: "admin", pass: "wrong-pass" });
    l.deliver({ t: "denied" });
    await expect(p).rejects.toBeInstanceOf(AuthError);
  });

  it("times out", async () => {
    const t = new FrameTransport("ws", fakeLink().link);
    const p = t.login({ kind: "device-local", user: "admin", pass: "test-pass-1" });
    vi.advanceTimersByTime(5000);
    await expect(p).rejects.toThrow(/timed out/);
  });

  it("guest login sends view and gets viewer role", async () => {
    const l = fakeLink();
    const t = new FrameTransport("ws", l.link);
    const p = t.login({ kind: "guest" });
    expect(l.sent).toEqual([{ t: "view" }]);
    l.deliver({ t: "hello", role: "viewer" });
    await expect(p).resolves.toEqual({ role: "viewer" });
  });

  it("cloud session login sends nothing and waits for hello", async () => {
    const l = fakeLink();
    const t = new FrameTransport("cloud", l.link);
    const p = t.login({ kind: "session" });
    expect(l.sent).toEqual([]);
    l.deliver({ t: "hello", role: "viewer" });
    await expect(p).resolves.toEqual({ role: "viewer" });
  });
});

describe("joystick pump", () => {
  it("sends at most 20 Hz with the latest value", async () => {
    const { t, sent } = await loggedIn();
    for (let k = 0; k < 100; k++) t.joy(k / 100, -0.5); // flood within one tick
    vi.advanceTimersByTime(50);
    expect(sent).toEqual([{ t: "joy", x: 990, y: -500 }]);
    vi.advanceTimersByTime(1000);
    expect(sent).toHaveLength(21);
  });

  it("sends one zero frame on release, then heartbeats", async () => {
    const { t, sent } = await loggedIn();
    t.joy(1, 0);
    vi.advanceTimersByTime(50);
    t.joy(0, 0);
    vi.advanceTimersByTime(50);
    expect(sent.at(-1)).toEqual({ t: "joy", x: 0, y: 0 });
    sent.length = 0;
    vi.advanceTimersByTime(1000);
    expect(sent).toEqual(Array(4).fill({ t: "ping" }));
  });

  it("viewers cannot drive and send no heartbeat", async () => {
    const { t, sent } = await loggedIn("viewer");
    t.joy(1, 1);
    vi.advanceTimersByTime(1000);
    expect(sent).toEqual([]);
  });

  it("stops sending after the link closes", async () => {
    const { t, sent, remoteClose } = await loggedIn();
    const states: string[] = [];
    t.onState((s) => states.push(s));
    t.joy(1, 1);
    remoteClose();
    vi.advanceTimersByTime(1000);
    expect(sent).toEqual([]);
    expect(states).toEqual(["open", "closed"]);
  });
});

describe("admin commands", () => {
  it("admins can set mode and location", async () => {
    const { t, sent } = await loggedIn("admin");
    t.setMode("auto");
    t.setLocation(33.68, 73.05);
    expect(sent).toEqual([
      { t: "mode", m: "auto" },
      { t: "loc", lat: 33.68, lon: 73.05 },
    ]);
  });

  it("viewers cannot", async () => {
    const { t, sent } = await loggedIn("viewer");
    t.setMode("manual");
    t.setLocation(1, 2);
    expect(sent).toEqual([]);
  });
});

describe("telemetry", () => {
  it("delivers valid frames and drops garbage", async () => {
    const { t, deliver } = await loggedIn("viewer");
    const got = vi.fn();
    t.onTelemetry(got);
    deliver({ t: "tel", v: 18, i: 0.5, p: 9, pan: 90, tilt: 30, rssi: -60 });
    deliver({ t: "joy", x: 0, y: 0 }); // wrong direction, dropped
    expect(got).toHaveBeenCalledExactlyOnceWith({
      v: 18,
      i: 0.5,
      p: 9,
      pan: 90,
      tilt: 30,
      rssi: -60,
    });
  });
});
