// KoerSolar: derivador de excedentes para Huawei SUN2000 con antivertido
// ESP32 + 3 SSR (uno por fase) + 2 relés opcionales.
// Inspirado en FreeDS (https://github.com/pablozg/freeds); código propio.
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <Update.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include <time.h>
#include "app.h"
#include "modulator.h"
#include "button.h"
#include "display.h"
#include "netwatch.h"

AppConfig gCfg;
AppStatus gStatus;
ManualCmd gManual;
volatile uint32_t gCfgVersion = 1;
SemaphoreHandle_t gLock;

static OneWire oneWire(PIN_ONEWIRE);
static DallasTemperature dallas(&oneWire);
static const uint8_t SSR_PINS[NUM_CH] = {PIN_SSR1, PIN_SSR2, PIN_SSR3};
static const uint8_t RELAY_PINS[NUM_RELAYS] = {PIN_RELAY1, PIN_RELAY2};
static bool relayActiveHigh = true;

static void writeRelay(int i, bool on) {
  if (modulator::inhibited()) on = false;
  digitalWrite(RELAY_PINS[i], (on == relayActiveHigh) ? HIGH : LOW);
}

// ---------------------------------------------------------------- motivo del reinicio
static const uint32_t WHY_MAGIC = 0x57485931;
RTC_NOINIT_ATTR static uint32_t whyMagic;
RTC_NOINIT_ATTR static char whyText[48];   // sobrevive a ESP.restart()
char gBootWhy[48] = "";

void restartBecause(const char* why) {
  strlcpy(whyText, why, sizeof(whyText));
  whyMagic = WHY_MAGIC;
}

static void readBootWhy() {
  const char* w = "desconocido";
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: case ESP_RST_EXT: w = "encendido o corte de luz"; break;
    case ESP_RST_BROWNOUT: w = "bajada de tensión"; break;
    case ESP_RST_PANIC: w = "fallo del programa"; break;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: w = "se quedó colgada"; break;
    case ESP_RST_SW:
      whyText[sizeof(whyText) - 1] = 0;
      w = whyMagic == WHY_MAGIC ? whyText : "reinicio del programa";
      break;
    default: break;
  }
  strlcpy(gBootWhy, w, sizeof(gBootWhy));
  whyMagic = 0;
}

// ---------------------------------------------------------------- datos del día
// Horas de los relés y energía: se guardan cada 5 min si cambian y antes de cada reinicio
// propio, para seguir la cuenta después. Con un corte de luz se pierden 5 min como mucho.
struct DayData {
  uint32_t magic, epoch;
  int32_t yday, year;
  uint32_t relayMs[NUM_RELAYS];
  double kWhToday;
};
static const uint32_t DAY_MAGIC = 0x44415931;
static bool dayRestored = false;   // hasta entonces no se guarda: se borraría lo anterior

static void daySave() {
  if (xSemaphoreTakeRecursive(gLock, pdMS_TO_TICKS(500)) != pdTRUE) return;
  double total = gStatus.kWhTotal;
  DayData d = {};
  d.kWhToday = gStatus.kWhToday;
  for (int i = 0; i < NUM_RELAYS; i++) d.relayMs[i] = (uint32_t)(gStatus.relayHours[i] * 3600000.0f);
  bool restored = dayRestored;
  xSemaphoreGiveRecursive(gLock);
  if (!restored) return;
  static double savedTotal = -1;
  static uint32_t savedMs[NUM_RELAYS] = {0xFFFFFFFF, 0xFFFFFFFF};
  bool changed = total != savedTotal;
  for (int i = 0; i < NUM_RELAYS; i++) if (d.relayMs[i] != savedMs[i]) changed = true;
  if (!changed) return;
  struct tm tmv;
  if (!getLocalTime(&tmv, 0)) return;
  d.magic = DAY_MAGIC;
  d.epoch = (uint32_t)time(nullptr);
  d.yday = tmv.tm_yday;
  d.year = tmv.tm_year;
  Preferences p;
  if (!p.begin("energia", false)) return;
  bool ok = p.putBytes("dia", &d, sizeof(d)) == sizeof(d);
  ok = p.putDouble("total", total) > 0 && ok;
  p.end();
  if (!ok) return;
  savedTotal = total;
  for (int i = 0; i < NUM_RELAYS; i++) savedMs[i] = d.relayMs[i];
}

