import { BLE_RX_UUID, BLE_SERVICE_UUID, BLE_TX_UUID, type Transport } from "@solar/protocol";
import { FrameTransport } from "./frame-transport.js";

export const bluetoothSupported = (): boolean =>
  typeof navigator !== "undefined" && "bluetooth" in navigator;

/** Must be called from a user gesture (browser requirement for requestDevice). */
export async function connectBluetooth(): Promise<Transport> {
  if (!bluetoothSupported()) throw new Error("Web Bluetooth is not available in this browser");
  const device = await navigator.bluetooth.requestDevice({
    filters: [{ services: [BLE_SERVICE_UUID] }],
  });
  const server = await device.gatt?.connect();
  if (!server) throw new Error("GATT unavailable");
  const service = await server.getPrimaryService(BLE_SERVICE_UUID);
  const rx = await service.getCharacteristic(BLE_RX_UUID);
  const tx = await service.getCharacteristic(BLE_TX_UUID);
  await tx.startNotifications();

  // Serialize writes: GATT rejects a write while another is in flight.
  let queue = Promise.resolve();
  return new FrameTransport("ble", {
    send: (bytes) => {
      queue = queue
        .then(() => rx.writeValueWithoutResponse(bytes as Uint8Array<ArrayBuffer>))
        .catch(() => {});
    },
    close: () => device.gatt?.disconnect(),
    onMessage: (l) =>
      tx.addEventListener("characteristicvaluechanged", () => {
        const v = tx.value;
        if (v) l(new Uint8Array(v.buffer, v.byteOffset, v.byteLength));
      }),
    onClose: (l) => device.addEventListener("gattserverdisconnected", () => l(), { once: true }),
  });
}
