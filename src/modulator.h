// modulator.h - Modulación por ciclos completos para SSR con paso por cero
//
// Cada 20 ms (un ciclo de red a 50 Hz) se decide si cada SSR conduce o no, con un
// acumulador sigma-delta. Con un SSR de paso por cero:
//   - entra en conducción en el siguiente paso por cero,
//   - deja de conducir en el siguiente paso por cero tras quitar la señal,
// así que cada "ventana" de 20 ms se traduce en un ciclo completo (dos semiciclos):
// sin componente continua, sin armónicos de corte de fase y sin necesidad de
// detector de paso por cero en la placa.
// Resolución práctica: 1 % sobre 100 ciclos (2 s); la media que ve el contador es estable.
#pragma once
#include <stdint.h>
#include "controller.h"

namespace modulator {
void begin(const uint8_t pins[NUM_CH], bool activeHigh);
void setDuty(int ch, float duty);   // 0..1
float getDuty(int ch);
void allOff();
// Bloqueo: mientras esté activo los SSR quedan apagados, aunque se llame a setDuty()
void setInhibit(bool on);
bool inhibited();
}
