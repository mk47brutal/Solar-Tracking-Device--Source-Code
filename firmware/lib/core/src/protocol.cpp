#include "protocol.h"

#include <cstring>

namespace proto {
namespace {

struct Reader {
  const uint8_t* p;
  size_t n;
  bool ok = true;

  uint8_t u8() {
    if (n < 1) { ok = false; return 0; }
    --n;
    return *p++;
  }
  uint64_t be(size_t bytes) {
    uint64_t v = 0;
    for (size_t k = 0; k < bytes; ++k) v = (v << 8) | u8();
    return v;
  }
  // Reads a string; returns pointer into buffer and its length.
  bool str(const char*& s, size_t& len) {
    uint8_t b = u8();
    if ((b & 0xe0) == 0xa0) len = b & 0x1f;
    else if (b == 0xd9) len = u8();
    else { ok = false; return false; }
    if (!ok || n < len) { ok = false; return false; }
    s = reinterpret_cast<const char*>(p);
    p += len; n -= len;
    return true;
  }
  // Reads any integer or float as double.
  bool number(double& out) {
    uint8_t b = u8();
    if (!ok) return false;
    if (b <= 0x7f) out = b;
    else if (b >= 0xe0) out = static_cast<int8_t>(b);
    else switch (b) {
      case 0xcc: out = static_cast<double>(be(1)); break;
      case 0xcd: out = static_cast<double>(be(2)); break;
      case 0xce: out = static_cast<double>(be(4)); break;
      case 0xd0: out = static_cast<int8_t>(be(1)); break;
      case 0xd1: out = static_cast<int16_t>(be(2)); break;
      case 0xd2: out = static_cast<int32_t>(be(4)); break;
      case 0xca: { uint32_t r = static_cast<uint32_t>(be(4)); float f; std::memcpy(&f, &r, 4); out = f; break; }
      case 0xcb: { uint64_t r = be(8); double d; std::memcpy(&d, &r, 8); out = d; break; }
      default: ok = false;
    }
    return ok;
  }
};

bool eq(const char* s, size_t len, const char* lit) {
  return std::strlen(lit) == len && std::memcmp(s, lit, len) == 0;
}

int16_t axis(double v, bool& ok) {
  if (!(v >= -kJoyMax && v <= kJoyMax) || v != static_cast<int16_t>(v)) { ok = false; return 0; }
  return static_cast<int16_t>(v);
}

struct Writer {
  uint8_t* p;
  size_t cap, n = 0;
  void u8(uint8_t b) { if (n < cap) p[n] = b; ++n; }
  void str(const char* s) {
    size_t len = std::strlen(s);
    u8(0xa0 | static_cast<uint8_t>(len));
    for (size_t k = 0; k < len; ++k) u8(static_cast<uint8_t>(s[k]));
  }
  void f32(float f) {
    uint32_t r; std::memcpy(&r, &f, 4);
    u8(0xca);
    for (int s = 24; s >= 0; s -= 8) u8(static_cast<uint8_t>(r >> s));
  }
  void i8(int8_t v) { if (v >= -32) u8(static_cast<uint8_t>(v)); else { u8(0xd0); u8(static_cast<uint8_t>(v)); } }
  void u16(uint16_t v) {
    if (v <= 0x7f) { u8(static_cast<uint8_t>(v)); return; }
    u8(0xcd); u8(static_cast<uint8_t>(v >> 8)); u8(static_cast<uint8_t>(v));
  }
  void map(size_t fields) {
    if (fields <= 15) { u8(static_cast<uint8_t>(0x80 | fields)); return; }
    u8(0xde); u8(static_cast<uint8_t>(fields >> 8)); u8(static_cast<uint8_t>(fields));
  }
};

bool finite(double v) { return v == v && v < 1e300 && v > -1e300; }

}  // namespace

FrameType decode(const uint8_t* buf, size_t len, Inbound& out) {
  Reader r{buf, len};
  uint8_t head = r.u8();
  if (!r.ok || (head & 0xf0) != 0x80) return FrameType::Invalid;
  size_t fields = head & 0x0f;

  FrameType type = FrameType::Invalid;
  bool hasX = false, hasY = false, hasUser = false, hasPass = false, ok = true;
  bool hasM = false, hasLat = false, hasLon = false;
  Joy j;
  Mode mode = Mode::Manual;
  double lat = 0, lon = 0;
  const char *user = nullptr, *pass = nullptr;
  size_t userLen = 0, passLen = 0;
  for (size_t k = 0; k < fields && r.ok; ++k) {
    const char* key; size_t klen;
    if (!r.str(key, klen)) break;
    if (eq(key, klen, "t")) {
      const char* v; size_t vlen;
      if (!r.str(v, vlen)) break;
      if (eq(v, vlen, "joy")) type = FrameType::Joy;
      else if (eq(v, vlen, "ping")) type = FrameType::Ping;
      else if (eq(v, vlen, "auth")) type = FrameType::Auth;
      else if (eq(v, vlen, "view")) type = FrameType::View;
      else if (eq(v, vlen, "mode")) type = FrameType::Mode;
      else if (eq(v, vlen, "loc")) type = FrameType::Loc;
      else return FrameType::Invalid;
    } else if (eq(key, klen, "m")) {
      const char* v; size_t vlen;
      if (!r.str(v, vlen)) break;
      if (eq(v, vlen, "auto")) mode = Mode::Auto;
      else if (eq(v, vlen, "manual")) mode = Mode::Manual;
      else return FrameType::Invalid;
      hasM = true;
    } else if (eq(key, klen, "lat") || eq(key, klen, "lon")) {
      const bool isLat = key[1] == 'a';
      double d = 0;
      if (!r.number(d)) break;
      if (!finite(d) || d < (isLat ? -90 : -180) || d > (isLat ? 90 : 180)) return FrameType::Invalid;
      (isLat ? lat : lon) = d;
      (isLat ? hasLat : hasLon) = true;
    } else if (eq(key, klen, "x") || eq(key, klen, "y")) {
      double d = 0;
      if (!r.number(d)) break;
      (key[0] == 'x' ? j.x : j.y) = axis(d, ok);
      (key[0] == 'x' ? hasX : hasY) = true;
    } else if (eq(key, klen, "user")) {
      if (!r.str(user, userLen)) break;
      hasUser = true;
    } else if (eq(key, klen, "pass")) {
      if (!r.str(pass, passLen)) break;
      hasPass = true;
    } else {
      return FrameType::Invalid;  // unknown key: stricter than Zod, which would strip it
    }
  }
  if (!r.ok || !ok || r.n != 0) return FrameType::Invalid;
  if (type == FrameType::Joy) {
    if (!hasX || !hasY || fields != 3) return FrameType::Invalid;
    out.joy = j;
  } else if (type == FrameType::Ping) {
    if (fields != 1) return FrameType::Invalid;
  } else if (type == FrameType::Auth) {
    if (!hasUser || !hasPass || fields != 3) return FrameType::Invalid;
    if (userLen < 1 || userLen > kUserMax || passLen < kPassMin || passLen > kPassMax)
      return FrameType::Invalid;
    std::memcpy(out.user, user, userLen);
    out.user[userLen] = '\0';
    std::memcpy(out.pass, pass, passLen);
    out.pass[passLen] = '\0';
  } else if (type == FrameType::View) {
    if (fields != 1) return FrameType::Invalid;
  } else if (type == FrameType::Mode) {
    if (!hasM || fields != 2) return FrameType::Invalid;
    out.mode = mode;
  } else if (type == FrameType::Loc) {
    if (!hasLat || !hasLon || fields != 3) return FrameType::Invalid;
    out.lat = static_cast<float>(lat);
    out.lon = static_cast<float>(lon);
  }
  // Keys from another frame type (e.g. "x" in a ping) were counted in `fields`, so the
  // exact-count checks above reject them.
  return type;
}

size_t encodeTelemetry(const Telemetry& t, Role role, uint8_t* buf, size_t cap) {
  Writer w{buf, cap};
  const bool admin = role == Role::Admin;
  const bool hasIp = t.ip[0] != '\0';
  size_t fields = 2 + (t.hasLoc ? 2 : 0);  // t, v, [lat, lon]
  if (admin) fields += 7 + (t.hasImu ? 3 : 0) + (t.hasChip ? 1 : 0) + (hasIp ? 1 : 0);
  w.map(fields);
  w.str("t"); w.str("tel");
  w.str("v"); w.f32(t.v);
  if (t.hasLoc) {
    w.str("lat"); w.f32(t.lat);
    w.str("lon"); w.f32(t.lon);
  }
  if (admin) {
    w.str("i"); w.f32(t.i);
    w.str("p"); w.f32(t.p);
    w.str("pan"); w.f32(t.pan);
    w.str("tilt"); w.f32(t.tilt);
    w.str("rssi"); w.i8(t.rssi > 0 ? 0 : t.rssi);
    w.str("mode"); w.str(t.mode == Mode::Auto ? "auto" : "manual");
    w.str("ldr"); w.u8(0x94);
    for (uint16_t v : t.ldr) w.u16(v > 4095 ? 4095 : v);
    if (t.hasImu) {
      w.str("pitch"); w.f32(t.pitch);
      w.str("roll"); w.f32(t.roll);
      w.str("air"); w.f32(t.air);
    }
    if (t.hasChip) { w.str("chip"); w.f32(t.chip); }
    if (hasIp) { w.str("ip"); w.str(t.ip); }
  }
  return w.n <= cap ? w.n : 0;
}

size_t encodeHello(Role role, uint8_t* buf, size_t cap) {
  Writer w{buf, cap};
  w.u8(0x82);
  w.str("t"); w.str("hello");
  w.str("role"); w.str(role == Role::Admin ? "admin" : "viewer");
  return w.n <= cap ? w.n : 0;
}

size_t encodeDenied(uint8_t* buf, size_t cap) {
  Writer w{buf, cap};
  w.u8(0x81);
  w.str("t"); w.str("denied");
  return w.n <= cap ? w.n : 0;
}

}  // namespace proto
