// zod/mini: tree-shakeable, keeps the ESP32-served UI inside its 60 KB budget.
import { z } from "zod/mini";

/** Rates and timeouts shared by firmware, UI and API. Keep firmware/lib/core/src/protocol.h in sync. */
export const JOY_HZ = 20;
export const JOY_INTERVAL_MS = 1000 / JOY_HZ;
export const TELEMETRY_HZ_MAX = 2;
export const HEARTBEAT_INTERVAL_MS = 250;
/** Device zeroes motion if no joy or ping frame arrives within this window. */
export const FAILSAFE_TIMEOUT_MS = 1000;

/** Joystick axes are integers in permille: -1000 (full left/down) .. 1000 (full right/up). */
export const JOY_MAX = 1000;

/** Local login limits. Keep in sync with firmware/lib/core/src/protocol.h. */
export const USER_MAX = 32;
export const PASS_MIN = 8;
export const PASS_MAX = 64;
const axis = z.int().check(z.gte(-JOY_MAX), z.lte(JOY_MAX));

export const JoyFrame = z.object({ t: z.literal("joy"), x: axis, y: axis });

/** Tracking mode: "auto" follows the brightest light (LDRs), "manual" follows the admin's joystick. */
export const MODES = ["auto", "manual"] as const;
export type Mode = (typeof MODES)[number];

/** LDR readings are raw 12-bit ADC counts. Order: top-left, top-right, bottom-left, bottom-right. */
export const LDR_MAX = 4095;
const ldr = z.int().check(z.gte(0), z.lte(LDR_MAX));
const lat = z.number().check(z.gte(-90), z.lte(90));
const lon = z.number().check(z.gte(-180), z.lte(180));
/** Celsius; generous bounds only to reject garbage. */
const celsius = z.number().check(z.gte(-60), z.lte(150));

/**
 * Admins receive every field the hardware can provide. Viewers receive only `v`, `lat`, `lon`.
 * Fields for sensors that are not fitted (or a location never set) are omitted.
 */
export const TelemetryFrame = z.object({
  t: z.literal("tel"),
  /** Panel voltage, volts. */
  v: z.number(),
  /** Panel current, amps. */
  i: z.optional(z.number()),
  /** Panel power, watts. */
  p: z.optional(z.number()),
  /** Pan angle, degrees 0..180. */
  pan: z.optional(z.number().check(z.gte(0), z.lte(180))),
  /** Tilt angle, degrees 0..180. */
  tilt: z.optional(z.number().check(z.gte(0), z.lte(180))),
  /** Router Wi-Fi signal, dBm. 0 when the tracker is not joined to a router. */
  rssi: z.optional(z.int().check(z.lte(0))),
  mode: z.optional(z.enum(MODES)),
  ldr: z.optional(z.tuple([ldr, ldr, ldr, ldr])),
  /** Panel attitude from the MPU6050, degrees. */
  pitch: z.optional(z.number().check(z.gte(-180), z.lte(180))),
  roll: z.optional(z.number().check(z.gte(-180), z.lte(180))),
  /** ESP32 internal temperature sensor. */
  chip: z.optional(celsius),
  /** Air temperature at the board (MPU6050 die sensor). */
  air: z.optional(celsius),
  lat: z.optional(lat),
  lon: z.optional(lon),
  /** Address clients can use: the router-assigned IP when joined, else the access-point IP. */
  ip: z.optional(z.string().check(z.maxLength(15))),
});

export const PingFrame = z.object({ t: z.literal("ping") });

/** Read-only access without a password. The device answers hello with role "viewer". */
export const ViewFrame = z.object({ t: z.literal("view") });

/** Admin only: switch between sun tracking and joystick control. */
export const ModeFrame = z.object({ t: z.literal("mode"), m: z.enum(MODES) });

/** Admin only: set the tracker's coordinates (saved on the device). */
export const LocFrame = z.object({ t: z.literal("loc"), lat, lon });

/** Local transports only (WS on the device, BLE). Cloud auth uses the API session cookie. */
export const AuthFrame = z.object({
  t: z.literal("auth"),
  user: z.string().check(z.minLength(1), z.maxLength(USER_MAX)),
  pass: z.string().check(z.minLength(PASS_MIN), z.maxLength(PASS_MAX)),
});

/** Device reply to a good auth. Until then the device ignores joy frames. */
export const HelloFrame = z.object({ t: z.literal("hello"), role: z.enum(["admin", "viewer"]) });

/** Device reply to a bad auth. The device closes the connection after sending it. */
export const DeniedFrame = z.object({ t: z.literal("denied") });

export const ClientFrame = z.discriminatedUnion("t", [
  JoyFrame,
  PingFrame,
  AuthFrame,
  ViewFrame,
  ModeFrame,
  LocFrame,
]);
export const DeviceFrame = z.discriminatedUnion("t", [TelemetryFrame, HelloFrame, DeniedFrame]);

export const Frame = z.discriminatedUnion("t", [
  JoyFrame,
  PingFrame,
  AuthFrame,
  ViewFrame,
  ModeFrame,
  LocFrame,
  TelemetryFrame,
  HelloFrame,
  DeniedFrame,
]);

export type JoyFrame = z.infer<typeof JoyFrame>;
export type TelemetryFrame = z.infer<typeof TelemetryFrame>;
export type PingFrame = z.infer<typeof PingFrame>;
export type AuthFrame = z.infer<typeof AuthFrame>;
export type ViewFrame = z.infer<typeof ViewFrame>;
export type ModeFrame = z.infer<typeof ModeFrame>;
export type LocFrame = z.infer<typeof LocFrame>;
export type HelloFrame = z.infer<typeof HelloFrame>;
export type DeniedFrame = z.infer<typeof DeniedFrame>;
export type ClientFrame = z.infer<typeof ClientFrame>;
export type DeviceFrame = z.infer<typeof DeviceFrame>;
export type Frame = z.infer<typeof Frame>;
export type Telemetry = Omit<TelemetryFrame, "t">;

/** BLE GATT service: client writes ClientFrames to RX, device notifies DeviceFrames on TX. */
export const BLE_SERVICE_UUID = "5f1a0001-7c3e-4b8e-9d1a-50c0a7e7b001";
export const BLE_RX_UUID = "5f1a0002-7c3e-4b8e-9d1a-50c0a7e7b001";
export const BLE_TX_UUID = "5f1a0003-7c3e-4b8e-9d1a-50c0a7e7b001";
