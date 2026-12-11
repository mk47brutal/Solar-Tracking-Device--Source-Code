// Bluetooth for the Android app. Android's WebView has no Web Bluetooth, so this uses the
// native plugin and adapts it to the same Link/FrameTransport as every other transport.
// Imported dynamically and only in the "app" target, so it is not in the device or PWA bundle.
import { BleClient } from "@capacitor-community/bluetooth-le";
import { BLE_RX_UUID, BLE_SERVICE_UUID, BLE_TX_UUID, type Transport } from "@solar/protocol";
import { FrameTransport } from "@solar/transport";

let initialized = false;

export async function connectCapacitorBle(): Promise<Transport> {
  if (!initialized) {
    // Asks for the Bluetooth runtime permissions on Android 12+.
    await BleClient.initialize({ androidNeverForLocation: true });
    initialized = true;
  }
  const device = await BleClient.requestDevice({ services: [BLE_SERVICE_UUID] });
  const id = device.deviceId;

  let onClose: () => void = () => {};
  let onMessage: (b: Uint8Array) => void = () => {};
  await BleClient.connect(id, () => onClose());
  await BleClient.startNotifications(id, BLE_SERVICE_UUID, BLE_TX_UUID, (v) =>
    onMessage(new Uint8Array(v.buffer, v.byteOffset, v.byteLength)),
  );

  // Serialize writes: the plugin rejects a write while another is in flight.
  let queue = Promise.resolve();
  return new FrameTransport("ble", {
    send: (bytes) => {
      const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
      queue = queue
        .then(() => BleClient.writeWithoutResponse(id, BLE_SERVICE_UUID, BLE_RX_UUID, view))
        .catch(() => {});
    },
    close: () => {
      void BleClient.disconnect(id).catch(() => {});
    },
    onMessage: (l) => {
      onMessage = l;
    },
    onClose: (l) => {
      onClose = l;
    },
  });
}
