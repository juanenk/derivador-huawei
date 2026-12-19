// web.cpp - Interfaz web y API JSON
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <WiFi.h>
extern const char* gIpMode;
#include "display.h"
#include "app.h"
#include "web_page.h"

// El WebServer de Arduino atiende las conexiones de una en una y espera hasta 5 s a que cada una
// diga algo. Los navegadores abren conexiones de reserva que no usan, y cada una lo dejaba parado
// 5 s. Aquí esperan varias a la vez y solo se le pasa la que ya tiene una petición.
class ParallelWebServer : public WebServer {
 public:
  using WebServer::WebServer;
  void handleClient() override {
    if (_currentStatus != HC_NONE) { WebServer::handleClient(); return; }
    uint32_t now = millis();
    for (Slot& s : slots_) {
      if (s.used) continue;
      WiFiClient c = _server.available();
      if (!c) break;
      s.client = c; s.since = now; s.used = true;
    }
    // Todas ocupadas y alguien más esperando: fuera la más antigua que siga callada
    Slot* oldest = nullptr;
    for (int n = 0; n < SLOTS; n++) {
      Slot& s = slots_[(next_ + n) % SLOTS];
      if (!s.used) continue;
      if (s.client.available() > 0) {
        next_ = (next_ + n + 1) % SLOTS;
        _currentClient = s.client;
        release(s);
        _currentStatus = HC_WAIT_READ;
        _statusChange = now;
        WebServer::handleClient();
        return;
      }
      if (!s.client.connected() || now - s.since > HTTP_MAX_DATA_WAIT) { release(s); continue; }
      if (!oldest || now - s.since > now - oldest->since) oldest = &s;
    }
    bool full = true;
    for (Slot& s : slots_) if (!s.used) full = false;
    if (full && oldest && now - oldest->since > 300 && _server.hasClient()) release(*oldest);
  }

 private:
  static const int SLOTS = 5;
  struct Slot { WiFiClient client; uint32_t since = 0; bool used = false; };
  static void release(Slot& s) { s.client = WiFiClient(); s.used = false; }
  Slot slots_[SLOTS];
  int next_ = 0;
};

static ParallelWebServer server(80);
static HTTPUpdateServer updater;
static bool rebootPending = false;
static uint32_t rebootAt = 0;
static const char* rebootWhy = "";

void statusToJson(const AppStatus& s, const AppConfig& c, JsonObject o) {
  o["fw"] = FW_VERSION;
  o["uptime"] = millis() / 1000;
  o["bootWhy"] = gBootWhy;
  o["heap"] = ESP.getFreeHeap();
  o["heapMin"] = ESP.getMinFreeHeap();      // lo mínimo que ha llegado a quedar libre
  o["heapBlock"] = ESP.getMaxAllocHeap();   // mayor trozo seguido: el TLS necesita unos 40 kB
  o["ip"] = WiFi.localIP().toString();
  o["rssi"] = WiFi.RSSI();
  o["ipMode"] = gIpMode;
  wifiStatusJson(o);
  o["state"] = ctrlStateName(s.out.state);
  o["enabled"] = c.controlEnabled;
  o["dataOk"] = s.hw.ok;
  o["error"] = s.hw.lastError;
  o["okCount"] = s.hw.okCount;
  o["errCount"] = s.hw.errCount;
  o["pvInputW"] = s.hw.pvInputW;
  o["inverterW"] = s.hw.activeW;
  o["inverterMaxW"] = s.hw.pMaxW;
  o["meterRawW"] = s.hw.meterW;
  o["gridImportW"] = s.gridImportW;
  if (s.hw.phasesOk) {
    JsonArray ph = o["phaseImportW"].to<JsonArray>();
    float sg = c.invertGridSign ? 1.0f : -1.0f;
    for (int k = 0; k < 3; k++) ph.add(sg * s.hw.phaseW[k]);
  }
  o["demandW"] = s.out.demandW;
  o["capacityW"] = s.capacityW;
  o["divertedW"] = s.divertedW;
  JsonArray d = o["duty"].to<JsonArray>();
  for (int k = 0; k < NUM_CH; k++) d.add(roundf(s.out.duty[k] * 1000) / 10.0f);
  JsonArray r = o["relay"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) r.add(s.out.relay[i]);
  JsonArray rw = o["relayWhy"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) rw.add(relayWhyName(s.out.relayWhy[i]));
  JsonArray rh = o["relayHours"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) rh.add(roundf(s.relayHours[i] * 100) / 100.0f);
  JsonArray rb = o["relayWaitS"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) rb.add(s.relayBackoffS[i]);
  JsonArray rk = o["relayKind"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) rk.add(c.rl[i].enabled ? c.rl[i].kind : -1);
  if (!isnan(s.tempC)) o["tempC"] = s.tempC;
  o["overTemp"] = s.overTemp;
  o["signWarning"] = s.signWarning;
  o["probeFailures"] = s.probeFailures;
  o["kWhToday"] = roundf(s.kWhToday * 100) / 100.0f;
  o["kWhTotal"] = roundf(s.kWhTotal * 10) / 10.0f;
}

