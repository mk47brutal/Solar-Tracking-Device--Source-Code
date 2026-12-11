// Task layout (see docs/decisions.md):
//   control  50 Hz, core 1, highest priority. Never blocks: reads atomics only.
//   sensor   ADC1 (panel + 4 LDRs), MPU6050 over I2C, chip temperature. Publishes atomics.
//   net      Wi-Fi AP+STA, HTTP + WebSocket, BLE, cloud WSS (net.cpp). Talks to control via control.h.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>

#include <atomic>
#include <cmath>

#include "control.h"
#include "failsafe.h"
#include "net.h"
#include "pins.h"
#include "protocol.h"
#include "tracker.h"

namespace {

constexpr float kMaxDegPerSec = 60.f;
constexpr uint32_t kControlPeriodMs = 20;  // 50 Hz
constexpr uint32_t kServoHz = 50;
constexpr uint8_t kServoBits = 14;
constexpr uint8_t kMpuAddr = 0x68;

// Shared state: written by net/sensor tasks, read lock-free by control and telemetry.
std::atomic<int32_t> gJoy{0};  // x in low 16 bits, y in high 16 bits
std::atomic<uint32_t> gLastFrameMs{0};
std::atomic<bool> gEverFed{false};
std::atomic<float> gPan{90.f}, gTilt{45.f};
std::atomic<float> gVolts{0.f}, gAmps{0.f};
std::atomic<uint8_t> gMode{static_cast<uint8_t>(proto::Mode::Auto)};
std::atomic<uint16_t> gLdr[4];
std::atomic<bool> gHasImu{false};
std::atomic<float> gPitch{0.f}, gRoll{0.f}, gAir{0.f};
std::atomic<bool> gHasChip{false};
std::atomic<float> gChip{0.f};
std::atomic<bool> gHasLoc{false};
std::atomic<float> gLat{0.f}, gLon{0.f};

Preferences gPrefs;  // NVS namespace "solar"

uint32_t angleToDuty(float deg) {
  // 0.5 ms .. 2.5 ms pulse in a 20 ms period.
  const float us = 500.f + (deg / 180.f) * 2000.f;
  return static_cast<uint32_t>(us / 20000.f * ((1u << kServoBits) - 1));
}

proto::Mode mode() { return static_cast<proto::Mode>(gMode.load()); }

void controlTask(void*) {
  Failsafe fs;
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    const uint32_t now = millis();
    int16_t x = 0, y = 0;
    float rate = kMaxDegPerSec;
    if (mode() == proto::Mode::Auto) {
      uint16_t ldr[4];
      for (int k = 0; k < 4; ++k) ldr[k] = gLdr[k].load();
      const proto::Joy j = sunAxes(ldr, kTracker);
      x = j.x;
      y = j.y;
      rate = kAutoDegPerSec;
    } else {
      if (gEverFed.load()) fs.feed(gLastFrameMs.load());
      if (!fs.tripped(now)) {
        const int32_t packed = gJoy.load();
        x = static_cast<int16_t>(packed & 0xffff);
        y = static_cast<int16_t>(packed >> 16);
      }
    }
    const float dt = kControlPeriodMs / 1000.f;
    const float pan = stepAngle(gPan.load(), x, rate, dt);
    const float tilt = stepAngle(gTilt.load(), y, rate, dt);
    gPan.store(pan);
    gTilt.store(tilt);
    ledcWrite(kPanServoPin, angleToDuty(pan));
    ledcWrite(kTiltServoPin, angleToDuty(tilt));
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(kControlPeriodMs));
  }
}

// ---- MPU6050 (raw registers, no library) -----------------------------------------------

bool mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(kMpuAddr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool mpuBegin() {
  Wire.beginTransmission(kMpuAddr);
  Wire.write(0x75);  // WHO_AM_I
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kMpuAddr, static_cast<uint8_t>(1)) != 1) return false;
  const uint8_t who = Wire.read();
  // 0x68 on genuine parts; common clones answer 0x70, 0x72 or 0x98.
  if (who != 0x68 && who != 0x70 && who != 0x72 && who != 0x98) return false;
  return mpuWrite(0x6B, 0x00)      // wake, internal clock
         && mpuWrite(0x1A, 0x03)   // DLPF ~44 Hz
         && mpuWrite(0x1B, 0x00)   // gyro ±250 °/s
         && mpuWrite(0x1C, 0x00);  // accel ±2 g
}

struct MpuSample {
  float ax, ay, az, gx, gy, tempC;
};

bool mpuRead(MpuSample& s) {
  Wire.beginTransmission(kMpuAddr);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kMpuAddr, static_cast<uint8_t>(14)) != 14) return false;
  int16_t r[7];
  for (auto& v : r) v = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
  s.ax = r[0] / 16384.f;
  s.ay = r[1] / 16384.f;
  s.az = r[2] / 16384.f;
  s.tempC = r[3] / 340.f + 36.53f;
  s.gx = r[4] / 131.f;  // °/s
  s.gy = r[5] / 131.f;
  return true;
}

constexpr float kRadToDeg = 57.2957795f;

