#pragma once
// Sun tracking from four LDRs. Pure logic, host-tested.
//
// The LDRs sit in a cross around a divider on the panel: top-left, top-right, bottom-left,
// bottom-right. When the panel faces the light all four read the same; when it is off-axis
// one side is shaded. The imbalance becomes a rate command in the same units as the joystick,
// so auto and manual share stepAngle() and the servo limits.
#include <cstdint>

#include "protocol.h"

struct TrackerConfig {
  // Total of all four readings below this means night or heavy shade: hold position.
  uint32_t darkTotal = 400;
  // Relative imbalance (0..1) ignored, so the panel does not hunt around the sun.
  float deadband = 0.06f;
  // Imbalance that gives full speed: 0.25 means a 25% brighter side moves at max rate.
  float fullScale = 0.25f;
  // Flip if the panel moves away from the light (depends on how the servos are mounted).
  bool invertPan = false, invertTilt = false;
  // true when more light gives a higher reading (LDR to 3.3 V, fixed resistor to GND).
  bool brightIsHigh = true;
};

enum Ldr : uint8_t { TopLeft = 0, TopRight = 1, BottomLeft = 2, BottomRight = 3 };

namespace tracker_detail {
inline int16_t axisFrom(float a, float b, const TrackerConfig& c) {
  const float sum = a + b;
  if (sum <= 0.f) return 0;
  const float err = (a - b) / sum;  // -1..1
  const float mag = err < 0 ? -err : err;
  if (mag < c.deadband) return 0;
  float cmd = err / c.fullScale;
  if (cmd > 1.f) cmd = 1.f;
  if (cmd < -1.f) cmd = -1.f;
  const float scaled = cmd * proto::kJoyMax;
  return static_cast<int16_t>(scaled < 0 ? scaled - 0.5f : scaled + 0.5f);  // round
}
}  // namespace tracker_detail

// Rate command toward the brightest direction. x > 0 turns right (pan up), y > 0 tilts up.
inline proto::Joy sunAxes(const uint16_t raw[4], const TrackerConfig& c = {}) {
  float v[4];
  uint32_t total = 0;
  for (int k = 0; k < 4; ++k) {
    const uint16_t r = raw[k] > 4095 ? 4095 : raw[k];
    v[k] = static_cast<float>(c.brightIsHigh ? r : 4095 - r);
    total += static_cast<uint32_t>(v[k]);
  }
  proto::Joy j;
  if (total < c.darkTotal) return j;
  const float right = v[TopRight] + v[BottomRight], left = v[TopLeft] + v[BottomLeft];
  const float top = v[TopLeft] + v[TopRight], bottom = v[BottomLeft] + v[BottomRight];
  j.x = tracker_detail::axisFrom(right, left, c);
  j.y = tracker_detail::axisFrom(top, bottom, c);
  if (c.invertPan) j.x = static_cast<int16_t>(-j.x);
  if (c.invertTilt) j.y = static_cast<int16_t>(-j.y);
  return j;
}
