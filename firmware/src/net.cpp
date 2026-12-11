// Net task. Library callbacks (AsyncTCP task, NimBLE host task, this task for the cloud
// client) only copy frames into gInbox; netTask() is the single owner of the Router, so no
// connection state is shared between tasks. See docs/decisions.md 013-016.
#include "net.h"

#include <Arduino.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <NimBLEDevice.h>
#include <WebSocketsClient.h>
#include <WiFi.h>
#include <esp_mac.h>

#include <cstring>

#include "config.h"
#include "control.h"
#include "local_ui.h"
#include "protocol.h"
#include "router.h"

namespace {

using net::ClientId;
using net::Via;

static_assert(sizeof(SOLAR_ADMIN_USER) - 1 >= 1 && sizeof(SOLAR_ADMIN_USER) - 1 <= proto::kUserMax,
              "SOLAR_ADMIN_USER must be 1..32 characters");
static_assert(sizeof(SOLAR_ADMIN_PASSWORD) - 1 >= proto::kPassMin &&
                  sizeof(SOLAR_ADMIN_PASSWORD) - 1 <= proto::kPassMax,
              "SOLAR_ADMIN_PASSWORD must be 8..64 characters");
static_assert(sizeof(SOLAR_AP_PASSWORD) - 1 >= 8 && sizeof(SOLAR_AP_PASSWORD) - 1 <= 63,
              "SOLAR_AP_PASSWORD must be 8..63 characters (WPA2)");

constexpr size_t kMaxFrame = 64;  // largest client frame is auth: ~45 bytes
constexpr size_t kMaxWsClients = 6;
constexpr uint32_t kTelemetryPeriodMs = 500;  // 2 Hz
constexpr uint16_t kBleMtu = 185;

struct Msg {
  enum class Kind : uint8_t { Connect, Disconnect, Data } kind;
  ClientId id;
  uint8_t len;
  uint8_t data[kMaxFrame];
};

QueueHandle_t gInbox;
AsyncWebServer gHttp(80);
AsyncWebSocket gWs("/ws");
WebSocketsClient gCloud;
bool gCloudEnabled = false;
bool gCloudUp = false;
NimBLECharacteristic* gBleTx = nullptr;

// Called from library tasks. Never blocks: a full inbox drops the frame, and the failsafe
// covers a dropped joy/ping. Connect/disconnect wait briefly so state is not lost.
void post(Msg::Kind kind, ClientId id, const uint8_t* data = nullptr, size_t len = 0) {
  if (len > kMaxFrame) return;
  Msg m{kind, id, static_cast<uint8_t>(len), {}};
  if (len) std::memcpy(m.data, data, len);
  xQueueSend(gInbox, &m, kind == Msg::Kind::Data ? 0 : pdMS_TO_TICKS(50));
}

// ---- outbound ---------------------------------------------------------------------------

void sendTo(ClientId id, const uint8_t* buf, size_t len) {
  switch (net::viaOf(id)) {
    case Via::Ws:
      gWs.binary(net::handleOf(id), buf, len);
      break;
    case Via::Ble:
      if (gBleTx) gBleTx->notify(buf, len, static_cast<uint16_t>(net::handleOf(id)));
      break;
    case Via::Cloud:
      if (gCloudUp) gCloud.sendBIN(buf, len);
      break;
  }
}

void closeClient(ClientId id) {
  switch (net::viaOf(id)) {
    case Via::Ws:
      gWs.close(net::handleOf(id));
      break;
    case Via::Ble:
      NimBLEDevice::getServer()->disconnect(static_cast<uint16_t>(net::handleOf(id)));
      break;
    case Via::Cloud:
      break;  // never closed by the router: the cloud link is pre-authenticated
  }
}

// ---- WebSocket (local) --------------------------------------------------------------------

void onWsEvent(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void* arg,
               uint8_t* data, size_t len) {
  const ClientId id = net::makeId(Via::Ws, client->id());
  switch (type) {
    case WS_EVT_CONNECT:
      if (gWs.count() > kMaxWsClients) {
        client->close();
        return;
      }
      post(Msg::Kind::Connect, id);
      break;
    case WS_EVT_DISCONNECT:
      post(Msg::Kind::Disconnect, id);
      break;
    case WS_EVT_DATA: {
      // Only whole, unfragmented binary messages. Anything else is not our protocol.
      auto* info = static_cast<AwsFrameInfo*>(arg);
      if (info->final && info->index == 0 && info->len == len && info->opcode == WS_BINARY)
        post(Msg::Kind::Data, id, data, len);
      break;
    }
    default:
      break;
  }
}

void startHttp() {
  gWs.onEvent(onWsEvent);
  gHttp.addHandler(&gWs);
  gHttp.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    AsyncWebServerResponse* res =
        req->beginResponse(200, "text/html", kLocalUiGz, kLocalUiGzLen);
    res->addHeader("Content-Encoding", "gzip");
    res->addHeader("Cache-Control", "no-cache");
    res->addHeader("Content-Security-Policy", kLocalUiCsp);
    res->addHeader("X-Content-Type-Options", "nosniff");
    res->addHeader("Referrer-Policy", "no-referrer");
    req->send(res);
  });
  gHttp.onNotFound([](AsyncWebServerRequest* req) { req->send(404); });
  gHttp.begin();
}