// ---------------------------------------------------------------- bloqueo de salidas
// Durante una actualización de firmware (ArduinoOTA o /update) todo queda apagado.
// loop() activa el bloqueo; solo lo quita la tarea de control, cuando ya ha pasado un
// ciclo completo con todo apagado. Así el controlador se entera de que los relés se
// han abierto y respeta su tiempo mínimo de paro.
static bool updating = false;   // protegido por gLock

// Última vez que loop() dio una vuelta, o avanzó una actualización. Si una subida se corta a
// medias, WebServer se queda esperando datos para siempre: la tarea de control lo ve y reinicia.
static volatile uint32_t loopBeat = 0;
static const uint32_t LOOP_STUCK_MS = 90000;
static void beat() { uint32_t t = millis(); loopBeat = t ? t : 1; }

// Antes de cualquier ESP.restart(), también el que hace la librería al terminar de actualizar
static void onRestart() {
  if (updating && whyMagic != WHY_MAGIC) restartBecause("actualización");
  daySave();
}

bool appUpdating() { Lock l; return updating; }

static void blockOutputs() {
  Lock l;
  updating = true;
  if (modulator::inhibited()) return;
  modulator::setInhibit(true);
  for (int i = 0; i < NUM_RELAYS; i++) writeRelay(i, false);
}

