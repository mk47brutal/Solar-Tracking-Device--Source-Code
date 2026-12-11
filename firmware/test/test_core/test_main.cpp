#include <unity.h>

#include <cstring>
#include <initializer_list>

#include "failsafe.h"
#include "protocol.h"
#include "tracker.h"

void setUp() {}
void tearDown() {}

// Bytes produced by @msgpack/msgpack encode({t:"joy",x:-1000,y:250}).
static const uint8_t kJoy[] = {0x83, 0xa1, 't', 0xa3, 'j', 'o', 'y', 0xa1, 'x', 0xd1, 0xfc, 0x18,
                               0xa1, 'y', 0xcc, 0xfa};
static const uint8_t kPing[] = {0x81, 0xa1, 't', 0xa4, 'p', 'i', 'n', 'g'};

void test_decode_joy() {
  proto::Inbound j;
  TEST_ASSERT_EQUAL(proto::FrameType::Joy, proto::decode(kJoy, sizeof kJoy, j));
  TEST_ASSERT_EQUAL_INT16(-1000, j.joy.x);
  TEST_ASSERT_EQUAL_INT16(250, j.joy.y);
}

void test_decode_ping() {
  proto::Inbound j;
  TEST_ASSERT_EQUAL(proto::FrameType::Ping, proto::decode(kPing, sizeof kPing, j));
}

void test_rejects_truncated() {
  proto::Inbound j;
  for (size_t n = 0; n < sizeof kJoy; ++n)
    TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(kJoy, n, j));
}

void test_rejects_out_of_range() {
  const uint8_t f[] = {0x83, 0xa1, 't', 0xa3, 'j', 'o', 'y', 0xa1, 'x', 0xcd, 0x03, 0xe9, 0xa1, 'y', 0x00};
  proto::Inbound j;
  TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(f, sizeof f, j));
}

// encode({t:"auth",user:"admin",pass:"test-pass-1"}) from @msgpack/msgpack.
static const uint8_t kAuth[] = {0x83, 0xa1, 't', 0xa4, 'a', 'u', 't', 'h', 0xa4, 'u', 's', 'e', 'r',
                                0xa5, 'a', 'd', 'm', 'i', 'n', 0xa4, 'p', 'a', 's', 's', 0xab, 't',
                                'e', 's', 't', '-', 'p', 'a', 's', 's', '-', '1'};

void test_decode_auth() {
  proto::Inbound in;
  TEST_ASSERT_EQUAL(proto::FrameType::Auth, proto::decode(kAuth, sizeof kAuth, in));
  TEST_ASSERT_EQUAL_STRING("admin", in.user);
  TEST_ASSERT_EQUAL_STRING("test-pass-1", in.pass);
}

void test_rejects_short_password() {
  const uint8_t f[] = {0x83, 0xa1, 't', 0xa4, 'a', 'u', 't', 'h', 0xa4, 'u', 's', 'e', 'r',
                       0xa1, 'a', 0xa4, 'p', 'a', 's', 's', 0xa3, 'a', 'b', 'c'};
  proto::Inbound in;
  TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(f, sizeof f, in));
}

// Expected bytes: encode({t:"hello",role:"admin"}) and encode({t:"denied"}).
void test_encode_hello_denied() {
  const uint8_t hello[] = {0x82, 0xa1, 't', 0xa5, 'h', 'e', 'l', 'l', 'o', 0xa4, 'r', 'o', 'l', 'e',
                           0xa5, 'a', 'd', 'm', 'i', 'n'};
  const uint8_t denied[] = {0x81, 0xa1, 't', 0xa6, 'd', 'e', 'n', 'i', 'e', 'd'};
  uint8_t buf[32];
  TEST_ASSERT_EQUAL(sizeof hello, proto::encodeHello(proto::Role::Admin, buf, sizeof buf));
  TEST_ASSERT_EQUAL_MEMORY(hello, buf, sizeof hello);
  TEST_ASSERT_EQUAL(sizeof denied, proto::encodeDenied(buf, sizeof buf));
  TEST_ASSERT_EQUAL_MEMORY(denied, buf, sizeof denied);
}

static bool contains(const uint8_t* buf, size_t n, const char* key) {
  const size_t len = std::strlen(key);
  for (size_t k = 0; k + len + 1 <= n; ++k)
    if (buf[k] == (0xa0 | len) && std::memcmp(buf + k + 1, key, len) == 0) return true;
  return false;
}