// ---- BLE ----------------------------------------------------------------------------------

class BleServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    post(Msg::Kind::Connect, net::makeId(Via::Ble, info.getConnHandle()));
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int) override {
    post(Msg::Kind::Disconnect, net::makeId(Via::Ble, info.getConnHandle()));
  }
};

class BleRxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    const NimBLEAttValue& v = c->getValue();
    post(Msg::Kind::Data, net::makeId(Via::Ble, info.getConnHandle()), v.data(), v.length());
  }
};

void startBle(const char* name) {
  NimBLEDevice::init(name);
  NimBLEDevice::setMTU(kBleMtu);
  NimBLEServer* server = NimBLEDevice::createServer();
  static BleServerCallbacks serverCb;
  static BleRxCallbacks rxCb;
  server->setCallbacks(&serverCb);
  server->advertiseOnDisconnect(true);
  NimBLEService* svc = server->createService(proto::kBleServiceUuid);
  NimBLECharacteristic* rx = svc->createCharacteristic(
      proto::kBleRxUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  rx->setCallbacks(&rxCb);
  gBleTx = svc->createCharacteristic(proto::kBleTxUuid, NIMBLE_PROPERTY::NOTIFY);
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(proto::kBleServiceUuid);
  adv->setName(name);
  adv->start();
}

// ---- Cloud --------------------------------------------------------------------------------

constexpr ClientId kCloudId = net::makeId(Via::Cloud, 0);

void onCloudEvent(WStype_t type, uint8_t* payload, size_t len) {
  switch (type) {
    case WStype_CONNECTED:
      gCloudUp = true;
      post(Msg::Kind::Connect, kCloudId);
      break;
    case WStype_DISCONNECTED:
      if (gCloudUp) post(Msg::Kind::Disconnect, kCloudId);
      gCloudUp = false;
      break;
    case WStype_BIN:
      post(Msg::Kind::Data, kCloudId, payload, len);
      break;
    default:
      break;
  }
}

void startCloud() {
  if (!*SOLAR_CLOUD_HOST || !*SOLAR_DEVICE_TOKEN || !*SOLAR_CLOUD_ROOT_CA) return;
  static String auth = String("Authorization: Bearer ") + SOLAR_DEVICE_TOKEN;
  gCloud.beginSslWithCA(SOLAR_CLOUD_HOST, 443, SOLAR_CLOUD_PATH, SOLAR_CLOUD_ROOT_CA, "solar.v1");
  gCloud.setExtraHeaders(auth.c_str());
  gCloud.onEvent(onCloudEvent);
  gCloud.setReconnectInterval(5000);
  gCloud.enableHeartbeat(15000, 3000, 2);
  gCloudEnabled = true;
}

// ---- Wi-Fi --------------------------------------------------------------------------------

String deviceName() {
  // Factory MAC from eFuse: stable across boots. WiFi.macAddress() before the Wi-Fi driver
  // starts returns garbage, which gave the access point a different name on every boot.
  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char buf[24];
  snprintf(buf, sizeof buf, "SolarTracker-%02X%02X", mac[4], mac[5]);
  return String(buf);
}

#ifndef SOLAR_AP_NAME
#define SOLAR_AP_NAME ""
#endif

void startWifi(const String& deviceId) {
  // The access point uses the owner's chosen name from secrets.h, else the device id.
  const String name = *SOLAR_AP_NAME ? String(SOLAR_AP_NAME) : deviceId;
  WiFi.mode(*SOLAR_STA_SSID ? WIFI_AP_STA : WIFI_AP);
  WiFi.setSleep(false);  // modem sleep adds 100+ ms latency to joystick frames
  WiFi.softAP(name.c_str(), SOLAR_AP_PASSWORD);
  if (*SOLAR_STA_SSID) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(SOLAR_STA_SSID, SOLAR_STA_PASSWORD);
  }
  if (MDNS.begin("solar")) MDNS.addService("http", "tcp", 80);
  Serial.printf("Wi-Fi access point \"%s\" at %s\n", name.c_str(),
                WiFi.softAPIP().toString().c_str());
}