// ---------------------------------------------------------------- tarea de control
static void controlTask(void*) {
  esp_task_wdt_add(nullptr);
  HuaweiReader reader;
  Controller ctrl;
  HuaweiData hd;
  uint32_t seenVersion = 0;
  AppConfig c;
  uint32_t lastTick = millis();
  bool tempRequested = false;
  float tempC = NAN;
  bool overTemp = false;
  int lastDay = -1;
  double kWhToday = 0, kWhTotal = 0;
  DayData saved = {};
  bool restored = false;
  uint32_t lastPersist = millis();

  {
    Preferences p;
    if (p.begin("energia", true)) {
      kWhTotal = p.getDouble("total", 0);
      if (p.getBytesLength("dia") == sizeof(saved)) p.getBytes("dia", &saved, sizeof(saved));
      p.end();
    }
  }

  for (;;) {
    uint32_t t0 = millis();
    esp_task_wdt_reset();
    {
      uint32_t b = loopBeat;   // leer antes que millis(): si no, podría salir negativo
      if (b && millis() - b > LOOP_STUCK_MS) {
        modulator::setInhibit(true);
        for (int i = 0; i < NUM_RELAYS; i++) writeRelay(i, false);
        restartBecause("web o actualización atascada");
        ESP.restart();
      }
    }

    // Aplicar configuración nueva
    if (seenVersion != gCfgVersion) {
      {
        Lock l;
        c = gCfg;
        seenVersion = gCfgVersion;
      }
      reader.configure(c.inverterIp, c.inverterPort, c.unitId, c.gapMs, c.readPhases, (HuaweiSource)c.source,
                       c.meterUnitId);
      ctrl.p = c.ctrl;
      for (int k = 0; k < NUM_CH; k++) ctrl.ch[k] = c.ch[k];
      for (int i = 0; i < NUM_RELAYS; i++) ctrl.rl[i] = c.rl[i];
      ctrl.enabled = c.controlEnabled;
      relayActiveHigh = c.relayActiveHigh;
      if (c.tempEnabled) { dallas.begin(); dallas.setWaitForConversion(false); dallas.setResolution(11); }
    }

    // Órdenes manuales desde la web/MQTT
    bool blocked;
    {
      Lock l;
      if (gManual.pending) {
        if (gManual.cancel) ctrl.cancelManual();
        else ctrl.setManual(gManual.ch, gManual.duty, gManual.seconds * 1000UL, millis());
        gManual.pending = false;
      }
      blocked = modulator::inhibited();
      if (blocked) ctrl.cancelManual();
      ctrl.enabled = gCfg.controlEnabled && !blocked;
    }

    // Lectura del inversor
    bool ok = false;
    if (WiFi.status() == WL_CONNECTED) ok = reader.poll(hd);
    else { hd.ok = false; strlcpy(hd.lastError, "WiFi desconectado", sizeof(hd.lastError)); }
    esp_task_wdt_reset();
    Measurement m = HuaweiReader::toMeasurement(hd, c.invertGridSign);
    m.valid = ok;

    // Temperatura (opcional, lectura asíncrona)
    if (c.tempEnabled) {
      if (tempRequested) {
        float t = dallas.getTempCByIndex(0);
        tempC = (t == DEVICE_DISCONNECTED_C || t < -50) ? NAN : t;
      }
      dallas.requestTemperatures();
      tempRequested = true;
      // Sensor caído = por seguridad se considera sobretemperatura
      if (isnan(tempC)) overTemp = true;
      else if (tempC >= c.tempMaxC) overTemp = true;
      else if (tempC <= c.tempMaxC - c.tempHystC) overTemp = false;
    } else {
      overTemp = false;
      tempC = NAN;
    }
    ctrl.overTemp = overTemp;

    // Control y salidas
    {
      struct tm tc;
      bool clk = getLocalTime(&tc, 0);
      ctrl.setClock(clk, clk ? tc.tm_hour * 60 + tc.tm_min : 0);
      if (clk && !restored) {   // primera vez con hora: seguir la cuenta del día
        restored = true;
        uint32_t ep = (uint32_t)time(nullptr);
        if (saved.magic == DAY_MAGIC && ep >= saved.epoch) {
          uint32_t ago = ep / 60 - saved.epoch / 60;
          for (int i = 0; i < NUM_RELAYS; i++) ctrl.restoreRelay(i, saved.relayMs[i], ago);
          if (saved.yday == tc.tm_yday && saved.year == tc.tm_year) kWhToday += saved.kWhToday;
        }
      }
    }
    ControlOutput out = ctrl.update(m, millis());
    for (int k = 0; k < NUM_CH; k++) modulator::setDuty(k, out.duty[k]);
    for (int i = 0; i < NUM_RELAYS; i++) writeRelay(i, out.relay[i]);
    if (blocked) {
      Lock l;
      if (!updating) modulator::setInhibit(false);  // actualización fallida: volver a regular
    }

    // Energía derivada (estimada con la potencia nominal configurada)
    uint32_t now = millis();
    float dt = (now - lastTick) / 1000.0f;
    lastTick = now;
    float w = 0;
    for (int k = 0; k < NUM_CH; k++) w += out.duty[k] * c.ch[k].ratedW;
    for (int i = 0; i < NUM_RELAYS; i++) if (out.relay[i]) w += c.rl[i].loadW;
    double kwh = w * dt / 3600000.0;
    kWhToday += kwh;
    kWhTotal += kwh;
    struct tm tmv;
    if (getLocalTime(&tmv, 0)) {
      if (lastDay >= 0 && tmv.tm_yday != lastDay) kWhToday = 0;
      lastDay = tmv.tm_yday;
    }

    // Detección de signo invertido: sin sol es imposible estar inyectando
    bool signWarn = ok && hd.pvInputW < 50 && m.gridImportW < -50;

    {
      Lock l;
      gStatus.hw = hd;
      gStatus.out = out;
      gStatus.gridImportW = m.gridImportW;
      gStatus.divertedW = w;
      gStatus.tempC = tempC;
      gStatus.overTemp = overTemp;
      gStatus.signWarning = signWarn;
      gStatus.kWhToday = kWhToday;
      gStatus.kWhTotal = kWhTotal;
      gStatus.probeFailures = ctrl.probeFailures();
      gStatus.capacityW = ctrl.capacityW();
      for (int i = 0; i < NUM_RELAYS; i++) {
        gStatus.relayHours[i] = ctrl.relayHours(i);
        gStatus.relayBackoffS[i] = ctrl.relayBackoffMs(i) / 1000;
      }
      dayRestored = restored;
    }
    if (hd.ok) {
      float ph[3];
      for (int k = 0; k < 3; k++) ph[k] = (c.invertGridSign ? 1.0f : -1.0f) * hd.phaseW[k];
      remoteSample(m.gridImportW, hd.activeW, w, hd.pvInputW, hd.phasesOk ? ph : nullptr);
    }
    if (now - lastPersist > 5UL * 60UL * 1000UL) { daySave(); lastPersist = now; }
    mqttPublishStatus();

    // Esperar hasta el siguiente ciclo
    uint32_t spent = millis() - t0;
    uint32_t wait = c.pollMs > spent ? c.pollMs - spent : 50;
    while (wait > 0) {
      uint32_t s = wait > 1000 ? 1000 : wait;
      vTaskDelay(pdMS_TO_TICKS(s));
      esp_task_wdt_reset();
      wait -= s;
      {
        Lock l;
        if (gManual.pending) break;  // atender órdenes manuales sin esperar al ciclo
      }
    }
  }
}