static proto::Telemetry fullTel() {
  proto::Telemetry t;
  t.v = 18.2f; t.i = 0.41f; t.p = 7.46f; t.pan = 92.f; t.tilt = 45.5f; t.rssi = -61;
  t.mode = proto::Mode::Auto;
  const uint16_t l[4] = {100, 2000, 4095, 0};
  std::memcpy(t.ldr, l, sizeof l);
  t.hasImu = true; t.pitch = -12.5f; t.roll = 3.f; t.air = 31.f;
  t.hasChip = true; t.chip = 48.f;
  t.hasLoc = true; t.lat = 33.68f; t.lon = 73.05f;
  std::strcpy(t.ip, "192.168.4.1");
  return t;
}

void test_encode_telemetry_admin() {
  uint8_t buf[proto::kTelemetryMax];
  const size_t n = proto::encodeTelemetry(fullTel(), proto::Role::Admin, buf, sizeof buf);
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_EQUAL_HEX8(0xde, buf[0]);  // 16 fields: map16
  TEST_ASSERT_EQUAL_HEX8(16, buf[2]);
  for (const char* k : {"v", "i", "pan", "mode", "auto", "ldr", "pitch", "air", "chip", "lat", "ip"})
    TEST_ASSERT_TRUE_MESSAGE(contains(buf, n, k), k);
  TEST_ASSERT_EQUAL(0u, proto::encodeTelemetry(fullTel(), proto::Role::Admin, buf, 10));
}

void test_encode_telemetry_viewer_subset() {
  uint8_t buf[proto::kTelemetryMax];
  const size_t n = proto::encodeTelemetry(fullTel(), proto::Role::Viewer, buf, sizeof buf);
  TEST_ASSERT_EQUAL_HEX8(0x84, buf[0]);  // t, v, lat, lon
  TEST_ASSERT_TRUE(contains(buf, n, "lat"));
  for (const char* k : {"i", "pan", "ldr", "ip", "chip", "mode"})
    TEST_ASSERT_FALSE_MESSAGE(contains(buf, n, k), k);
  proto::Telemetry t = fullTel();
  t.hasLoc = false;
  TEST_ASSERT_GREATER_THAN(0, proto::encodeTelemetry(t, proto::Role::Viewer, buf, sizeof buf));
  TEST_ASSERT_EQUAL_HEX8(0x82, buf[0]);
}

// encode({t:"view"}), encode({t:"mode",m:"auto"}), encode({t:"loc",lat:33.5,lon:-73})
static const uint8_t kView[] = {0x81, 0xa1, 't', 0xa4, 'v', 'i', 'e', 'w'};
static const uint8_t kMode[] = {0x82, 0xa1, 't', 0xa4, 'm', 'o', 'd', 'e', 0xa1, 'm',
                                0xa4, 'a', 'u', 't', 'o'};
static const uint8_t kLoc[] = {0x83, 0xa1, 't', 0xa3, 'l', 'o', 'c', 0xa3, 'l', 'a', 't',
                               0xcb, 0x40, 0x40, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00,
                               0xa3, 'l', 'o', 'n', 0xd0, 0xb7};

void test_decode_view_mode_loc() {
  proto::Inbound in;
  TEST_ASSERT_EQUAL(proto::FrameType::View, proto::decode(kView, sizeof kView, in));
  TEST_ASSERT_EQUAL(proto::FrameType::Mode, proto::decode(kMode, sizeof kMode, in));
  TEST_ASSERT_EQUAL(proto::Mode::Auto, in.mode);
  TEST_ASSERT_EQUAL(proto::FrameType::Loc, proto::decode(kLoc, sizeof kLoc, in));
  TEST_ASSERT_EQUAL_FLOAT(33.5f, in.lat);
  TEST_ASSERT_EQUAL_FLOAT(-73.f, in.lon);
}

void test_rejects_bad_loc_and_mode() {
  // lat 91 as positive fixint
  const uint8_t badLat[] = {0x83, 0xa1, 't', 0xa3, 'l', 'o', 'c', 0xa3, 'l', 'a', 't', 0x5b,
                            0xa3, 'l', 'o', 'n', 0x00};
  const uint8_t badMode[] = {0x82, 0xa1, 't', 0xa4, 'm', 'o', 'd', 'e', 0xa1, 'm',
                             0xa5, 't', 'u', 'r', 'b', 'o'};
  const uint8_t viewExtra[] = {0x82, 0xa1, 't', 0xa4, 'v', 'i', 'e', 'w', 0xa1, 'm', 0xa4, 'a', 'u', 't', 'o'};
  proto::Inbound in;
  TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(badLat, sizeof badLat, in));
  TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(badMode, sizeof badMode, in));
  TEST_ASSERT_EQUAL(proto::FrameType::Invalid, proto::decode(viewExtra, sizeof viewExtra, in));
}

