// remote.cpp - Envío del estado a la web remota y recogida de órdenes
//
// Cada 10 s, si está activado, hace un POST con el estado en JSON (el mismo de /api/status,
// más una copia de la pantalla) a la dirección configurada, con la clave en la cabecera
// X-Token. La respuesta puede traer una orden: {"cmd":{"id":7,"enabled":false}}. La orden se
// aplica una vez y se confirma en el siguiente envío ("ack":7).
// Las conexiones salen de KoerSolar: no hace falta abrir puertos en el router.
// Los minutos en que no llegó ningún envío se guardan (backlog.h) y se mandan en "backlog" al volver
// la conexión; la web confirma el último que tiene con "saved".
// La conexión se deja abierta entre envíos: abrirla (TLS) cuesta más que los propios datos y son
// mensajes grandes, que con mala WiFi se pierden. El servidor la cierra a los 5 s sin uso, así que
// entre envíos se le hace una petición mínima (HEAD) cada 4 s.
// Va en su propia tarea para que el TLS (1-2 s) no frene la web ni la pantalla.
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <mbedtls/base64.h>
#include <time.h>
#include "app.h"
#include "backlog.h"
#include "display.h"
#include "root_certs.h"

static const uint32_t INTERVAL_MS = 10000;
static const int BACKLOG_PER_SEND = 20;
RTC_NOINIT_ATTR static Backlog::Store backlogStore;
static Backlog backlog;                 // protegido por gLock
static bool backlogReady = false;       // protegido por gLock
static uint32_t lastOkMs = 0;           // protegido por gLock
static uint32_t lastReachMs = 0;        // protegido por gLock: última respuesta, buena o mala
static bool everReached = false;
static uint32_t sentOk = 0, sentErr = 0;
static char lastErr[64] = "";           // protegido por gLock
static uint32_t ackCmd = 0;             // solo la tarea

// Últimos fallos, para poder mirarlos después
struct Fail { uint32_t ts; uint16_t ms; int8_t rssi; bool reused; char err[32]; };
static const int NFAILS = 10;
static Fail fails[NFAILS];              // protegido por gLock
static uint32_t nFails = 0;
static uint32_t opens = 0, pingErr = 0; // protegido por gLock
static uint32_t reqStart = 0;           // solo la tarea
static bool reqReused = false;

// Conexión con la web, solo de la tarea. http va el último: se destruye antes que sus clientes
struct Conn {
  WiFiClientSecure sec;
  WiFiClient plain;
  HTTPClient http;
};
static Conn* conn = nullptr;
static char connUrl[sizeof(gCfg.remoteUrl)] = "";
static uint32_t lastTalk = 0;           // última respuesta por esta conexión
static const uint32_t KEEP_MS = 3800;   // cada cuánto se le habla
static const uint32_t STALE_MS = 4700;  // con más silencio, el servidor ya la habrá cerrado
static const uint32_t MIN_HEAP = 80000, MIN_BLOCK = 30000;

static void closeConn() { delete conn; conn = nullptr; }

// Prepara una petición, por la conexión abierta si sigue sirviendo o por una nueva
static bool beginReq(const char* base, const String& url, uint16_t timeoutMs) {
  if (conn && (strcmp(connUrl, base) != 0 || millis() - lastTalk > STALE_MS || !conn->http.connected())) closeConn();
  reqReused = conn != nullptr;
  if (!conn) {
    conn = new Conn();
    conn->sec.setCACert(ROOT_CERTS);
    conn->http.setReuse(true);
    conn->http.setConnectTimeout(8000);
    strlcpy(connUrl, base, sizeof(connUrl));
    Lock l;
    opens++;
  }
  reqStart = millis();
  bool https = url.startsWith("https://");
  if (!conn->http.begin(https ? (WiFiClient&)conn->sec : conn->plain, url)) { closeConn(); return false; }
  conn->http.setTimeout(timeoutMs);
  return true;
}