// Router-assigned address when joined to a router, else the access point's own.
void currentIp(char (&out)[16]) {
  const IPAddress ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP();
  snprintf(out, sizeof out, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
}

// ---- the task -----------------------------------------------------------------------------

void handle(net::Router& router, const Msg& m) {
  switch (m.kind) {
    case Msg::Kind::Connect:
      if (!router.connected(m.id, m.id == kCloudId)) closeClient(m.id);
      if (m.id == kCloudId) {  // tell the Durable Object we're ready
        uint8_t buf[32];
        if (size_t n = proto::encodeHello(proto::Role::Admin, buf, sizeof buf)) sendTo(m.id, buf, n);
      }
      break;
    case Msg::Kind::Disconnect:
      if (router.disconnected(m.id)) controlStop();
      break;
    case Msg::Kind::Data: {
      const net::Result r = router.onFrame(m.id, m.data, m.len, millis());
      if (r.setJoy) controlSetJoy(r.joy);
      if (r.feed) controlFeed();
      if (r.setMode) controlSetMode(r.mode);
      if (r.setLoc) controlSetLocation(r.lat, r.lon);
      uint8_t buf[32];
      size_t n = 0;
      if (r.reply == net::Result::Reply::Hello) n = proto::encodeHello(r.role, buf, sizeof buf);
      if (r.reply == net::Result::Reply::Denied) n = proto::encodeDenied(buf, sizeof buf);
      if (n) sendTo(m.id, buf, n);
      if (r.close) closeClient(m.id);
      break;
    }
  }
}

void broadcastTelemetry(const net::Router& router) {
  proto::Telemetry t;
  telemetrySnapshot(t);
  t.rssi = WiFi.status() == WL_CONNECTED ? static_cast<int8_t>(WiFi.RSSI()) : 0;
  currentIp(t.ip);
  // Admins get everything; viewers only voltage and coordinates (encoded separately).
  uint8_t full[proto::kTelemetryMax], lite[proto::kTelemetryMax];
  const size_t nFull = proto::encodeTelemetry(t, proto::Role::Admin, full, sizeof full);
  const size_t nLite = proto::encodeTelemetry(t, proto::Role::Viewer, lite, sizeof lite);
  if (!nFull || !nLite) return;
  auto pick = [&](ClientId id, const uint8_t*& b, size_t& n) {
    if (!router.isAuthed(id)) return false;
    const bool admin = router.isAdmin(id);
    b = admin ? full : lite;
    n = admin ? nFull : nLite;
    return true;
  };
  const uint8_t* b;
  size_t n;
  for (AsyncWebSocketClient& c : gWs.getClients()) {
    if (pick(net::makeId(Via::Ws, c.id()), b, n) && c.canSend()) c.binary(b, n);  // skip slow clients
  }
  NimBLEServer* ble = NimBLEDevice::getServer();
  for (uint16_t h : ble->getPeerDevices()) {
    // A full frame can exceed the negotiated MTU; notify truncates, so the UI just drops it.
    if (pick(net::makeId(Via::Ble, h), b, n)) gBleTx->notify(b, n, h);
  }
  if (gCloudUp) gCloud.sendBIN(full, nFull);

  // Once, 5 s after boot: dump both frames as hex on USB serial, so a PC can check that the
  // dashboard's decoder accepts exactly what this firmware sends (see docs/wiring.md).
  static bool dumped = false;
  if (!dumped && millis() > 5000) {
    dumped = true;
    auto hex = [](const char* label, const uint8_t* p, size_t n) {
      Serial.print(label);
      for (size_t k = 0; k < n; ++k) Serial.printf("%02x", p[k]);
      Serial.println();
    };
    hex("tel-admin: ", full, nFull);
    hex("tel-viewer: ", lite, nLite);
  }
}

void netTask(void*) {
  static net::Router router(SOLAR_ADMIN_USER, SOLAR_ADMIN_PASSWORD);
  uint32_t lastTel = 0, lastCleanup = 0;
  Msg m;
  for (;;) {
    // Wait up to 10 ms for work, drain what is queued, then service the cloud client and
    // periodic work. Bounded so a busy inbox cannot starve the cloud link or telemetry.
    if (xQueueReceive(gInbox, &m, pdMS_TO_TICKS(10)) == pdTRUE) {
      handle(router, m);
      for (int k = 0; k < 16 && xQueueReceive(gInbox, &m, 0) == pdTRUE; ++k) handle(router, m);
    }
    if (gCloudEnabled && WiFi.status() == WL_CONNECTED) gCloud.loop();
    const uint32_t now = millis();
    // Report router (STA) connection changes on USB serial, so the router IP can be read there.
    if (*SOLAR_STA_SSID) {
      static wl_status_t lastSta = WL_IDLE_STATUS;
      static uint32_t staSince = 0;
      const wl_status_t st = WiFi.status();
      if (st != lastSta) {
        lastSta = st;
        staSince = now;
        if (st == WL_CONNECTED)
          Serial.printf("Router \"%s\": connected, IP %s, signal %d dBm\n", SOLAR_STA_SSID,
                        WiFi.localIP().toString().c_str(), WiFi.RSSI());
        else if (st == WL_NO_SSID_AVAIL)
          Serial.printf("Router \"%s\": not found (check the name; 2.4 GHz only)\n", SOLAR_STA_SSID);
        else if (st == WL_CONNECT_FAILED)
          Serial.printf("Router \"%s\": connection failed (check the password)\n", SOLAR_STA_SSID);
        else if (st == WL_DISCONNECTED && now > 15000)
          Serial.printf("Router \"%s\": disconnected\n", SOLAR_STA_SSID);
      } else if (st != WL_CONNECTED && now - staSince > 20000) {
        staSince = now;
        Serial.printf("Router \"%s\": still not connected (status %d)\n", SOLAR_STA_SSID, st);
      }
    }
    if (now - lastTel >= kTelemetryPeriodMs) {
      lastTel = now;
      broadcastTelemetry(router);
    }
    if (now - lastCleanup >= 1000) {
      lastCleanup = now;
      gWs.cleanupClients(kMaxWsClients);
    }
  }
}

}  // namespace

void netStart() {
  gInbox = xQueueCreate(32, sizeof(Msg));
  const String name = deviceName();
  startWifi(name);
  startHttp();
  startBle(name.c_str());
  startCloud();
  // Core 0 with the Wi-Fi/BLE stacks; the control loop has core 1 to itself.
  xTaskCreatePinnedToCore(netTask, "net", 8192, nullptr, 2, nullptr, 0);
}
