// Modulación por ciclos completos y bloqueo de salidas durante las actualizaciones
#include <cstdio>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "modulator.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const uint8_t PINS[NUM_CH] = {25, 26, 27};

// Ciclos de red (de n) en los que el SSR ha estado conduciendo
static int onCycles(int ch, int n, int onLevel) {
  int c = 0;
  for (int i = 0; i < n; i++) { stubTimerCb(nullptr); c += stubGpio[PINS[ch]] == onLevel; }
  return c;
}

static void run(bool activeHigh) {
  const int ON = activeHigh ? 1 : 0;
  modulator::begin(PINS, activeHigh);
  for (int k = 0; k < NUM_CH; k++) CHECK(stubGpio[PINS[k]] != ON);

  modulator::setDuty(0, 0.3f);
  modulator::setDuty(1, 1.0f);
  CHECK(onCycles(0, 1000, ON) == 300);
  CHECK(onCycles(1, 100, ON) == 100);
  CHECK(onCycles(2, 100, ON) == 0);

  // Bloqueo: apaga al instante y la tarea de control no puede volver a encender
  modulator::setInhibit(true);
  CHECK(modulator::inhibited() && stubGpio[PINS[1]] != ON);
  modulator::setDuty(0, 1.0f);
  modulator::setDuty(1, 0.5f);
  CHECK(onCycles(0, 200, ON) == 0);
  CHECK(onCycles(1, 200, ON) == 0);

  // Desbloqueo: vuelve a obedecer
  modulator::setInhibit(false);
  CHECK(onCycles(0, 100, ON) == 100);
  modulator::allOff();
}

int main() {
  run(true);
  run(false);
  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