// ---------------------------------------------------------------- WiFi
// Con WiFi configurada: si se cae, reintenta cada 30 s. A los 5 min abre además su propia
// red de configuración (sin dejar de reintentar) y la cierra cuando vuelve la WiFi y nadie
// está conectado a ella. NetWatch (netwatch.h) vigila que haya comunicación de verdad y, si
// falta, reconecta o reinicia.
// Con una mesh se conecta al nodo con más señal y, si la señal es mala, busca otro mejor.
// Sin WiFi no hay datos y la regulación apaga las salidas sola (corte por falta de datos).
// Con IP fija, tras conectar se comprueba que el router (puerta de enlace) responde. Si no
// responde en 3 intentos (otra red, otras direcciones), se pasa a IP automática hasta el
// próximo reinicio, sin tocar la configuración guardada: al volver a casa vuelve la IP fija.
static const uint32_t WIFI_RETRY_MS = 30000;
static const uint32_t WIFI_AP_AFTER_MS = 5UL * 60UL * 1000UL;
static const uint32_t ROAM_FIRST_MS = 20000;                 // primera búsqueda de nodos tras conectar
static const uint32_t ROAM_EVERY_MS = 10UL * 60UL * 1000UL;  // y después, si la señal es mala
static const char* AP_PASS = "koersolar";
static char apName[24];
static bool apActive = false;
static uint32_t wifiLostSince = 0, wifiLastTry = 0;
static bool staticFailed = false;   // la IP fija no sirve en esta red: usar automática
static bool staticOk = false;       // IP fija comprobada en esta conexión
static uint8_t staticChecks = 0;
static uint32_t staticLastCheck = 0;
const char* gIpMode = "automatica"; // para /api/status

static bool staticConfigured() { return gCfg.staticIp[0] && gCfg.gateway[0]; }

// true si la puerta de enlace contesta (acepta o rechaza la conexión) en algún puerto típico.
// Si no está en la red, no contesta a ARP y la conexión caduca.
static bool gatewayReachable(IPAddress gw) {
  const uint16_t ports[] = {80, 53, 443};
  for (uint16_t port : ports) {
    int s = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return true;  // no se puede comprobar: no cambiar nada
    lwip_fcntl(s, F_SETFL, lwip_fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = (uint32_t)gw;
    bool ok = false;
    if (lwip_connect(s, (sockaddr*)&a, sizeof a) == 0) ok = true;
    else if (errno == EINPROGRESS) {
      fd_set w;
      FD_ZERO(&w);
      FD_SET(s, &w);
      timeval tv = {1, 500000};
      if (lwip_select(s + 1, nullptr, &w, nullptr, &tv) > 0) {
        int err = 0;
        socklen_t l = sizeof err;
        lwip_getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &l);
        ok = err == 0 || err == ECONNREFUSED;
      }
    } else ok = errno == ECONNREFUSED;
    lwip_close(s);
    if (ok) return true;
  }
  return false;
}

// ---- nodos de la mesh
static const int MAX_NODES = 6;
static int nodeRssi[MAX_NODES];      // protegido por gLock: los otros nodos, del más fuerte al más débil
static int nodeCount = -1;           // protegido por gLock: -1 = aún no se ha buscado
static bool scanning = false;
static uint32_t wifiUpSince = 0, lastScan = 0;
static uint8_t bestBssid[6];         // nodo elegido al cambiar
static int32_t bestCh = 0;

