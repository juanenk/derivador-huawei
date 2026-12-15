// Pulsaciones del botón PRG
#include <cstdio>
#include "button.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)

// Simula el botón: pulsado entre [t0, t1) con un paso de 10 ms. Devuelve los eventos en orden.
static int press(ButtonFsm& b, uint32_t& t, uint32_t holdMs, ButtonFsm::Event* ev, int max) {
  int n = 0;
  for (uint32_t end = t + holdMs; t < end; t += 10) { auto e = b.update(true, t); if (e && n < max) ev[n++] = e; }
  for (uint32_t end = t + 200; t < end; t += 10) { auto e = b.update(false, t); if (e && n < max) ev[n++] = e; }
  return n;
}

int main() {
  ButtonFsm b; uint32_t t = 1000; ButtonFsm::Event ev[4];
  CHECK(press(b, t, 300, ev, 4) == 1 && ev[0] == ButtonFsm::Short);
  CHECK(press(b, t, 2000, ev, 4) == 0);                                // entre 1 y 3 s: nada
  CHECK(press(b, t, 4000, ev, 4) == 1 && ev[0] == ButtonFsm::Long);
  CHECK(press(b, t, 12000, ev, 4) == 1 && ev[0] == ButtonFsm::Reset);  // solo Reset, ni Long al soltar
  CHECK(press(b, t, 20, ev, 4) == 0);                                  // rebote de 20 ms: ignorado
  // Mientras se mantiene, heldMs crece (para la cuenta atrás en pantalla)
  ButtonFsm c; uint32_t u = 0;
  for (; u < 2000; u += 10) c.update(true, u);
  CHECK(c.down() && c.heldMs(u) >= 1900);
  // Arranque con el botón suelto: ningún evento
  ButtonFsm d; bool any = false;
  for (uint32_t k = 0; k < 1000; k += 10) any |= d.update(false, k) != ButtonFsm::None;
  CHECK(!any);
  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
