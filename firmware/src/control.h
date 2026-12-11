#pragma once
// Interface from the net task into the control loop. All functions are lock-free and safe
// to call from any task; the control task only ever reads what these write.
#include <cstddef>
#include <cstdint>

#include "protocol.h"

void controlSetJoy(proto::Joy joy);
void controlFeed();
// Immediately zero motion (holder disconnected). The failsafe would catch it within 1 s anyway.
void controlStop();
// Auto = follow the light (LDRs); Manual = follow the joystick. Saved across reboots.
void controlSetMode(proto::Mode mode);
// Saved across reboots. Call from the net task only (writes flash).
void controlSetLocation(float lat, float lon);
// Fills the sensor, motion and location fields. Network fields (ip, rssi) are left to net.cpp.
void telemetrySnapshot(proto::Telemetry& t);