void wifiStatusJson(JsonObject o) {
  if (WiFi.status() != WL_CONNECTED) return;
  String b = WiFi.BSSIDstr();
  if (b.length() == 17) o["wifiNode"] = b.substring(9);   // solo el final: basta para distinguirlos
  o["wifiCh"] = WiFi.channel();
  wifi_ap_record_t ap;                  // lo negociado de verdad con el nodo
  uint8_t proto = 0;
  if (esp_wifi_get_protocol(WIFI_IF_STA, &proto) == ESP_OK && esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
    o["wifiMode"] = (proto & WIFI_PROTOCOL_11N) && ap.phy_11n ? "n" : "g";
  Lock l;
  if (nodeCount < 0) return;
  JsonArray a = o["wifiOthers"].to<JsonArray>();
  for (int i = 0; i < nodeCount; i++) a.add(nodeRssi[i]);
}

static bool loadsOn() {
  Lock l;
  for (int k = 0; k < NUM_CH; k++) if (gStatus.out.duty[k] > 0) return true;
  for (int i = 0; i < NUM_RELAYS; i++) if (gStatus.out.relay[i]) return true;
  return false;
}

// Busca los nodos de la misma red y devuelve true si conviene pasarse a otro. No lo hace con
// cargas encendidas: al cambiar de nodo se queda unos segundos sin datos.
static bool betterNode(uint32_t now) {
  if (scanning) {
    int n = WiFi.scanComplete();
    if (n < 0) {
      // Estando conectada la búsqueda es más lenta y scanComplete() la da por fallida antes de
      // tiempo: se sigue esperando un poco. Si no llega, se repite al minuto.
      if (now - lastScan > 15000) { scanning = false; lastScan = now - ROAM_EVERY_MS + 60000; }
      return false;
    }
    scanning = false;
    int found[MAX_NODES], cnt = 0;
    String mine = WiFi.BSSIDstr();
    for (int i = 0; i < n; i++) {   // ordenados por inserción
      if (WiFi.SSID(i) != gCfg.wifiSsid || WiFi.BSSIDstr(i) == mine) continue;
      int r = WiFi.RSSI(i), j = cnt < MAX_NODES ? cnt++ : MAX_NODES;
      if (j == MAX_NODES) { if (r <= found[MAX_NODES - 1]) continue; j--; }
      if (j == 0 || r > found[0]) { memcpy(bestBssid, WiFi.BSSID(i), 6); bestCh = WiFi.channel(i); }
      while (j > 0 && found[j - 1] < r) { found[j] = found[j - 1]; j--; }
      found[j] = r;
    }
    WiFi.scanDelete();
    {
      Lock l;
      nodeCount = cnt;
      for (int i = 0; i < cnt; i++) nodeRssi[i] = found[i];
    }
    int cur = WiFi.RSSI();
    Serial.printf("WiFi: %d dBm, otros nodos: %d, el mejor %d dBm\n", cur, cnt, cnt ? found[0] : 0);
    // Como mucho un cambio cada 10 min, por si la mesh la devuelve al nodo anterior
    static uint32_t lastRoam = 0;
    if (!cnt || !worthRoaming(cur, found[0]) || loadsOn()) return false;
    if (lastRoam && now - lastRoam < ROAM_EVERY_MS) return false;
    lastRoam = now ? now : 1;
    return true;
  }
  bool first = lastScan == 0;
  if (now - (first ? wifiUpSince : lastScan) < (first ? ROAM_FIRST_MS : ROAM_EVERY_MS)) return false;
  if (apActive || (!first && WiFi.RSSI() >= -75) || loadsOn()) return false;
  lastScan = now;
  scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
  return false;
}

// ---- vigilancia de la comunicación
static const uint32_t WATCH_MAGIC = 0x4E455457;
RTC_NOINIT_ATTR static uint32_t watchMagic;
RTC_NOINIT_ATTR static NetWatch::Persist watchPersist;   // sobrevive a ESP.restart()
static NetWatch netWatch;

static NetWatch::Action netWatchLoop(uint32_t now) {
  static uint32_t lastRun = 0, gwCheckedAt = 0;
  static bool gwOk = false;
  if (now - lastRun < 1000) return NetWatch::None;
  lastRun = now;
  if (watchMagic != WATCH_MAGIC) { watchMagic = WATCH_MAGIC; watchPersist = {0, 0}; }
  NetWatch::In in;
  {
    Lock l;
    in.lan = gStatus.hw.ok;
    in.webUsed = gCfg.remoteEnabled && gCfg.remoteUrl[0];
  }
  bool up = WiFi.status() == WL_CONNECTED;
  in.web = in.webUsed && up && remoteReachable(60000);
  in.lan = up && (in.lan || in.web);
  if (up && !in.lan) {   // puede ser solo el inversor: preguntar al router, cada 30 s
    if (gwCheckedAt == 0 || now - gwCheckedAt >= 30000) {
      gwOk = gatewayReachable(WiFi.gatewayIP());
      gwCheckedAt = millis();
    }
    in.lan = gwOk;
  } else {
    gwCheckedAt = 0;
  }
  in.loadsOn = loadsOn();
  in.apClient = apActive && WiFi.softAPgetStationNum() > 0;
  return netWatch.step(in, watchPersist, now);
}

static void startAP() {
  if (apActive) return;
  WiFi.mode(gCfg.wifiSsid[0] ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(apName, AP_PASS);
  apActive = true;
  Serial.printf("Red de configuracion %s (clave: %s) en http://192.168.4.1\n", apName, AP_PASS);
}

static void stopAP() {
  if (!apActive) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apActive = false;
  Serial.println("Red de configuracion cerrada");
}

// Con `pin` se conecta al nodo bestBssid. Si no lo consigue, el reintento de los 30 s ya va sin él.
// Modo sencillo (802.11b/g, sin las ráfagas agrupadas del n): más lento, pero sobra para esto. Con el
// n se perdían a rachas los paquetes grandes, aun con buena señal. Si en este modo no conecta o no
// pasan datos, se va probando uno y otro, y se queda el que funcione hasta el próximo reinicio.
static bool wifiSimple = true;

static void wifiConnect(bool pin = false) {
  esp_err_t e = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | (wifiSimple ? 0 : WIFI_PROTOCOL_11N));
  if (e != ESP_OK) Serial.printf("No se pudo cambiar el modo WiFi: %d\n", e);
  IPAddress ip, gw, mask, dns;
  staticOk = false;
  staticChecks = 0;
  if (!staticFailed && staticConfigured() && ip.fromString(gCfg.staticIp) && gw.fromString(gCfg.gateway)) {
    if (!mask.fromString(gCfg.netmask)) mask = IPAddress(255, 255, 255, 0);
    if (!dns.fromString(gCfg.dns)) dns = gw;
    WiFi.config(ip, gw, mask, dns);
    gIpMode = "fija";
  } else {
    WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));  // DHCP
    gIpMode = staticFailed ? "automatica (la IP fija no sirve en esta red)" : "automatica";
  }
  // Por defecto se queda con el primer nodo que encuentra; así busca todos y elige el más fuerte
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (pin) WiFi.begin(gCfg.wifiSsid, gCfg.wifiPass, bestCh, bestBssid);
  else WiFi.begin(gCfg.wifiSsid, gCfg.wifiPass);
  wifiLastTry = millis();
}