void sensorTask(void*) {
  Average16 v, i, ldr[4];
  bool imu = mpuBegin();
  gHasImu.store(imu);
  float pitch = 0.f, roll = 0.f;
  bool primed = false;
  uint32_t lastImu = millis(), lastChip = 0, lastRetry = millis();
  for (;;) {
    v.push(analogReadMilliVolts(kPanelVoltagePin));
    i.push(analogReadMilliVolts(kPanelCurrentPin));
    // TODO(calibration): divider ratio and shunt gain belong in docs/wiring.md.
    gVolts.store(v.value() / 1000.f * 11.f);
    gAmps.store(i.value() / 1000.f / 2.5f);
    for (int k = 0; k < 4; ++k) {
      ldr[k].push(analogRead(kLdrPins[k]));
      gLdr[k].store(static_cast<uint16_t>(ldr[k].value()));
    }

    const uint32_t now = millis();
    if (imu && now - lastImu >= 20) {
      const float dt = (now - lastImu) / 1000.f;
      lastImu = now;
      MpuSample s;
      if (mpuRead(s)) {
        // Complementary filter: gyro for smooth short-term motion, accelerometer for drift.
        const float accPitch = std::atan2(-s.ax, std::sqrt(s.ay * s.ay + s.az * s.az)) * kRadToDeg;
        const float accRoll = std::atan2(s.ay, s.az) * kRadToDeg;
        if (!primed) {
          pitch = accPitch;
          roll = accRoll;
          primed = true;
        } else {
          pitch = 0.98f * (pitch + s.gy * dt) + 0.02f * accPitch;
          roll = 0.98f * (roll + s.gx * dt) + 0.02f * accRoll;
        }
        gPitch.store(pitch);
        gRoll.store(roll);
        gAir.store(s.tempC);
      } else {
        imu = false;  // unplugged: stop reporting, retry below
        gHasImu.store(false);
      }
    } else if (!imu && now - lastRetry >= 5000) {
      lastRetry = now;
      imu = mpuBegin();
      primed = false;
      lastImu = now;
      gHasImu.store(imu);
    }

    if (now - lastChip >= 1000) {
      lastChip = now;
      const float c = temperatureRead();
      // Some ESP32 revisions have no working sensor and return a constant 53.33 °C.
      const bool valid = c > -40.f && c < 125.f && std::fabs(c - 53.33f) > 0.01f;
      gHasChip.store(valid);
      if (valid) gChip.store(c);
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

}  // namespace

void controlSetJoy(proto::Joy joy) {
  gJoy.store((static_cast<int32_t>(joy.y) << 16) | static_cast<uint16_t>(joy.x));
}

void controlFeed() {
  gLastFrameMs.store(millis());
  gEverFed.store(true);
}

void controlStop() { gJoy.store(0); }

void controlSetMode(proto::Mode m) {
  gJoy.store(0);  // a stale stick must not move the panel when switching back to manual
  gMode.store(static_cast<uint8_t>(m));
  gPrefs.putUChar("mode", static_cast<uint8_t>(m));
}

void controlSetLocation(float lat, float lon) {
  gLat.store(lat);
  gLon.store(lon);
  gHasLoc.store(true);
  gPrefs.putFloat("lat", lat);
  gPrefs.putFloat("lon", lon);
  gPrefs.putBool("hasLoc", true);
}

void telemetrySnapshot(proto::Telemetry& t) {
  t.v = gVolts.load();
  t.i = gAmps.load();
  t.p = t.v * t.i;
  t.pan = gPan.load();
  t.tilt = gTilt.load();
  t.mode = mode();
  for (int k = 0; k < 4; ++k) t.ldr[k] = gLdr[k].load();
  t.hasImu = gHasImu.load();
  t.pitch = gPitch.load();
  t.roll = gRoll.load();
  t.air = gAir.load();
  t.hasChip = gHasChip.load();
  t.chip = gChip.load();
  t.hasLoc = gHasLoc.load();
  t.lat = gLat.load();
  t.lon = gLon.load();
}

void setup() {
  Serial.begin(115200);
  gPrefs.begin("solar", false);
  const uint8_t savedMode = gPrefs.getUChar("mode", static_cast<uint8_t>(proto::Mode::Auto));
  gMode.store(savedMode <= static_cast<uint8_t>(proto::Mode::Manual) ? savedMode : 0);
  if (gPrefs.getBool("hasLoc", false)) {
    gLat.store(gPrefs.getFloat("lat", 0.f));
    gLon.store(gPrefs.getFloat("lon", 0.f));
    gHasLoc.store(true);
  }

  ledcAttach(kPanServoPin, kServoHz, kServoBits);
  ledcAttach(kTiltServoPin, kServoHz, kServoBits);
  analogReadResolution(12);
  for (int pin : kLdrPins) analogSetPinAttenuation(pin, ADC_11db);  // full 0..3.3 V range
  Wire.begin(kI2cSda, kI2cScl, 400000);
  xTaskCreatePinnedToCore(controlTask, "control", 4096, nullptr, 5, nullptr, 1);
  xTaskCreatePinnedToCore(sensorTask, "sensor", 4096, nullptr, 3, nullptr, 1);
  netStart();
  Serial.printf("Solar tracker up. Mode %s, MPU6050 %s\n",
                mode() == proto::Mode::Auto ? "auto" : "manual",
                gHasImu.load() ? "found" : "pending");
}

void loop() { vTaskDelete(nullptr); }