void test_sun_axes() {
  const uint16_t even[4] = {2000, 2000, 2000, 2000};
  proto::Joy j = sunAxes(even);
  TEST_ASSERT_EQUAL_INT16(0, j.x);
  TEST_ASSERT_EQUAL_INT16(0, j.y);

  const uint16_t rightBright[4] = {1000, 3000, 1000, 3000};
  j = sunAxes(rightBright);
  TEST_ASSERT_EQUAL_INT16(1000, j.x);  // 50% imbalance > full scale
  TEST_ASSERT_EQUAL_INT16(0, j.y);

  const uint16_t bottomBright[4] = {1800, 1800, 2200, 2200};  // 10% imbalance
  j = sunAxes(bottomBright);
  TEST_ASSERT_EQUAL_INT16(0, j.x);
  TEST_ASSERT_EQUAL_INT16(-400, j.y);

  const uint16_t nearlyEven[4] = {2000, 2100, 2000, 2100};  // ~2.4%: inside deadband
  TEST_ASSERT_EQUAL_INT16(0, sunAxes(nearlyEven).x);

  const uint16_t dark[4] = {10, 300, 10, 10};
  j = sunAxes(dark);
  TEST_ASSERT_EQUAL_INT16(0, j.x);
  TEST_ASSERT_EQUAL_INT16(0, j.y);

  TrackerConfig inv;
  inv.invertPan = true;
  TEST_ASSERT_EQUAL_INT16(-1000, sunAxes(rightBright, inv).x);

  TrackerConfig darkHigh;
  darkHigh.brightIsHigh = false;  // readings drop with light: left is brighter here
  TEST_ASSERT_EQUAL_INT16(-1000, sunAxes(rightBright, darkHigh).x);
}

void test_failsafe() {
  Failsafe fs(1000);
  TEST_ASSERT_TRUE(fs.tripped(0));  // never fed: motion stays zero
  fs.feed(500);
  TEST_ASSERT_FALSE(fs.tripped(1500));
  TEST_ASSERT_TRUE(fs.tripped(1501));
  fs.feed(0xFFFFFF00u);  // millis() wraparound
  TEST_ASSERT_FALSE(fs.tripped(0x000000F0u));
}

void test_average() {
  Average16 a;
  a.push(100);
  TEST_ASSERT_EQUAL_FLOAT(100.f, a.value());
  for (int k = 0; k < 16; ++k) a.push(200);
  TEST_ASSERT_EQUAL_FLOAT(200.f, a.value());
}

void test_step_angle_clamps() {
  TEST_ASSERT_EQUAL_FLOAT(180.f, stepAngle(179.f, 1000, 90.f, 0.02f * 10));
  TEST_ASSERT_EQUAL_FLOAT(0.f, stepAngle(0.5f, -1000, 90.f, 0.02f));
  TEST_ASSERT_EQUAL_FLOAT(91.8f, stepAngle(90.f, 1000, 90.f, 0.02f));
}

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_decode_joy);
  RUN_TEST(test_decode_ping);
  RUN_TEST(test_rejects_truncated);
  RUN_TEST(test_rejects_out_of_range);
  RUN_TEST(test_decode_auth);
  RUN_TEST(test_rejects_short_password);
  RUN_TEST(test_encode_hello_denied);
  RUN_TEST(test_encode_telemetry_admin);
  RUN_TEST(test_encode_telemetry_viewer_subset);
  RUN_TEST(test_decode_view_mode_loc);
  RUN_TEST(test_rejects_bad_loc_and_mode);
  RUN_TEST(test_sun_axes);
  RUN_TEST(test_failsafe);
  RUN_TEST(test_average);
  RUN_TEST(test_step_angle_clamps);
  return UNITY_END();
}

// Host: pio test -e native. Device: pio test -e esp32dev (runs on the board over USB).
#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000);  // let the serial monitor attach
  runAllTests();
}
void loop() {}
#else
int main() { return runAllTests(); }
#endif
