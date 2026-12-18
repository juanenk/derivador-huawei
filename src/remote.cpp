// remote.cpp - Envío del estado a la web remota y recogida de órdenes
//
// Cada 10 s, si está activado, hace un POST con el estado en JSON (el mismo de /api/status,
// más una copia de la pantalla) a la dirección configurada, con la clave en la cabecera
// X-Token. La respuesta puede traer una orden: {"cmd":{"id":7,"enabled":false}}. La orden se
// aplica una vez y se confirma en el siguiente envío ("ack":7).
// Las conexiones salen de KoerSolar: no hace falta abrir puertos en el router.
// Va en su propia tarea para que el TLS (1-2 s) no frene la web ni la pantalla.
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <mbedtls/base64.h>
#include "app.h"
#include "display.h"
#include "root_certs.h"

static const uint32_t INTERVAL_MS = 10000;
static uint32_t lastOkMs = 0;           // protegido por gLock
static uint32_t lastReachMs = 0;        // protegido por gLock: última respuesta, buena o mala
static bool everReached = false;
static uint32_t sentOk = 0, sentErr = 0;
static char lastErr[64] = "";           // protegido por gLock
static uint32_t ackCmd = 0;             // solo la tarea

static void setResult(bool ok, const char* err) {
  Lock l;
  if (ok) { lastOkMs = millis(); sentOk++; lastErr[0] = 0; }
  else { sentErr++; strlcpy(lastErr, err, sizeof(lastErr)); }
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
  size_t n = display::screenPbm(pbm);
  size_t olen = 0;
  if (n && mbedtls_base64_encode(b64, sizeof(b64) - 1, &olen, pbm + 11, n - 11) == 0) {
    b64[olen] = 0;
    o["screen"] = (const char*)b64;
  }
  String body;
  serializeJson(doc, body);
  doc.clear();

  bool https = strncmp(url, "https://", 8) == 0;
  WiFiClientSecure sec;
  WiFiClient plain;
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(10000);
  bool begun;
  if (https) {
    sec.setCACert(ROOT_CERTS);
    begun = http.begin(sec, url);
  } else {
    begun = http.begin(plain, url);
  }
  if (!begun) { setResult(false, "Direccion no valida"); return; }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Token", token);
  int code = http.POST(body);
  String resp = code == 200 ? http.getString() : String();
  http.end();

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
    if ((int32_t)(millis() - next) < 0) continue;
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
    if (!en || !url[0] || WiFi.status() != WL_CONNECTED) continue;
    sendOnce(url, token);
  }
}

void remoteBegin() { xTaskCreatePinnedToCore(task, "remota", 12288, nullptr, 1, nullptr, 0); }

bool remoteReachable(uint32_t maxMs) {
  Lock l;
  return everReached && millis() - lastReachMs <= maxMs;
}

void remoteStatusJson(JsonObject o) {
  Lock l;
  o["enabled"] = gCfg.remoteEnabled;
  o["ok"] = sentOk;
  o["errors"] = sentErr;
  if (lastOkMs) o["lastOkS"] = (millis() - lastOkMs) / 1000;
  o["error"] = lastErr;
}
