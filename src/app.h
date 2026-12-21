// app.h - Estado compartido entre la tarea de control y la web/MQTT
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"
#include "huawei.h"

struct AppStatus {
  HuaweiData hw;
  ControlOutput out;
  float gridImportW = 0;
  float divertedW = 0;          // potencia estimada que están consumiendo las salidas
  float tempC = NAN;
  bool overTemp = false;
  bool signWarning = false;     // posible signo del contador invertido
  double kWhToday = 0;
  double kWhTotal = 0;
  uint8_t probeFailures = 0;
  float capacityW = 0;
  float relayHours[NUM_RELAYS] = {0, 0};
  uint32_t relayBackoffS[NUM_RELAYS] = {0, 0};
};

struct ManualCmd {
  bool pending = false;
  bool cancel = false;
  int ch = 0;
  float duty = 0;
  uint32_t seconds = 0;
};

extern AppConfig gCfg;          // protegido por gLock
extern AppStatus gStatus;       // protegido por gLock
extern ManualCmd gManual;       // protegido por gLock
extern volatile uint32_t gCfgVersion;
extern SemaphoreHandle_t gLock;

// Recursivo: la misma tarea puede tomarlo dos veces (p. ej. statusToJson con el cerrojo ya puesto)
struct Lock {
  Lock() { xSemaphoreTakeRecursive(gLock, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(gLock); }
};

void statusToJson(const AppStatus& s, const AppConfig& c, JsonObject o);

// main.cpp: activar o desactivar el control (guarda la configuración)
void appSetControlEnabled(bool on, const char* origin);
// main.cpp: hay una actualización de firmware en marcha
bool appUpdating();
// Motivo del próximo reinicio; se guarda y sale en el estado tras arrancar ("bootWhy")
void restartBecause(const char* why);
extern char gBootWhy[48];
// remote.cpp
void remoteBegin();
void remoteStatusJson(JsonObject o);
// Tras cada lectura buena: para poder mandar luego los minutos sin conexión. ph: compra por fase o nullptr
void remoteSample(float grid, float inv, float div, float pv, const float* ph);
// true si la web remota ha contestado (aunque sea con un error) en los últimos maxMs
bool remoteReachable(uint32_t maxMs);
// main.cpp: nodo WiFi al que está conectado y los demás de la misma red que se ven
void wifiStatusJson(JsonObject o);
// web.cpp
void webBegin();
void webLoop();
// mqtt.cpp
void mqttLoop();
void mqttPublishStatus();
