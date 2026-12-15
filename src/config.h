// config.h - Configuración persistente (NVS) y pines
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "controller.h"

#define FW_VERSION "1.0.0"

// ---- Pines (ESP32 DevKit / WROOM-32) ----
#define PIN_SSR1 25      // fase L1
#define PIN_SSR2 26      // fase L2
#define PIN_SSR3 27      // fase L3
#define PIN_RELAY1 32    // carga todo/nada 1 (contactor / bomba de calor)
#define PIN_RELAY2 33    // carga todo/nada 2
#define PIN_ONEWIRE 4    // DS18B20 opcional (pull-up 4k7 a 3V3)
#define PIN_LED 2        // LED de la placa
#define PIN_BUTTON 0     // botón BOOT: mantener 10 s => borrar configuración

struct AppConfig {
  // Red
  char wifiSsid[33] = "";
  char wifiPass[65] = "";
  char hostname[32] = "derivador";
  char adminPass[33] = "";          // vacío = sin contraseña en la web
  // Inversor
  char inverterIp[40] = "";
  uint16_t inverterPort = 502;
  uint8_t source = 0;               // 0 = SDongle / inversor, 1 = SmartLogger
  uint8_t unitId = 1;               // SDongle: normalmente 1 (WiFi del inversor: 0). SmartLogger: dirección RS485 del inversor
  uint8_t meterUnitId = 11;         // solo SmartLogger: dirección RS485 del contador
  uint16_t pollMs = 3000;
  uint16_t gapMs = 50;
  bool invertGridSign = false;
  bool readPhases = true;
  // MQTT (opcional)
  bool mqttEnabled = false;
  char mqttHost[64] = "";
  uint16_t mqttPort = 1883;
  char mqttUser[33] = "";
  char mqttPass[65] = "";
  char mqttTopic[48] = "derivador";
  // Salidas
  bool ssrActiveHigh = true;
  bool relayActiveHigh = true;
  // Temperatura (opcional)
  bool tempEnabled = false;
  float tempMaxC = 75;
  float tempHystC = 5;
  // Control
  bool controlEnabled = true;
  ControlParams ctrl;
  ChannelParams ch[NUM_CH];
  RelayParams rl[NUM_RELAYS];
};

void configDefaults(AppConfig& c);
bool configLoad(AppConfig& c);
bool configSave(const AppConfig& c);
void configErase();
void configToJson(const AppConfig& c, JsonObject o, bool includeSecrets);
// Aplica solo los campos presentes. Las contraseñas "********" se ignoran.
void configFromJson(AppConfig& c, JsonObjectConst o);
