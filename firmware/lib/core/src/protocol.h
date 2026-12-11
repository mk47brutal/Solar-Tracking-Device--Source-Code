#pragma once
// Mirrors packages/protocol/src/frames.ts. Keep in sync.
#include <cstddef>
#include <cstdint>

namespace proto {

constexpr uint32_t kFailsafeTimeoutMs = 1000;
constexpr int16_t kJoyMax = 1000;

// BLE GATT service: client writes to RX, device notifies on TX.
constexpr const char* kBleServiceUuid = "5f1a0001-7c3e-4b8e-9d1a-50c0a7e7b001";
constexpr const char* kBleRxUuid = "5f1a0002-7c3e-4b8e-9d1a-50c0a7e7b001";
constexpr const char* kBleTxUuid = "5f1a0003-7c3e-4b8e-9d1a-50c0a7e7b001";

enum class FrameType : uint8_t { Invalid, Joy, Ping, Auth, View, Mode, Loc };

enum class Mode : uint8_t { Auto, Manual };

// Local login limits. Mirrors USER_MAX / PASS_MIN / PASS_MAX in frames.ts.
constexpr size_t kUserMax = 32, kPassMin = 8, kPassMax = 64;

struct Joy {
  int16_t x = 0;
  int16_t y = 0;
};

struct Telemetry {
  float v = 0, i = 0, p = 0, pan = 0, tilt = 0;
  int8_t rssi = 0;
  Mode mode = Mode::Manual;
  uint16_t ldr[4] = {};  // top-left, top-right, bottom-left, bottom-right; 0..4095
  bool hasImu = false;   // pitch, roll, air come from the MPU6050
  float pitch = 0, roll = 0, air = 0;
  bool hasChip = false;
  float chip = 0;
  bool hasLoc = false;
  float lat = 0, lon = 0;
  char ip[16] = {};  // dotted quad, NUL-terminated; omitted when empty
};

// One decoded client frame. Only the fields for the returned type are meaningful.
struct Inbound {
  Joy joy;
  char user[kUserMax + 1] = {};  // NUL-terminated
  char pass[kPassMax + 1] = {};  // NUL-terminated
  Mode mode = Mode::Manual;
  float lat = 0, lon = 0;
};

enum class Role : uint8_t { Admin, Viewer };

// Decodes a MessagePack map frame. Only client frames (joy, ping, auth, view, mode, loc) are
// accepted; anything else, including unknown keys, returns Invalid. Never reads past len.
FrameType decode(const uint8_t* buf, size_t len, Inbound& out);

size_t encodeHello(Role role, uint8_t* buf, size_t cap);
size_t encodeDenied(uint8_t* buf, size_t cap);

// Writes a tel frame. Admins get every available field; viewers only v, lat, lon.
// Returns bytes written, or 0 if cap is too small.
size_t encodeTelemetry(const Telemetry& t, Role role, uint8_t* buf, size_t cap);
constexpr size_t kTelemetryMax = 192;

}  // namespace proto
