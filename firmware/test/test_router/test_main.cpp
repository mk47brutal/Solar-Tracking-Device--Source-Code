#include <unity.h>

#include <cstring>

#include "router.h"

using net::Result;
using net::Router;

void setUp() {}
void tearDown() {}

// Minimal MessagePack writers for test frames.
static size_t joy(uint8_t* b, int16_t x, int16_t y) {
  size_t n = 0;
  const uint8_t head[] = {0x83, 0xa1, 't', 0xa3, 'j', 'o', 'y', 0xa1, 'x', 0xd1};
  std::memcpy(b, head, sizeof head);
  n = sizeof head;
  b[n++] = static_cast<uint8_t>(x >> 8);
  b[n++] = static_cast<uint8_t>(x);
  b[n++] = 0xa1;
  b[n++] = 'y';
  b[n++] = 0xd1;
  b[n++] = static_cast<uint8_t>(y >> 8);
  b[n++] = static_cast<uint8_t>(y);
  return n;
}
static size_t putStr(uint8_t* b, const char* s) {
  const size_t len = std::strlen(s);
  b[0] = static_cast<uint8_t>(0xa0 | len);
  std::memcpy(b + 1, s, len);
  return len + 1;
}
static size_t auth(uint8_t* b, const char* user, const char* pass) {
  const uint8_t head[] = {0x83, 0xa1, 't', 0xa4, 'a', 'u', 't', 'h'};
  std::memcpy(b, head, sizeof head);
  size_t n = sizeof head;
  n += putStr(b + n, "user");
  n += putStr(b + n, user);
  n += putStr(b + n, "pass");
  n += putStr(b + n, pass);
  return n;
}
static const uint8_t kPing[] = {0x81, 0xa1, 't', 0xa4, 'p', 'i', 'n', 'g'};

constexpr net::ClientId A = net::makeId(net::Via::Ws, 1);
constexpr net::ClientId B = net::makeId(net::Via::Ble, 7);
constexpr net::ClientId C = net::makeId(net::Via::Cloud, 0);

static Result send(Router& r, net::ClientId id, const uint8_t* b, size_t n, uint32_t t) {
  return r.onFrame(id, b, n, t);
}
static Result login(Router& r, net::ClientId id, const char* pass, uint32_t t = 0,
                    const char* user = "admin") {
  uint8_t b[128];
  return send(r, id, b, auth(b, user, pass), t);
}
static Result stick(Router& r, net::ClientId id, int16_t x, int16_t y, uint32_t t) {
  uint8_t b[64];
  return send(r, id, b, joy(b, x, y), t);
}

void test_joy_ignored_before_auth() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  Result res = stick(r, A, 500, 0, 10);
  TEST_ASSERT_FALSE(res.setJoy);
  TEST_ASSERT_FALSE(res.feed);
}

void test_auth_ok_then_drive() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  Result res = login(r, A, "test-pass-1");
  TEST_ASSERT_EQUAL(Result::Reply::Hello, res.reply);
  TEST_ASSERT_FALSE(res.close);
  res = stick(r, A, 500, -200, 10);
  TEST_ASSERT_TRUE(res.setJoy);
  TEST_ASSERT_TRUE(res.feed);
  TEST_ASSERT_EQUAL_INT16(500, res.joy.x);
  TEST_ASSERT_EQUAL_INT16(-200, res.joy.y);
}

void test_wrong_password_denied_and_closed() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  Result res = login(r, A, "test-pass-2");
  TEST_ASSERT_EQUAL(Result::Reply::Denied, res.reply);
  TEST_ASSERT_TRUE(res.close);
  TEST_ASSERT_FALSE(r.isAuthed(A));
}

void test_lockout_after_five_failures() {
  Router r("admin", "test-pass-1");
  for (uint32_t k = 0; k < 5; ++k) {
    r.connected(A, false);
    login(r, A, "wrong-pass-0", k);
    r.disconnected(A);
  }
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Denied, login(r, A, "test-pass-1", 1000).reply);  // locked
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Hello, login(r, A, "test-pass-1", 4 + 30000).reply);
}

void test_prefix_password_rejected() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Denied, login(r, A, "test-pass").reply);
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Denied, login(r, A, "test-pass-12").reply);
}

void test_wrong_username_rejected() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Denied, login(r, A, "test-pass-1", 0, "Admin").reply);
  r.connected(A, false);
  TEST_ASSERT_EQUAL(Result::Reply::Hello, login(r, A, "test-pass-1", 0, "admin").reply);
}

void test_second_client_cannot_steal_active_control() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  r.connected(B, false);
  login(r, A, "test-pass-1");
  login(r, B, "test-pass-1");
  TEST_ASSERT_TRUE(stick(r, A, 1000, 0, 100).setJoy);
  TEST_ASSERT_FALSE(stick(r, B, -1000, 0, 120).setJoy);
  TEST_ASSERT_FALSE(send(r, B, kPing, sizeof kPing, 130).feed);  // B's pings don't feed
  // A centers: B may take over.
  TEST_ASSERT_TRUE(stick(r, A, 0, 0, 150).setJoy);
  TEST_ASSERT_TRUE(stick(r, B, -1000, 0, 160).setJoy);
  TEST_ASSERT_EQUAL_UINT32(B, r.holder());
}