// keep = la respuesta se leyó entera y la conexión puede seguir usándose
static void endReq(bool keep) {
  if (keep) conn->http.end();           // la cierra ella sola si el servidor lo ha pedido
  if (!keep || !conn->http.connected() || ESP.getFreeHeap() < MIN_HEAP || ESP.getMaxAllocHeap() < MIN_BLOCK) closeConn();
  else lastTalk = millis();
}

// Con la conexión ya abierta. Si se ha cerrado, la abrirá el siguiente envío
static void keepAlive() {
  if (millis() - lastTalk > STALE_MS || !conn->http.connected()) { closeConn(); return; }
  String url(connUrl);
  url = url.substring(0, url.lastIndexOf('/') + 1) + "app.css";
  if (!conn->http.begin(url.startsWith("https://") ? (WiFiClient&)conn->sec : conn->plain, url)) { closeConn(); return; }
  conn->http.setTimeout(3000);
  int code = conn->http.sendRequest("HEAD");
  if (code <= 0) { Lock l; pingErr++; }
  endReq(code > 0);
}

static void setResult(bool ok, const char* err) {
  Lock l;
  if (ok) { lastOkMs = millis(); sentOk++; lastErr[0] = 0; }
  else {
    sentErr++;
    strlcpy(lastErr, err, sizeof(lastErr));
    Fail& f = fails[nFails++ % NFAILS];
    uint32_t ms = millis() - reqStart;
    f.ts = (uint32_t)time(nullptr);
    f.ms = ms > 65535 ? 65535 : ms;
    f.rssi = WiFi.RSSI();
    f.reused = reqReused;
    strlcpy(f.err, err, sizeof(f.err));
  }
}

void remoteSample(float grid, float inv, float div, float pv, const float* ph) {
  Lock l;
  if (backlogReady && gCfg.remoteEnabled) backlog.add((uint32_t)time(nullptr), grid, inv, div, pv, ph);
}

// [[minuto, red, inversor, derivada, FV, fase1, fase2, fase3], ...]; sin fases si no se conocen
static void backlogToJson(JsonObject o) {
  Lock l;
  int n = backlog.count();
  if (!n) return;
  JsonArray a = o["backlog"].to<JsonArray>();
  for (int i = 0; i < n && i < BACKLOG_PER_SEND; i++) {
    const Backlog::Rec& r = backlog.at(i);
    JsonArray e = a.add<JsonArray>();
    e.add(r.min);
    for (int k = 0; k < Backlog::NV && r.v[k] != Backlog::NO_PHASE; k++) e.add(r.v[k] * 2);
  }
}

static void sendOnce(const char* url, const char* token) {
  static uint8_t pbm[display::SCREEN_PBM_BYTES];
  static unsigned char b64[1400];
  AppConfig c;
  AppStatus s;
  {
    Lock l;
    c = gCfg;
    s = gStatus;
  }
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  statusToJson(s, c, o);
  o["name"] = c.hostname;
  o["ack"] = ackCmd;
  backlogToJson(o);
  size_t n = display::screenPbm(pbm);
  size_t olen = 0;
  if (n && mbedtls_base64_encode(b64, sizeof(b64) - 1, &olen, pbm + 11, n - 11) == 0) {
    b64[olen] = 0;
    o["screen"] = (const char*)b64;
  }
  String body;
  serializeJson(doc, body);
  doc.clear();

  if (!beginReq(url, url, 10000)) { setResult(false, "Direccion no valida"); return; }
  HTTPClient& http = conn->http;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Token", token);
  uint32_t sentFrom = (uint32_t)time(nullptr);
  int code = http.POST(body);
  String resp = code == 200 ? http.getString() : String();
  endReq(code == 200);   // no usar http a partir de aquí
  body = String();

  if (code > 0) {
    Lock l;
    lastReachMs = millis();
    everReached = true;
  }
  if (code != 200) {
    char e[64];
    if (code < 0) snprintf(e, sizeof(e), "%s", HTTPClient::errorToString(code).c_str());
    else if (code == 401 || code == 403) snprintf(e, sizeof(e), "Clave del equipo incorrecta (HTTP %d)", code);
    else snprintf(e, sizeof(e), "HTTP %d", code);
    setResult(false, e);
    return;
  }
  JsonDocument r;
  if (deserializeJson(r, resp) || !(r["ok"] | false)) { setResult(false, "Respuesta no valida"); return; }
  setResult(true, "");
  {
    Lock l;
    backlog.sent(sentFrom, (uint32_t)time(nullptr));
    if (r["saved"].is<uint32_t>()) backlog.dropUpTo(r["saved"].as<uint32_t>());
  }

  JsonVariantConst cmd = r["cmd"];
  uint32_t id = cmd["id"] | 0u;
  if (id && id != ackCmd && cmd["enabled"].is<bool>()) {
    bool on = cmd["enabled"];
    appSetControlEnabled(on, "web remota");
    display::message("Orden remota", on ? "Control ACTIVADO" : "Control DESACTIVADO", millis(), 4000);
    ackCmd = id;
  }
}

