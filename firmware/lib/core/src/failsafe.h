#pragma once
#include <cstdint>

#include "protocol.h"

// Pure logic, no Arduino: unit-tested on the host. Uses wrap-safe unsigned arithmetic.
class Failsafe {
 public:
  explicit Failsafe(uint32_t timeoutMs = proto::kFailsafeTimeoutMs) : timeout_(timeoutMs) {}
  void feed(uint32_t nowMs) { last_ = nowMs; armed_ = true; }
  bool tripped(uint32_t nowMs) const { return !armed_ || (nowMs - last_) > timeout_; }

 private:
  uint32_t timeout_;
  uint32_t last_ = 0;
  bool armed_ = false;
};

// 16-sample moving average for ADC readings.
class Average16 {
 public:
  void push(uint16_t v) {
    sum_ += v - buf_[idx_];
    buf_[idx_] = v;
    idx_ = (idx_ + 1) & 15;
    if (count_ < 16) ++count_;
  }
  float value() const { return count_ ? static_cast<float>(sum_) / count_ : 0.f; }

 private:
  uint16_t buf_[16] = {};
  uint32_t sum_ = 0;
  uint8_t idx_ = 0, count_ = 0;
};

// Integrates a joystick rate command into an angle, clamped to the servo range.
inline float stepAngle(float angle, int16_t axis, float maxDegPerSec, float dtSec) {
  float a = angle + (static_cast<float>(axis) / proto::kJoyMax) * maxDegPerSec * dtSec;
  return a < 0.f ? 0.f : (a > 180.f ? 180.f : a);
}