static void wifiBegin() {
  snprintf(apName, sizeof(apName), PRODUCT_NAME "-%04X", (uint16_t)(ESP.getEfuseMac() & 0xFFFF));
  WiFi.persistent(false);
  // Sin ahorro de energía (va enchufada): con él la radio se duerme a ratos. Con la v1.5.3 se perdía el 18 % de los
  // paquetes de 1200 B, y la web local y los envíos fallaban a rachas
  WiFi.setSleep(false);
  WiFi.setHostname(gCfg.hostname);
  if (gCfg.wifiSsid[0]) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    wifiConnect();
    uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WiFi conectado: %s\n", WiFi.localIP().toString().c_str());
  } else {
    if (gCfg.wifiSsid[0]) wifiLostSince = millis();
    startAP();
  }
}

static void wifiLoop() {
  uint32_t now = millis();
  if (gCfg.wifiSsid[0]) {
    NetWatch::Action a = netWatchLoop(now);
    now = millis();
    if (a == NetWatch::Reboot) {
      Serial.println("Sin comunicacion: reinicio");
      restartBecause("sin comunicación");
      blockOutputs();
      delay(200);
      ESP.restart();
    }
    bool roam = WiFi.status() == WL_CONNECTED && a != NetWatch::Reconnect && betterNode(now);
    if (roam || (WiFi.status() == WL_CONNECTED && a == NetWatch::Reconnect)) {
      Serial.println(roam ? "Cambio a un nodo con mas senal" : "Sin comunicacion: reconectando WiFi");
      scanning = false;
      if (!roam) wifiSimple = !wifiSimple;
      WiFi.disconnect();
      wifiConnect(roam);
      return;
    }
  }
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiUpSince) { wifiUpSince = now ? now : 1; lastScan = 0; }
    if (wifiLostSince) {
      Serial.printf("WiFi recuperado: %s\n", WiFi.localIP().toString().c_str());
      display::message("WiFi conectada", WiFi.localIP().toString().c_str(), now, 4000);
    }
    wifiLostSince = 0;
    if (apActive && WiFi.softAPgetStationNum() == 0) stopAP();
    // Comprobar la IP fija (una vez por conexión; hasta 3 intentos separados 10 s)
    if (staticConfigured() && !staticFailed && !staticOk && now - staticLastCheck > 10000) {
      staticLastCheck = now;
      IPAddress gw;
      gw.fromString(gCfg.gateway);
#ifdef TEST_GW
      gw.fromString(TEST_GW);   // solo para probar la vuelta a IP automática
#endif
      if (gatewayReachable(gw)) {
        staticOk = true;
      } else if (++staticChecks >= 3) {
        staticFailed = true;
        Serial.printf("La puerta de enlace %s no responde: paso a IP automatica\n", gCfg.gateway);
        WiFi.disconnect();
        wifiConnect();
        uint32_t t = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(200);
        String ip = WiFi.localIP().toString();
        Serial.printf("IP automatica: %s\n", ip.c_str());
        display::message("IP fija no valida", ("Ahora: " + ip).c_str(), millis(), 15000);
      }
    }
    // Se pasó a IP automática, pero la red es la de siempre (p. ej. tras un corte de luz la placa
    // arranca antes que el router): volver a la IP fija cuando el router conteste
    static uint32_t staticRetry = 0;
    if (staticFailed && now - staticRetry > 60000) {
      staticRetry = now;
      IPAddress gw;
      if (gw.fromString(gCfg.gateway) && WiFi.gatewayIP() == gw && !loadsOn() && gatewayReachable(gw)) {
        Serial.println("El router ya responde: vuelvo a la IP fija");
        staticFailed = false;
        WiFi.disconnect();
        wifiConnect();
      }
    }
    return;
  }
  staticOk = false;
  staticChecks = 0;
  wifiUpSince = 0;
  scanning = false;
  if (!gCfg.wifiSsid[0]) return;   // sin configurar: solo la red propia
  if (wifiLostSince == 0) { wifiLostSince = now; Serial.println("WiFi perdido"); }
  uint32_t lost = now - wifiLostSince;
  if (now - wifiLastTry > WIFI_RETRY_MS && (!apActive || WiFi.softAPgetStationNum() == 0)) {
    wifiSimple = !wifiSimple;
    Serial.printf("Reintentando WiFi (modo %s)...\n", wifiSimple ? "b/g" : "b/g/n");
    WiFi.disconnect();
    wifiConnect();
  }
  if (lost > WIFI_AP_AFTER_MS) startAP();
}

