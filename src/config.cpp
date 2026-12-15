// config.cpp
#include "config.h"
#include <Preferences.h>

static const char* NS = "derivador";   // no cambiar: es donde está guardada la configuración
static const char* KEY = "cfg";
static const char* MASK = "********";

void configDefaults(AppConfig& c) { c = AppConfig(); }

static void setStr(char* dst, size_t n, JsonVariantConst v, bool secret = false) {
  if (!v.is<const char*>()) return;
  const char* s = v.as<const char*>();
  if (secret && strcmp(s, MASK) == 0) return;
  strlcpy(dst, s, n);
}
template <typename T>
static void setNum(T& dst, JsonVariantConst v) {
  if (v.is<float>() || v.is<long>()) dst = v.as<T>();
}
static void setBool(bool& dst, JsonVariantConst v) {
  if (v.is<bool>()) dst = v.as<bool>();
}

void configToJson(const AppConfig& c, JsonObject o, bool includeSecrets) {
  o["wifiSsid"] = c.wifiSsid;
  o["wifiPass"] = includeSecrets ? c.wifiPass : (c.wifiPass[0] ? MASK : "");
  o["hostname"] = c.hostname;
  o["staticIp"] = c.staticIp;
  o["gateway"] = c.gateway;
  o["netmask"] = c.netmask;
  o["dns"] = c.dns;
  o["adminPass"] = includeSecrets ? c.adminPass : (c.adminPass[0] ? MASK : "");
  o["inverterIp"] = c.inverterIp;
  o["inverterPort"] = c.inverterPort;
  o["source"] = c.source;
  o["unitId"] = c.unitId;
  o["meterUnitId"] = c.meterUnitId;
  o["pollMs"] = c.pollMs;
  o["gapMs"] = c.gapMs;
  o["invertGridSign"] = c.invertGridSign;
  o["readPhases"] = c.readPhases;
  o["mqttEnabled"] = c.mqttEnabled;
  o["mqttHost"] = c.mqttHost;
  o["mqttPort"] = c.mqttPort;
  o["mqttUser"] = c.mqttUser;
  o["mqttPass"] = includeSecrets ? c.mqttPass : (c.mqttPass[0] ? MASK : "");
  o["mqttTopic"] = c.mqttTopic;
  o["remoteEnabled"] = c.remoteEnabled;
  o["remoteUrl"] = c.remoteUrl;
  o["remoteToken"] = includeSecrets ? c.remoteToken : (c.remoteToken[0] ? MASK : "");
  o["ssrActiveHigh"] = c.ssrActiveHigh;
  o["relayActiveHigh"] = c.relayActiveHigh;
  o["tempEnabled"] = c.tempEnabled;
  o["tempMaxC"] = c.tempMaxC;
  o["tempHystC"] = c.tempHystC;
  o["controlEnabled"] = c.controlEnabled;

  JsonObject k = o["ctrl"].to<JsonObject>();
  k["targetImportW"] = c.ctrl.targetImportW;
  k["bandW"] = c.ctrl.bandW;
  k["rampUpW"] = c.ctrl.rampUpW;
  k["rampMaxW"] = c.ctrl.rampMaxW;
  k["downGain"] = c.ctrl.downGain;
  k["minPvW"] = c.ctrl.minPvW;
  k["inverterMaxW"] = c.ctrl.inverterMaxW;
  k["inverterHeadroomPct"] = c.ctrl.inverterHeadroomPct;
  k["holdBaseMs"] = c.ctrl.holdBaseMs;
  k["holdMaxMs"] = c.ctrl.holdMaxMs;
  k["dataTimeoutMs"] = c.ctrl.dataTimeoutMs;
  k["distribution"] = c.ctrl.distribution;
  k["phaseImportLimitW"] = c.ctrl.phaseImportLimitW;
  k["exportLimitW"] = c.ctrl.exportLimitW;
  k["exportTargetW"] = c.ctrl.exportTargetW;

  JsonArray a = o["ch"].to<JsonArray>();
  for (int i = 0; i < NUM_CH; i++) {
    JsonObject x = a.add<JsonObject>();
    x["enabled"] = c.ch[i].enabled;
    x["ratedW"] = c.ch[i].ratedW;
    x["maxDuty"] = c.ch[i].maxDuty;
  }
  JsonArray r = o["rl"].to<JsonArray>();
  for (int i = 0; i < NUM_RELAYS; i++) {
    JsonObject x = r.add<JsonObject>();
    x["enabled"] = c.rl[i].enabled;
    x["loadW"] = c.rl[i].loadW;
    x["onDelayMs"] = c.rl[i].onDelayMs;
    x["offDelayMs"] = c.rl[i].offDelayMs;
    x["minOnMs"] = c.rl[i].minOnMs;
    x["minOffMs"] = c.rl[i].minOffMs;
    x["kind"] = c.rl[i].kind;
    x["priority"] = c.rl[i].priority;
    x["allowImportW"] = c.rl[i].allowImportW;
    x["winStartMin"] = c.rl[i].winStartMin;
    x["winEndMin"] = c.rl[i].winEndMin;
    x["minHoursDay"] = c.rl[i].minHoursDay;
    x["fillStartMin"] = c.rl[i].fillStartMin;
    x["fillEndMin"] = c.rl[i].fillEndMin;
  }
}

