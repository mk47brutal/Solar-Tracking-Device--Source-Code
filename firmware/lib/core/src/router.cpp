#include "router.h"

#include <cstring>

namespace net {

namespace {

size_t copyCapped(char* dst, const char* src, size_t cap) {
  size_t n = std::strlen(src);
  if (n > cap) n = cap;
  std::memcpy(dst, src, n);
  dst[n] = '\0';
  return n;
}

// Returns 0 when equal. Time depends only on the stored length, not on where they differ.
uint8_t ctDiff(const char* stored, size_t storedLen, const char* attempt) {
  const size_t n = std::strlen(attempt);
  uint8_t diff = static_cast<uint8_t>(n != storedLen);
  for (size_t k = 0; k < storedLen; ++k) {
    const char a = k < n ? attempt[k] : 0;
    diff |= static_cast<uint8_t>(a ^ stored[k]);
  }
  return diff;
}

}  // namespace

AuthGate::AuthGate(const char* user, const char* pass) {
  userLen_ = copyCapped(user_, user, proto::kUserMax);
  passLen_ = copyCapped(pass_, pass, proto::kPassMax);
}

AuthGate::Verdict AuthGate::check(const char* user, const char* pass, uint32_t nowMs) {
  if (locked_) {
    if (nowMs - lockedAt_ < kLockoutMs) return Verdict::LockedOut;
    locked_ = false;
    failures_ = 0;
  }
  // Both compared every time, so timing does not reveal whether the username was right.
  const uint8_t diff = ctDiff(user_, userLen_, user) | ctDiff(pass_, passLen_, pass);
  const bool configured = userLen_ >= 1 && passLen_ >= proto::kPassMin;
  if (diff == 0 && configured) {
    failures_ = 0;
    return Verdict::Ok;
  }
  if (++failures_ >= kMaxFailures) {
    locked_ = true;
    lockedAt_ = nowMs;
  }
  return Verdict::Wrong;
}

Router::Slot* Router::find(ClientId id) {
  for (auto& s : slots_)
    if (s.used && s.id == id) return &s;
  return nullptr;
}

const Router::Slot* Router::find(ClientId id) const {
  for (const auto& s : slots_)
    if (s.used && s.id == id) return &s;
  return nullptr;
}

bool Router::connected(ClientId id, bool preAuthed) {
  if (Slot* s = find(id)) {  // handle reuse after a missed disconnect
    s->authed = s->admin = preAuthed;
    return true;
  }
  for (auto& s : slots_) {
    if (!s.used) {
      s = Slot{id, true, preAuthed, preAuthed};
      return true;
    }
  }
  return false;
}

bool Router::disconnected(ClientId id) {
  if (Slot* s = find(id)) *s = Slot{};
  if (holder_ != id || id == 0) return false;
  holder_ = 0;
  holderDeflected_ = false;
  return true;
}

bool Router::isAuthed(ClientId id) const {
  const Slot* s = find(id);
  return s && s->authed;
}

bool Router::isAdmin(ClientId id) const {
  const Slot* s = find(id);
  return s && s->authed && s->admin;
}

// Someone is actively steering: deflected stick and frames still arriving.
bool Router::holderActive(uint32_t nowMs) const {
  return holder_ != 0 && holderDeflected_ && nowMs - holderLastMs_ <= proto::kFailsafeTimeoutMs;
}

Result Router::onFrame(ClientId id, const uint8_t* data, size_t len, uint32_t nowMs) {
  Result r;
  Slot* s = find(id);
  if (!s) return r;

  proto::Inbound in;
  switch (proto::decode(data, len, in)) {
    case proto::FrameType::Auth: {
      if (s->authed && s->admin) {
        r.reply = Result::Reply::Hello;
        r.role = proto::Role::Admin;
        return r;
      }
      if (gate_.check(in.user, in.pass, nowMs) == AuthGate::Verdict::Ok) {
        s->authed = s->admin = true;
        r.reply = Result::Reply::Hello;
        r.role = proto::Role::Admin;
      } else {
        r.reply = Result::Reply::Denied;
        r.close = true;
      }
      return r;
    }
    case proto::FrameType::View: {
      // Read-only access needs no password. An admin connection keeps its role.
      if (!s->authed) s->authed = true;
      r.reply = Result::Reply::Hello;
      r.role = s->admin ? proto::Role::Admin : proto::Role::Viewer;
      return r;
    }
    case proto::FrameType::Mode:
      if (!s->authed || !s->admin) return r;
      r.setMode = true;
      r.mode = in.mode;
      return r;
    case proto::FrameType::Loc:
      if (!s->authed || !s->admin) return r;
      r.setLoc = true;
      r.lat = in.lat;
      r.lon = in.lon;
      return r;
    case proto::FrameType::Joy: {
      if (!s->authed || !s->admin) return r;
      if (holder_ != id && holderActive(nowMs)) return r;  // someone else is steering
      holder_ = id;
      holderLastMs_ = nowMs;
      holderDeflected_ = in.joy.x != 0 || in.joy.y != 0;
      r.setJoy = true;
      r.feed = true;
      r.joy = in.joy;
      return r;
    }
    case proto::FrameType::Ping:
      if (s->authed && s->admin && holder_ == id) {
        holderLastMs_ = nowMs;
        r.feed = true;
      }
      return r;
    default:
      return r;  // invalid frames are dropped and never feed the failsafe
  }
}

}  // namespace net