static uint32_t wifiLostMs() { return wifiLostSince ? millis() - wifiLostSince : 0; }

// ---------------------------------------------------------------- botón y pantalla
static ButtonFsm button;
static void displayLoop(uint32_t now);

void appSetControlEnabled(bool on, const char* origin) {
  {
    Lock l;
    gCfg.controlEnabled = on;
    configSave(gCfg);
    gCfgVersion++;
  }
  Serial.printf("Control %s (%s)\n", on ? "activado" : "desactivado", origin);
}

static void buttonLoop(uint32_t now) {
  switch (button.update(digitalRead(PIN_BUTTON) == LOW, now)) {
    case ButtonFsm::Short:
      display::nextPage(now);
      break;
    case ButtonFsm::Long: {
      bool on;
      { Lock l; on = !gCfg.controlEnabled; }
      appSetControlEnabled(on, "boton");
      display::message("Control automatico", on ? "ACTIVADO" : "DESACTIVADO", now, 3000);
      break;
    }
    case ButtonFsm::Reset:
      blockOutputs();
      display::message("Borrando", "configuracion...", now, 5000);
      displayLoop(now + 300);
      configErase();
      restartBecause("configuración borrada");
      Serial.println("Configuracion borrada. Reiniciando...");
      delay(800);
      ESP.restart();
      break;
    default:
      break;
  }
}

