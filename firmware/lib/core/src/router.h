#pragma once
// Per-connection auth and control arbitration. Pure logic, host-tested.
// Owned by the net task only: not thread-safe on purpose.
#include <cstddef>
#include <cstdint>

#include "protocol.h"

namespace net {

// High byte = transport, low 24 bits = transport-specific handle.
using ClientId = uint32_t;
enum class Via : uint8_t { Ws = 1, Ble = 2, Cloud = 3 };
constexpr ClientId makeId(Via v, uint32_t handle) {
  return (static_cast<uint32_t>(v) << 24) | (handle & 0xffffff);
}
constexpr Via viaOf(ClientId id) { return static_cast<Via>(id >> 24); }
constexpr uint32_t handleOf(ClientId id) { return id & 0xffffff; }

constexpr size_t kMaxClients = 8;
constexpr uint8_t kMaxFailures = 5;
constexpr uint32_t kLockoutMs = 30000;

// Rejects login attempts for kLockoutMs after kMaxFailures consecutive failures (all clients).
class AuthGate {
 public:
  AuthGate(const char* user, const char* pass);
  enum class Verdict : uint8_t { Ok, Wrong, LockedOut };
  Verdict check(const char* user, const char* pass, uint32_t nowMs);

 private:
  char user_[proto::kUserMax + 1] = {};
  char pass_[proto::kPassMax + 1] = {};
  size_t userLen_ = 0, passLen_ = 0;
  uint8_t failures_ = 0;
  uint32_t lockedAt_ = 0;
  bool locked_ = false;
};

struct Result {
  enum class Reply : uint8_t { None, Hello, Denied } reply = Reply::None;
  proto::Role role = proto::Role::Viewer;  // for Reply::Hello
  bool close = false;   // close the connection after sending the reply
  bool setJoy = false;  // apply `joy` to the control loop
  bool feed = false;    // feed the failsafe
  proto::Joy joy;
  bool setMode = false;  // admin switched auto/manual
  proto::Mode mode = proto::Mode::Manual;
  bool setLoc = false;  // admin set coordinates
  float lat = 0, lon = 0;
};

class Router {
 public:
  Router(const char* user, const char* pass) : gate_(user, pass) {}

  // preAuthed: the cloud link is authenticated by its device token and relays only admins.
  // Returns false when the client table is full; the caller must drop the connection.
  bool connected(ClientId id, bool preAuthed);
  // Returns true if this client held control: the caller must zero motion.
  bool disconnected(ClientId id);
  Result onFrame(ClientId id, const uint8_t* data, size_t len, uint32_t nowMs);
  // Logged in, as admin or viewer.
  bool isAuthed(ClientId id) const;
  bool isAdmin(ClientId id) const;
  ClientId holder() const { return holder_; }

 private:
  struct Slot {
    ClientId id = 0;
    bool used = false, authed = false, admin = false;
  };
  Slot* find(ClientId id);
  const Slot* find(ClientId id) const;
  bool holderActive(uint32_t nowMs) const;

  AuthGate gate_;
  Slot slots_[kMaxClients];
  ClientId holder_ = 0;  // 0 = nobody
  uint32_t holderLastMs_ = 0;
  bool holderDeflected_ = false;
};

}  // namespace net
