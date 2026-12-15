// mqtt.cpp - Publicación opcional por MQTT con autodescubrimiento de Home Assistant
//
// Temas (con tema base "koersolar"):
//   koersolar/state          JSON de estado (mismo contenido que /api/status)
//   koersolar/availability   online / offline
//   koersolar/set/enabled    ON / OFF  -> activa o desactiva el control automático
#include <WiFi.h>
#include <PubSubClient.h>
#include "app.h"

static WiFiClient net;
static PubSubClient mqtt(net);
static uint32_t lastTry = 0;
static volatile bool publishRequested = false;
static char base[48];
static bool discoverySent = false;

static void onMessage(char* topic, byte* payload, unsigned int len) {
  char t[96];
  snprintf(t, sizeof(t), "%s/set/enabled", base);
  if (strcmp(topic, t) != 0) return;
  bool on = len >= 2 && (payload[0] == 'O' || payload[0] == 'o') && (payload[1] == 'N' || payload[1] == 'n');
  Lock l;
  gCfg.controlEnabled = on;
  configSave(gCfg);
  gCfgVersion++;
}

static void sendDiscovery() {
  String dev = String("{\"ids\":[\"") + base + "\"],\"name\":\"" PRODUCT_NAME "\",\"mf\":\"DIY\",\"sw\":\"" FW_VERSION "\"}";
  struct S { const char* id; const char* name; const char* tpl; const char* unit; const char* dc; };
  const S sensors[] = {
      {"grid", "Red importacion", "{{ value_json.gridImportW }}", "W", "power"},
      {"div", "Potencia derivada", "{{ value_json.divertedW }}", "W", "power"},
      {"pv", "FV entrada", "{{ value_json.pvInputW }}", "W", "power"},
      {"eday", "Energia derivada hoy", "{{ value_json.kWhToday }}", "kWh", "energy"},
      {"etot", "Energia derivada total", "{{ value_json.kWhTotal }}", "kWh", "energy"},
      {"temp", "Temperatura", "{{ value_json.tempC | default(none) }}", "°C", "temperature"},
      {"state", "Estado", "{{ value_json.state }}", "", ""},
  };
  for (const S& s : sensors) {
    String topic = String("homeassistant/sensor/") + base + "_" + s.id + "/config";
    String p = String("{\"name\":\"") + s.name + "\",\"uniq_id\":\"" + base + "_" + s.id + "\",\"stat_t\":\"" + base +
               "/state\",\"val_tpl\":\"" + s.tpl + "\",\"avty_t\":\"" + base + "/availability\",\"dev\":" + dev;
    if (s.unit[0]) p += String(",\"unit_of_meas\":\"") + s.unit + "\"";
    if (s.dc[0]) p += String(",\"dev_cla\":\"") + s.dc + "\"";
    if (!strcmp(s.dc, "energy")) p += ",\"stat_cla\":\"total_increasing\"";
    else if (!strcmp(s.dc, "power") || !strcmp(s.dc, "temperature")) p += ",\"stat_cla\":\"measurement\"";
    p += "}";
    mqtt.publish(topic.c_str(), p.c_str(), true);
  }
  String topic = String("homeassistant/switch/") + base + "_enabled/config";
  String p = String("{\"name\":\"" PRODUCT_NAME " activo\",\"uniq_id\":\"") + base + "_enabled\",\"stat_t\":\"" + base +
             "/state\",\"val_tpl\":\"{{ 'ON' if value_json.enabled else 'OFF' }}\",\"cmd_t\":\"" + base +
             "/set/enabled\",\"avty_t\":\"" + base + "/availability\",\"dev\":" + dev + "}";
  mqtt.publish(topic.c_str(), p.c_str(), true);
}

void mqttPublishStatus() { publishRequested = true; }

void mqttLoop() {
  bool enabled;
  char host[64], user[33], pass[65];
  uint16_t port;
  {
    Lock l;
    enabled = gCfg.mqttEnabled && gCfg.mqttHost[0];
    strlcpy(host, gCfg.mqttHost, sizeof(host));
    strlcpy(user, gCfg.mqttUser, sizeof(user));
    strlcpy(pass, gCfg.mqttPass, sizeof(pass));
    strlcpy(base, gCfg.mqttTopic[0] ? gCfg.mqttTopic : "koersolar", sizeof(base));
    port = gCfg.mqttPort;
  }
  if (!enabled || WiFi.status() != WL_CONNECTED) {
    if (mqtt.connected()) mqtt.disconnect();
    return;
  }
  if (!mqtt.connected()) {
    if (millis() - lastTry < 10000) return;
    lastTry = millis();
    mqtt.setServer(host, port);
    mqtt.setBufferSize(1536);
    mqtt.setCallback(onMessage);
    char avail[64], cid[40];
    snprintf(avail, sizeof(avail), "%s/availability", base);
    snprintf(cid, sizeof(cid), "koersolar-%04X", (uint16_t)(ESP.getEfuseMac() & 0xFFFF));
    bool ok = user[0] ? mqtt.connect(cid, user, pass, avail, 0, true, "offline")
                      : mqtt.connect(cid, avail, 0, true, "offline");
    if (!ok) return;
    mqtt.publish(avail, "online", true);
    char t[96];
    snprintf(t, sizeof(t), "%s/set/enabled", base);
    mqtt.subscribe(t);
    if (!discoverySent) { sendDiscovery(); discoverySent = true; }
  }
  mqtt.loop();
  if (publishRequested) {
    publishRequested = false;
    JsonDocument doc;
    {
      Lock l;
      statusToJson(gStatus, gCfg, doc.to<JsonObject>());
    }
    String s;
    serializeJson(doc, s);
    char t[96];
    snprintf(t, sizeof(t), "%s/state", base);
    mqtt.publish(t, s.c_str());
  }
}
