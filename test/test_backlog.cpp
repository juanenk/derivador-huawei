// Pruebas de backlog.h (minutos que no se pudieron enviar a la web remota)
#include <cstdio>
#include "backlog.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const uint32_t T0 = 1800000000u;   // múltiplo de 60
static Backlog::Store st;
// Una lectura cada 3 s durante `mins` minutos; si `net`, un envío cada 10 s
static void run(Backlog& b, uint32_t t, int mins, bool net, float grid = 1000) {
  float ph[3] = {600, -100, 500};
  for (uint32_t s = 0; s < (uint32_t)mins * 60; s++) {
    if (s % 3 == 0) b.add(t + s, grid, 3000, 0, 3100, ph);
    if (net && s % 10 == 5) b.sent(t + s - 1, t + s);
  }
}
int main() {
  memset(&st, 0xA5, sizeof st);           // basura de la RTC tras un corte de luz
  Backlog b; b.begin(&st); CHECK(b.count() == 0);
  run(b, T0, 10, true); CHECK(b.count() == 0);                    // con red no guarda nada
  run(b, T0 + 600, 5, false); run(b, T0 + 900, 2, true);          // corte de 5 min
  CHECK(b.count() == 5);
  CHECK(b.at(0).min == T0 / 60 + 10 && b.at(4).min == T0 / 60 + 14);
  CHECK(b.at(0).v[0] == 500 && b.at(0).v[1] == 1500 && b.at(0).v[5] == -50);
  { Backlog r; r.begin(&st); CHECK(r.count() == 5); }             // sobrevive a un reinicio
  b.dropUpTo(T0 / 60 + 12); CHECK(b.count() == 2 && b.at(0).min == T0 / 60 + 13);
  { Backlog r; r.begin(&st); CHECK(r.count() == 2); }
  b.dropUpTo(T0 / 60 + 14); CHECK(b.count() == 0);
  // Lleno: se quedan los últimos 240
  { Backlog f; f.begin(&st); run(f, T0, 300, false); f.tick(T0 + 300 * 60);
    CHECK(f.count() == 240 && f.at(0).min == T0 / 60 + 60 && f.at(239).min == T0 / 60 + 299);
    st.r[7].v[2] ^= 1; Backlog r; r.begin(&st); CHECK(r.count() == 0); }   // dato dañado: a cero
  // Envío entre dos minutos: no cuenta como enviado
  { Backlog f; f.begin(&st); f.add(T0 + 5, 1, 1, 1, 1, nullptr); f.sent(T0 + 58, T0 + 61); f.tick(T0 + 62);
    CHECK(f.count() == 1 && f.at(0).v[4] == Backlog::NO_PHASE); f.dropUpTo(0xFFFFFFFF); }
  // El minuto se cierra tarde, ya con envíos en el siguiente
  { Backlog f; f.begin(&st); f.add(T0 + 5, 1, 1, 1, 1, nullptr); f.sent(T0 + 30, T0 + 31); f.sent(T0 + 60, T0 + 61);
    f.tick(T0 + 62); CHECK(f.count() == 0); }
  // Sin hora, y reloj que retrocede
  { Backlog f; f.begin(&st); run(f, 100, 5, false); CHECK(f.count() == 0);
    f.add(T0 + 600, 1, 1, 1, 1, nullptr); f.add(T0, 1, 1, 1, 1, nullptr); CHECK(f.count() == 0); }
  // Potencias fuera de rango
  { Backlog f; f.begin(&st); f.add(T0, 1e6f, -1e6f, 0, 0, nullptr); f.tick(T0 + 60);
    CHECK(f.at(0).v[0] == 32767 && f.at(0).v[1] == -32767); }
  CHECK(sizeof(Backlog::Store) < 5200);   // la RTC lenta tiene 8 kB
  printf("backlog: %s\n", fails ? "FALLOS" : "OK");
  return fails ? 1 : 0;
}