static void task(void*) {
  uint32_t next = millis() + 5000;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(250));
    // Sin red o actualizando el firmware no se usa: se cierra y se libera su memoria
    if (conn && (WiFi.status() != WL_CONNECTED || appUpdating())) closeConn();
    if ((int32_t)(millis() - next) < 0) {
      if (conn && millis() - lastTalk >= KEEP_MS) keepAlive();
      continue;
    }
    next = millis() + INTERVAL_MS;
    char url[sizeof(gCfg.remoteUrl)], token[sizeof(gCfg.remoteToken)];
    bool en;
    {
      Lock l;
      en = gCfg.remoteEnabled;
      strlcpy(url, gCfg.remoteUrl, sizeof(url));
      strlcpy(token, gCfg.remoteToken, sizeof(token));
    }
#ifdef TEST_REMOTE_URL   // solo para pruebas: enviar a otro sitio sin tocar la configuración
    en = true;
    strlcpy(url, TEST_REMOTE_URL, sizeof(url));
    strlcpy(token, TEST_REMOTE_TOKEN, sizeof(token));
#endif
    if (!en || !url[0] || WiFi.status() != WL_CONNECTED || appUpdating()) { closeConn(); continue; }
    sendOnce(url, token);
  }
}

void remoteBegin() {
  { Lock l; backlog.begin(&backlogStore); backlogReady = true; }
  xTaskCreatePinnedToCore(task, "remota", 12288, nullptr, 1, nullptr, 0);
}

bool remoteReachable(uint32_t maxMs) {
  Lock l;
  return everReached && millis() - lastReachMs <= maxMs;
}

void remoteStatusJson(JsonObject o) {
  Lock l;
  o["enabled"] = gCfg.remoteEnabled;
  o["ok"] = sentOk;
  o["errors"] = sentErr;
  o["pendingMin"] = backlogReady ? backlog.count() : 0;   // minutos guardados sin enviar
  o["opens"] = opens;           // veces que se ha abierto la conexión
  o["pingErrors"] = pingErr;
  JsonArray fl = o["fails"].to<JsonArray>();   // el más reciente primero
  for (uint32_t i = 0; i < nFails && i < (uint32_t)NFAILS; i++) {
    const Fail& f = fails[(nFails - 1 - i) % NFAILS];
    JsonObject e = fl.add<JsonObject>();
    e["ts"] = f.ts;
    e["err"] = f.err;
    e["ms"] = f.ms;
    e["rssi"] = f.rssi;
    e["reused"] = f.reused;
  }
  if (lastOkMs) o["lastOkS"] = (millis() - lastOkMs) / 1000;
  o["error"] = lastErr;
}
