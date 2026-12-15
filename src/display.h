// display.h - Pantalla OLED 128x64 (SSD1306) de la Heltec WiFi Kit 32
#pragma once
#include <Arduino.h>
#include "app.h"

namespace display {

// Lo que se muestra: una copia del estado, para pintar sin tener el cerrojo cogido
struct View {
  AppStatus st;
  bool enabled = false;
  float ratedW[NUM_CH] = {0, 0, 0};
  bool tempEnabled = false;
  char host[32] = "";
  bool wifiOk = false;
  int rssi = 0;
  char ip[16] = "";
  bool ap = false;               // red de configuración abierta
  char apName[24] = "";
  const char* apPass = "";
  uint32_t wifiLostMs = 0;       // tiempo sin WiFi (0 = conectada)
  uint32_t buttonHeldMs = 0;     // botón PRG mantenido (para la cuenta atrás)
};

void begin();
// Pantalla de arranque con una línea de estado (por ejemplo "Conectando WiFi...")
void splash(const char* line);
// Llamar a menudo desde loop(): pinta como mucho 4 veces por segundo
void loop(const View& v, uint32_t now);
void nextPage(uint32_t now);
void wake(uint32_t now);
// Mensaje encima de todo durante unos segundos
void message(const char* l1, const char* l2, uint32_t now, uint32_t ms = 2500);
// Copia de lo que se ve ahora, en formato PBM (P4), para /api/screen. Devuelve los bytes
// escritos (SCREEN_PBM_BYTES) o 0 si no hay pantalla.
static const size_t SCREEN_PBM_BYTES = 11 + 128 * 64 / 8;
size_t screenPbm(uint8_t* out);

}  // namespace display