static void displayLoop(uint32_t now) {
  static display::View v;
  {
    Lock l;
    v.st = gStatus;
    v.enabled = gCfg.controlEnabled;
    for (int k = 0; k < NUM_CH; k++) v.ratedW[k] = gCfg.ch[k].enabled ? gCfg.ch[k].ratedW : 0;
    v.tempEnabled = gCfg.tempEnabled;
    strlcpy(v.host, gCfg.hostname, sizeof(v.host));
  }
  v.wifiOk = WiFi.status() == WL_CONNECTED;
  v.rssi = v.wifiOk ? WiFi.RSSI() : 0;
  strlcpy(v.ip, v.wifiOk ? WiFi.localIP().toString().c_str() : "", sizeof(v.ip));
  v.ap = apActive;
  strlcpy(v.apName, apName, sizeof(v.apName));
  v.apPass = AP_PASS;
  v.wifiLostMs = wifiLostMs();
  v.buttonHeldMs = button.heldMs(now);
  display::loop(v, now);
}

// ---------------------------------------------------------------- arranque
void setup() {
  // Lo primero: leer la configuración (rápido) para saber qué nivel es "apagado"
  // y dejar todas las salidas apagadas. Hasta aquí los GPIO están como entradas.
  gLock = xSemaphoreCreateRecursiveMutex();
  readBootWhy();
  bool hadConfig = configLoad(gCfg);
  relayActiveHigh = gCfg.relayActiveHigh;
  for (int i = 0; i < NUM_RELAYS; i++) { writeRelay(i, false); pinMode(RELAY_PINS[i], OUTPUT); writeRelay(i, false); }
  modulator::begin(SSR_PINS, gCfg.ssrActiveHigh);  // deja los SSR apagados
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Serial.begin(115200);
  Serial.printf("\n%s v%s (arranque: %s)\n", PRODUCT_NAME, FW_VERSION, gBootWhy);
  if (!hadConfig) Serial.println("Sin configuracion guardada: valores por defecto");

  display::begin();
  display::splash(gCfg.wifiSsid[0] ? "Conectando WiFi..." : "Sin configurar");
  wifiBegin();
  display::splash(WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "Red de configuracion");
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "es.pool.ntp.org", "pool.ntp.org");
  if (MDNS.begin(gCfg.hostname)) MDNS.addService("http", "tcp", 80);

  ArduinoOTA.setHostname(gCfg.hostname);
  if (gCfg.adminPass[0]) ArduinoOTA.setPassword(gCfg.adminPass);
  ArduinoOTA.onStart(blockOutputs);
  // Update avisa antes de escribir el primer bloque, también en las subidas por /update
  Update.onProgress([](size_t, size_t) { blockOutputs(); beat(); });
  ArduinoOTA.begin();

  webBegin();
  remoteBegin();
  esp_register_shutdown_handler(onRestart);

  esp_task_wdt_init(30, true);  // si la tarea de control se cuelga 30 s => reinicio (salidas a 0)
  xTaskCreatePinnedToCore(controlTask, "control", 8192, nullptr, 2, nullptr, 1);
}

void loop() {
  static uint32_t lastBlink = 0;
  static bool led = false;

  beat();
  wifiLoop();
  ArduinoOTA.handle();
  webLoop();
  // Las dos vías de actualización bloquean loop() hasta terminar y, si van bien, reinician.
  // Si se llega aquí, no hay ninguna en curso.
  {
    Lock l;
    updating = false;
  }
  mqttLoop();

  uint32_t now = millis();
  buttonLoop(now);
  displayLoop(now);

  // LED: rápido = sin datos; lento = OK; fijo = derivando
  bool okData, diverting;
  {
    Lock l;
    okData = gStatus.hw.ok;
    diverting = gStatus.divertedW > 0;
  }
  uint32_t period = !okData ? 150 : (diverting ? 0 : 1000);
  if (period == 0) digitalWrite(PIN_LED, HIGH);
  else if (millis() - lastBlink > period) { led = !led; digitalWrite(PIN_LED, led); lastBlink = millis(); }

  delay(5);
}