static bool auth() {
  const char* pass;
  {
    Lock l;
    pass = gCfg.adminPass;
    if (!pass[0]) return true;
  }
  if (server.authenticate("admin", pass)) return true;
  server.requestAuthentication();
  return false;
}

static void sendJson(JsonDocument& doc, int code = 200) {
  String s;
  serializeJson(doc, s);
  server.send(code, "application/json", s);
}

static void sendErr(int code, const char* msg) {
  JsonDocument d;
  d["error"] = msg;
  sendJson(d, code);
}

static bool parseBody(JsonDocument& doc) {
  if (!server.hasArg("plain")) { sendErr(400, "Falta el cuerpo JSON"); return false; }
  if (deserializeJson(doc, server.arg("plain"))) { sendErr(400, "JSON no valido"); return false; }
  return true;
}

static void handleStatus() {
  JsonDocument doc;
  {
    Lock l;
    statusToJson(gStatus, gCfg, doc.to<JsonObject>());
  }
  remoteStatusJson(doc["remote"].to<JsonObject>());
  sendJson(doc);
}

static void handleGetConfig() {
  if (!auth()) return;
  JsonDocument doc;
  {
    Lock l;
    configToJson(gCfg, doc.to<JsonObject>(), false);
  }
  sendJson(doc);
}

static void handlePostConfig() {
  if (!auth()) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  bool needReboot;
  bool saved;
  {
    Lock l;
    AppConfig before = gCfg;
    configFromJson(gCfg, doc.as<JsonObjectConst>());
    needReboot = strcmp(before.wifiSsid, gCfg.wifiSsid) || strcmp(before.wifiPass, gCfg.wifiPass) ||
                 strcmp(before.hostname, gCfg.hostname) || before.ssrActiveHigh != gCfg.ssrActiveHigh ||
                 strcmp(before.staticIp, gCfg.staticIp) || strcmp(before.gateway, gCfg.gateway) ||
                 strcmp(before.netmask, gCfg.netmask) || strcmp(before.dns, gCfg.dns);
    saved = configSave(gCfg);
    gCfgVersion++;
  }
  JsonDocument r;
  r["saved"] = saved;
  r["reboot"] = needReboot;
  sendJson(r);
  if (needReboot) { rebootPending = true; rebootAt = millis() + 1500; rebootWhy = "cambio de ajustes"; }
}

static void handleManual() {
  if (!auth()) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  {
    Lock l;
    gManual.cancel = doc["cancel"] | false;
    gManual.ch = doc["ch"] | 0;
    gManual.duty = doc["duty"] | 0.0f;
    uint32_t sec = doc["seconds"] | 60;
    gManual.seconds = sec > 600 ? 600 : sec;  // máximo 10 minutos
    gManual.pending = true;
  }
  JsonDocument r;
  r["ok"] = true;
  sendJson(r);
}

static void handleEnable() {
  if (!auth()) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  {
    Lock l;
    gCfg.controlEnabled = doc["enabled"] | gCfg.controlEnabled;
    configSave(gCfg);
    gCfgVersion++;
  }
  JsonDocument r;
  r["ok"] = true;
  sendJson(r);
}

// Copia de la pantalla OLED (128x64, 1 bit por píxel, formato PBM) para la página web
static void handleScreen() {
  static uint8_t buf[display::SCREEN_PBM_BYTES];
  size_t n = display::screenPbm(buf);
  if (!n) { server.send(404, "text/plain", "Sin pantalla"); return; }
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "image/x-portable-bitmap", (const char*)buf, n);
}

static void handleReboot() {
  if (!auth()) return;
  JsonDocument r;
  r["ok"] = true;
  sendJson(r);
  rebootPending = true;
  rebootAt = millis() + 1000;
  rebootWhy = "pedido desde la web";
}

void webBegin() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  server.on("/api/manual", HTTP_POST, handleManual);
  server.on("/api/enable", HTTP_POST, handleEnable);
  server.on("/api/reboot", HTTP_POST, handleReboot);
  server.on("/api/screen", HTTP_GET, handleScreen);
  server.onNotFound([]() { server.send(404, "text/plain", "No encontrado"); });
  {
    Lock l;
    if (gCfg.adminPass[0]) updater.setup(&server, "/update", "admin", gCfg.adminPass);
    else updater.setup(&server, "/update");
  }
  server.begin();
}

void webLoop() {
  server.handleClient();
  if (rebootPending && (int32_t)(millis() - rebootAt) >= 0) {
    restartBecause(rebootWhy);
    ESP.restart();
  }
}