void test_takeover_after_holder_goes_silent() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  r.connected(C, true);  // cloud is pre-authenticated
  login(r, A, "test-pass-1");
  stick(r, A, 1000, 0, 0);
  TEST_ASSERT_FALSE(stick(r, C, 0, 500, 1000).setJoy);
  TEST_ASSERT_TRUE(stick(r, C, 0, 500, 1001).setJoy);
}

void test_holder_disconnect_requests_stop() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  r.connected(B, false);
  login(r, A, "test-pass-1");
  stick(r, A, 1000, 0, 0);
  TEST_ASSERT_FALSE(r.disconnected(B));
  TEST_ASSERT_TRUE(r.disconnected(A));
  TEST_ASSERT_EQUAL_UINT32(0, r.holder());
}

void test_holder_ping_feeds() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  login(r, A, "test-pass-1");
  stick(r, A, 0, 0, 0);
  Result res = send(r, A, kPing, sizeof kPing, 200);
  TEST_ASSERT_TRUE(res.feed);
  TEST_ASSERT_FALSE(res.setJoy);
}

void test_table_full() {
  Router r("admin", "test-pass-1");
  for (uint32_t k = 0; k < net::kMaxClients; ++k)
    TEST_ASSERT_TRUE(r.connected(net::makeId(net::Via::Ws, k + 1), false));
  TEST_ASSERT_FALSE(r.connected(net::makeId(net::Via::Ws, 99), false));
}

static const uint8_t kView[] = {0x81, 0xa1, 't', 0xa4, 'v', 'i', 'e', 'w'};
static const uint8_t kModeAuto[] = {0x82, 0xa1, 't', 0xa4, 'm', 'o', 'd', 'e', 0xa1, 'm',
                                    0xa4, 'a', 'u', 't', 'o'};
// {t:"loc",lat:10,lon:20}
static const uint8_t kLoc[] = {0x83, 0xa1, 't', 0xa3, 'l', 'o', 'c', 0xa3, 'l', 'a', 't', 0x0a,
                               0xa3, 'l', 'o', 'n', 0x14};

void test_viewer_needs_no_password_but_cannot_control() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  Result res = send(r, A, kView, sizeof kView, 0);
  TEST_ASSERT_EQUAL(Result::Reply::Hello, res.reply);
  TEST_ASSERT_EQUAL(proto::Role::Viewer, res.role);
  TEST_ASSERT_TRUE(r.isAuthed(A));
  TEST_ASSERT_FALSE(r.isAdmin(A));
  TEST_ASSERT_FALSE(stick(r, A, 1000, 0, 10).setJoy);
  TEST_ASSERT_FALSE(send(r, A, kModeAuto, sizeof kModeAuto, 20).setMode);
  TEST_ASSERT_FALSE(send(r, A, kLoc, sizeof kLoc, 30).setLoc);
  TEST_ASSERT_FALSE(send(r, A, kPing, sizeof kPing, 40).feed);
}

void test_viewer_can_upgrade_to_admin() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  send(r, A, kView, sizeof kView, 0);
  Result res = login(r, A, "test-pass-1");
  TEST_ASSERT_EQUAL(Result::Reply::Hello, res.reply);
  TEST_ASSERT_EQUAL(proto::Role::Admin, res.role);
  TEST_ASSERT_TRUE(r.isAdmin(A));
}

void test_admin_mode_and_location() {
  Router r("admin", "test-pass-1");
  r.connected(A, false);
  login(r, A, "test-pass-1");
  Result res = send(r, A, kModeAuto, sizeof kModeAuto, 0);
  TEST_ASSERT_TRUE(res.setMode);
  TEST_ASSERT_EQUAL(proto::Mode::Auto, res.mode);
  res = send(r, A, kLoc, sizeof kLoc, 0);
  TEST_ASSERT_TRUE(res.setLoc);
  TEST_ASSERT_EQUAL_FLOAT(10.f, res.lat);
  TEST_ASSERT_EQUAL_FLOAT(20.f, res.lon);
  // A later view frame does not downgrade the admin.
  TEST_ASSERT_EQUAL(proto::Role::Admin, send(r, A, kView, sizeof kView, 0).role);
}

void test_unknown_client_ignored() {
  Router r("admin", "test-pass-1");
  TEST_ASSERT_EQUAL(Result::Reply::None, login(r, A, "test-pass-1").reply);
}

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_joy_ignored_before_auth);
  RUN_TEST(test_auth_ok_then_drive);
  RUN_TEST(test_wrong_password_denied_and_closed);
  RUN_TEST(test_lockout_after_five_failures);
  RUN_TEST(test_prefix_password_rejected);
  RUN_TEST(test_wrong_username_rejected);
  RUN_TEST(test_second_client_cannot_steal_active_control);
  RUN_TEST(test_takeover_after_holder_goes_silent);
  RUN_TEST(test_holder_disconnect_requests_stop);
  RUN_TEST(test_holder_ping_feeds);
  RUN_TEST(test_table_full);
  RUN_TEST(test_unknown_client_ignored);
  RUN_TEST(test_viewer_needs_no_password_but_cannot_control);
  RUN_TEST(test_viewer_can_upgrade_to_admin);
  RUN_TEST(test_admin_mode_and_location);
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
