#pragma once
// Copy to secrets.h (gitignored) and fill in. These are first-boot defaults only:
// values saved in NVS (namespace "solar") take precedence once provisioning exists.

// Local admin login (web UI over Wi-Fi and Bluetooth). Password 8..64 characters;
// 5 wrong tries lock login for 30 s.
#define SOLAR_ADMIN_USER "admin"
#define SOLAR_ADMIN_PASSWORD "change-me-please"
// Device access point. WPA2 needs 8..63 characters.
#define SOLAR_AP_PASSWORD "change-me-too"

// Optional home Wi-Fi (STA). Leave empty for AP-only.
#define SOLAR_STA_SSID ""
#define SOLAR_STA_PASSWORD ""

// Optional cloud link. Leave SOLAR_CLOUD_HOST empty to disable.
#define SOLAR_CLOUD_HOST ""                  // e.g. "api.example.com"
#define SOLAR_CLOUD_PATH "/v1/device/ws"
#define SOLAR_DEVICE_TOKEN ""                // per-device token issued by the API
// PEM root CA for SOLAR_CLOUD_HOST. TLS is never attempted without it.
#define SOLAR_CLOUD_ROOT_CA ""
