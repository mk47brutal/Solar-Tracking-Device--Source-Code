import { decode as mpDecode, encode as mpEncode } from "@msgpack/msgpack";
import type { z } from "zod/mini";
import { ClientFrame, DeviceFrame, Frame } from "./frames.js";

export type DecodeResult<F = Frame> = { ok: true; frame: F } | { ok: false; error: string };

/** Validates then encodes. Throws on an invalid frame: that is a programming error. */
export function encodeFrame(frame: Frame): Uint8Array {
  return mpEncode(Frame.parse(frame));
}

function decodeWith<S extends z.ZodMiniType>(
  schema: S,
  bytes: Uint8Array | ArrayBuffer | ArrayBufferView,
): DecodeResult<z.infer<S>> {
  let raw: unknown;
  try {
    const view =
      bytes instanceof ArrayBuffer
        ? new Uint8Array(bytes)
        : new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    raw = mpDecode(view);
  } catch (e) {
    return { ok: false, error: `msgpack: ${(e as Error).message}` };
  }
  const parsed = schema.safeParse(raw);
  return parsed.success
    ? { ok: true, frame: parsed.data }
    : { ok: false, error: parsed.error.issues.map((i) => i.message).join("; ") };
}

/** Any frame. Never throws: wire input is untrusted. */
export const decodeFrame = (bytes: Uint8Array | ArrayBuffer | ArrayBufferView) =>
  decodeWith(Frame, bytes);
/** Frames a client may send (used by the device and the API). */
export const decodeClientFrame = (bytes: Uint8Array | ArrayBuffer | ArrayBufferView) =>
  decodeWith(ClientFrame, bytes);
/** Frames a device may send (used by UIs). */
export const decodeDeviceFrame = (bytes: Uint8Array | ArrayBuffer | ArrayBufferView) =>
  decodeWith(DeviceFrame, bytes);

/** Clamp and quantize a normalized axis (-1..1) to the wire range. */
export function toAxis(n: number): number {
  if (!Number.isFinite(n)) return 0;
  return Math.round(Math.max(-1, Math.min(1, n)) * 1000);
}