void configFromJson(AppConfig& c, JsonObjectConst o) {
  setStr(c.wifiSsid, sizeof(c.wifiSsid), o["wifiSsid"]);
  setStr(c.wifiPass, sizeof(c.wifiPass), o["wifiPass"], true);
  setStr(c.hostname, sizeof(c.hostname), o["hostname"]);
  setStr(c.staticIp, sizeof(c.staticIp), o["staticIp"]);
  setStr(c.gateway, sizeof(c.gateway), o["gateway"]);
  setStr(c.netmask, sizeof(c.netmask), o["netmask"]);
  setStr(c.dns, sizeof(c.dns), o["dns"]);
  setStr(c.adminPass, sizeof(c.adminPass), o["adminPass"], true);
  setStr(c.inverterIp, sizeof(c.inverterIp), o["inverterIp"]);
  setNum(c.inverterPort, o["inverterPort"]);
  setNum(c.source, o["source"]);
  setNum(c.unitId, o["unitId"]);
  setNum(c.meterUnitId, o["meterUnitId"]);
  setNum(c.pollMs, o["pollMs"]);
  setNum(c.gapMs, o["gapMs"]);
  setBool(c.invertGridSign, o["invertGridSign"]);
  setBool(c.readPhases, o["readPhases"]);
  setBool(c.mqttEnabled, o["mqttEnabled"]);
  setStr(c.mqttHost, sizeof(c.mqttHost), o["mqttHost"]);
  setNum(c.mqttPort, o["mqttPort"]);
  setStr(c.mqttUser, sizeof(c.mqttUser), o["mqttUser"]);
  setStr(c.mqttPass, sizeof(c.mqttPass), o["mqttPass"], true);
  setStr(c.mqttTopic, sizeof(c.mqttTopic), o["mqttTopic"]);
  setBool(c.remoteEnabled, o["remoteEnabled"]);
  setStr(c.remoteUrl, sizeof(c.remoteUrl), o["remoteUrl"]);
  setStr(c.remoteToken, sizeof(c.remoteToken), o["remoteToken"], true);
  setBool(c.ssrActiveHigh, o["ssrActiveHigh"]);
  setBool(c.relayActiveHigh, o["relayActiveHigh"]);
  setBool(c.tempEnabled, o["tempEnabled"]);
  setNum(c.tempMaxC, o["tempMaxC"]);
  setNum(c.tempHystC, o["tempHystC"]);
  setBool(c.controlEnabled, o["controlEnabled"]);

  JsonObjectConst k = o["ctrl"];
  if (!k.isNull()) {
    setNum(c.ctrl.targetImportW, k["targetImportW"]);
    setNum(c.ctrl.bandW, k["bandW"]);
    setNum(c.ctrl.rampUpW, k["rampUpW"]);
    setNum(c.ctrl.rampMaxW, k["rampMaxW"]);
    setNum(c.ctrl.downGain, k["downGain"]);
    setNum(c.ctrl.minPvW, k["minPvW"]);
    setNum(c.ctrl.inverterMaxW, k["inverterMaxW"]);
    setNum(c.ctrl.inverterHeadroomPct, k["inverterHeadroomPct"]);
    setNum(c.ctrl.holdBaseMs, k["holdBaseMs"]);
    setNum(c.ctrl.holdMaxMs, k["holdMaxMs"]);
    setNum(c.ctrl.dataTimeoutMs, k["dataTimeoutMs"]);
    setNum(c.ctrl.distribution, k["distribution"]);
    setNum(c.ctrl.phaseImportLimitW, k["phaseImportLimitW"]);
    setNum(c.ctrl.exportLimitW, k["exportLimitW"]);
    setNum(c.ctrl.exportTargetW, k["exportTargetW"]);
  }
  JsonArrayConst a = o["ch"];
  for (size_t i = 0; i < a.size() && i < NUM_CH; i++) {
    setBool(c.ch[i].enabled, a[i]["enabled"]);
    setNum(c.ch[i].ratedW, a[i]["ratedW"]);
    setNum(c.ch[i].maxDuty, a[i]["maxDuty"]);
  }
  JsonArrayConst r = o["rl"];
  for (size_t i = 0; i < r.size() && i < NUM_RELAYS; i++) {
    setBool(c.rl[i].enabled, r[i]["enabled"]);
    setNum(c.rl[i].loadW, r[i]["loadW"]);
    setNum(c.rl[i].onDelayMs, r[i]["onDelayMs"]);
    setNum(c.rl[i].offDelayMs, r[i]["offDelayMs"]);
    setNum(c.rl[i].minOnMs, r[i]["minOnMs"]);
    setNum(c.rl[i].minOffMs, r[i]["minOffMs"]);
    setNum(c.rl[i].kind, r[i]["kind"]);
    setNum(c.rl[i].priority, r[i]["priority"]);
    setNum(c.rl[i].allowImportW, r[i]["allowImportW"]);
    setNum(c.rl[i].winStartMin, r[i]["winStartMin"]);
    setNum(c.rl[i].winEndMin, r[i]["winEndMin"]);
    setNum(c.rl[i].minHoursDay, r[i]["minHoursDay"]);
    setNum(c.rl[i].fillStartMin, r[i]["fillStartMin"]);
    setNum(c.rl[i].fillEndMin, r[i]["fillEndMin"]);
  }

  // Saneamiento de valores
  if (c.pollMs < 1000) c.pollMs = 1000;
  if (c.ctrl.dataTimeoutMs < 3u * c.pollMs) c.ctrl.dataTimeoutMs = 3u * c.pollMs;
  if (c.ctrl.downGain < 0.2f) c.ctrl.downGain = 0.2f;
  if (c.ctrl.downGain > 1.5f) c.ctrl.downGain = 1.5f;
  if (c.ctrl.distribution > 1) c.ctrl.distribution = 0;
  if (c.source > 1) c.source = 0;
  if (c.ctrl.exportLimitW < 0) c.ctrl.exportLimitW = 0;
  if (c.ctrl.exportTargetW < 0) c.ctrl.exportTargetW = 0;
  if (c.ctrl.exportTargetW > c.ctrl.exportLimitW) c.ctrl.exportTargetW = c.ctrl.exportLimitW / 2;
  for (int i = 0; i < NUM_RELAYS; i++) {
    RelayParams& r = c.rl[i];
    if (r.kind > RK_AC) r.kind = RK_OTHER;
    if (r.priority < 1) r.priority = 1;
    if (r.priority > 9) r.priority = 9;
    if (r.loadW < 0) r.loadW = 0;
    if (r.allowImportW < 0) r.allowImportW = 0;
    if (r.minHoursDay < 0) r.minHoursDay = 0;
    if (r.minHoursDay > 24) r.minHoursDay = 24;
    int16_t* mins[] = {&r.winStartMin, &r.winEndMin, &r.fillStartMin, &r.fillEndMin};
    for (int16_t* m : mins) { if (*m < 0) *m = 0; if (*m > 1439) *m = 1439; }
    // Protecciones mínimas según el tipo de carga
    if (r.kind == RK_AC && r.minOffMs < 180000) r.minOffMs = 180000;   // compresor: 3 min parado
    if (r.kind == RK_AC && r.minOnMs < 180000) r.minOnMs = 180000;
    if (r.kind == RK_PUMP && r.minOffMs < 60000) r.minOffMs = 60000;   // motor: no arrancar seguido
    if (r.kind == RK_PUMP && r.minOnMs < 60000) r.minOnMs = 60000;
  }
  for (int i = 0; i < NUM_CH; i++) {
    if (c.ch[i].maxDuty < 0) c.ch[i].maxDuty = 0;
    if (c.ch[i].maxDuty > 1) c.ch[i].maxDuty = 1;
    if (c.ch[i].ratedW < 0) c.ch[i].ratedW = 0;
  }
}

bool configLoad(AppConfig& c) {
  configDefaults(c);
  Preferences p;
  if (!p.begin(NS, true)) return false;
  String s = p.getString(KEY, "");
  p.end();
  if (s.length() == 0) return false;
  JsonDocument doc;
  if (deserializeJson(doc, s)) return false;
  configFromJson(c, doc.as<JsonObjectConst>());
  return true;
}

bool configSave(const AppConfig& c) {
  JsonDocument doc;
  configToJson(c, doc.to<JsonObject>(), true);
  String s;
  serializeJson(doc, s);
  Preferences p;
  if (!p.begin(NS, false)) return false;
  bool ok = p.putString(KEY, s) == s.length();
  p.end();
  return ok;
}

void configErase() {
  Preferences p;
  if (p.begin(NS, false)) { p.clear(); p.end(); }
}
