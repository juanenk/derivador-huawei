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
#include <lwip/sockets.h>
#include <time.h>
#include "app.h"
#include "modulator.h"
#include "button.h"
#include "display.h"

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

// ---------------------------------------------------------------- bloqueo de salidas
// Durante una actualización de firmware (ArduinoOTA o /update) todo queda apagado.
// loop() activa el bloqueo; solo lo quita la tarea de control, cuando ya ha pasado un
// ciclo completo con todo apagado. Así el controlador se entera de que los relés se
// han abierto y respeta su tiempo mínimo de paro.
static bool updating = false;   // protegido por gLock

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
  uint32_t lastPersist = millis();

  {
    Preferences p;
    if (p.begin("energia", true)) { kWhTotal = p.getDouble("total", 0); p.end(); }
  }

  for (;;) {
    uint32_t t0 = millis();
    esp_task_wdt_reset();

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
    if (now - lastPersist > 30UL * 60UL * 1000UL) {
      Preferences p;
      if (p.begin("energia", false)) { p.putDouble("total", kWhTotal); p.end(); }
      lastPersist = now;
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
    }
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
// está conectado a ella. Tras 1 h sin WiFi se reinicia, por si el fallo es suyo.
// Sin WiFi no hay datos y la regulación apaga las salidas sola (corte por falta de datos).
// Con IP fija, tras conectar se comprueba que el router (puerta de enlace) responde. Si no
// responde en 3 intentos (otra red, otras direcciones), se pasa a IP automática hasta el
// próximo reinicio, sin tocar la configuración guardada: al volver a casa vuelve la IP fija.
static const uint32_t WIFI_RETRY_MS = 30000;
static const uint32_t WIFI_AP_AFTER_MS = 5UL * 60UL * 1000UL;
static const uint32_t WIFI_REBOOT_AFTER_MS = 60UL * 60UL * 1000UL;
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

static void wifiConnect() {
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
  WiFi.begin(gCfg.wifiSsid, gCfg.wifiPass);
  wifiLastTry = millis();
}

static void wifiBegin() {
  snprintf(apName, sizeof(apName), PRODUCT_NAME "-%04X", (uint16_t)(ESP.getEfuseMac() & 0xFFFF));
  WiFi.persistent(false);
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
  if (WiFi.status() == WL_CONNECTED) {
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
    return;
  }
  staticOk = false;
  staticChecks = 0;
  if (!gCfg.wifiSsid[0]) return;   // sin configurar: solo la red propia
  if (wifiLostSince == 0) { wifiLostSince = now; Serial.println("WiFi perdido"); }
  uint32_t lost = now - wifiLostSince;
  if (now - wifiLastTry > WIFI_RETRY_MS && (!apActive || WiFi.softAPgetStationNum() == 0)) {
    Serial.println("Reintentando WiFi...");
    WiFi.disconnect();
    wifiConnect();
  }
  if (lost > WIFI_AP_AFTER_MS) startAP();
  if (lost > WIFI_REBOOT_AFTER_MS && WiFi.softAPgetStationNum() == 0) {
    Serial.println("1 h sin WiFi: reinicio");
    blockOutputs();
    delay(200);
    ESP.restart();
  }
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
  gLock = xSemaphoreCreateMutex();
  bool hadConfig = configLoad(gCfg);
  relayActiveHigh = gCfg.relayActiveHigh;
  for (int i = 0; i < NUM_RELAYS; i++) { writeRelay(i, false); pinMode(RELAY_PINS[i], OUTPUT); writeRelay(i, false); }
  modulator::begin(SSR_PINS, gCfg.ssrActiveHigh);  // deja los SSR apagados
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Serial.begin(115200);
  Serial.printf("\n%s v%s\n", PRODUCT_NAME, FW_VERSION);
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
  Update.onProgress([](size_t, size_t) { blockOutputs(); });
  ArduinoOTA.begin();

  webBegin();
  remoteBegin();

  esp_task_wdt_init(30, true);  // si la tarea de control se cuelga 30 s => reinicio (salidas a 0)
  xTaskCreatePinnedToCore(controlTask, "control", 8192, nullptr, 2, nullptr, 1);
}

void loop() {
  static uint32_t lastBlink = 0;
  static bool led = false;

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
