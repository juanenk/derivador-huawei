// Ida y vuelta de la configuración por JSON
#include "config.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main() {
  AppConfig a; strcpy(a.wifiPass, "secreta"); strcpy(a.inverterIp, "192.168.1.50");
  a.ctrl.targetImportW = 77; a.ch[2].ratedW = 1500; a.rl[1].enabled = true; a.rl[1].minOnMs = 123456; a.unitId = 0;
  JsonDocument d; configToJson(a, d.to<JsonObject>(), false);
  CHECK(strcmp(d["wifiPass"], "********") == 0);
  AppConfig b; strcpy(b.wifiPass, "secreta");
  configFromJson(b, d.as<JsonObjectConst>());
  CHECK(strcmp(b.wifiPass, "secreta") == 0);      // la máscara no sobrescribe
  CHECK(strcmp(b.inverterIp, "192.168.1.50") == 0 && b.unitId == 0);
  CHECK(b.ctrl.targetImportW == 77 && b.ch[2].ratedW == 1500 && b.rl[1].enabled && b.rl[1].minOnMs == 123456);
  JsonDocument p; deserializeJson(p, "{\"ctrl\":{\"downGain\":9},\"pollMs\":100,\"ch\":[{\"maxDuty\":3}]}");
  configFromJson(b, p.as<JsonObjectConst>());
  CHECK(b.ctrl.downGain == 1.5f && b.pollMs == 1000 && b.ch[0].maxDuty == 1 && b.ctrl.dataTimeoutMs >= 3000);
  JsonDocument n; deserializeJson(n, "{\"staticIp\":\"192.168.1.191\",\"gateway\":\"192.168.1.1\"}");
  configFromJson(b, n.as<JsonObjectConst>());
  CHECK(!strcmp(b.staticIp, "192.168.1.191") && !strcmp(b.gateway, "192.168.1.1") && !strcmp(b.netmask, "255.255.255.0"));
  JsonDocument rm; deserializeJson(rm, "{\"remoteEnabled\":true,\"remoteUrl\":\"https://solar.ejemplo.com/api.php\",\"remoteToken\":\"abc123\"}");
  configFromJson(b, rm.as<JsonObjectConst>());
  CHECK(b.remoteEnabled && !strcmp(b.remoteUrl, "https://solar.ejemplo.com/api.php") && !strcmp(b.remoteToken, "abc123"));
  JsonDocument s; deserializeJson(s, "{\"source\":1,\"meterUnitId\":11,\"unitId\":1}");
  configFromJson(b, s.as<JsonObjectConst>());
  CHECK(b.source == 1 && b.meterUnitId == 11 && b.unitId == 1);
  JsonDocument q; deserializeJson(q, "{\"ctrl\":{\"exportLimitW\":200,\"exportTargetW\":500}}");
  configFromJson(b, q.as<JsonObjectConst>());
  CHECK(b.ctrl.exportLimitW == 200 && b.ctrl.exportTargetW == 100);   // objetivo por encima del límite => la mitad
  // Relés: tipo, prioridad, franjas y horas mínimas; protecciones mínimas del aire acondicionado
  JsonDocument r; deserializeJson(r, "{\"rl\":[{},{\"kind\":2,\"priority\":0,\"minOffMs\":1000,\"minOnMs\":0,"
    "\"winStartMin\":600,\"winEndMin\":1200,\"minHoursDay\":30,\"fillStartMin\":-5,\"fillEndMin\":480,\"allowImportW\":300}]}");
  configFromJson(b, r.as<JsonObjectConst>());
  CHECK(b.rl[1].kind == RK_AC && b.rl[1].priority == 1 && b.rl[1].minOffMs == 180000 && b.rl[1].minOnMs == 180000);
  CHECK(b.rl[1].winStartMin == 600 && b.rl[1].winEndMin == 1200 && b.rl[1].minHoursDay == 24 && b.rl[1].fillStartMin == 0);
  CHECK(b.rl[1].allowImportW == 300);
  JsonDocument r2; configToJson(b, r2.to<JsonObject>(), true);
  AppConfig c2; configFromJson(c2, r2.as<JsonObjectConst>());
  CHECK(c2.rl[1].kind == RK_AC && c2.rl[1].winEndMin == 1200 && c2.rl[1].fillEndMin == 480);
  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
