// Pruebas de las cargas todo/nada (relés): bombas, aire acondicionado, otros.
// Compilar: g++ -std=c++17 -I../src test_relays.cpp ../src/controller.cpp -o t && ./t
#include <cmath>
#include <cstdio>
#include <functional>
#include "controller.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("  FALLO: " __VA_ARGS__); printf("\n"); fails++; } } while (0)

// Planta: inversor con antivertido a 0 W que responde en ~2 s, consumo de la casa y las cargas.
struct Sim {
  Controller c;
  double t = 0;              // s desde medianoche
  double P = 0;              // potencia AC del inversor
  ControlOutput out;
  double importKWh = 0, relayKWh[NUM_RELAYS] = {0, 0};
  int starts[NUM_RELAYS] = {0, 0};
  bool prev[NUM_RELAYS] = {false, false};
  bool clock = true;
  std::function<float(double)> avail = [](double) { return 0.0f; };  // FV disponible (W) según hora
  float house = 500;

  Sim() {
    for (int k = 0; k < NUM_CH; k++) c.ch[k].enabled = false;  // sin resistencias
    c.p.inverterMaxW = 20000;
  }
  void run(double fromH, double toH) {
    const double dt = 0.1;
    double nextPoll = 0;
    for (t = fromH * 3600; t < toH * 3600; t += dt) {
      float av = avail(t / 3600);
      float load = house;
      for (int k = 0; k < NUM_CH; k++) load += out.duty[k] * c.ch[k].ratedW;
      for (int i = 0; i < NUM_RELAYS; i++) if (out.relay[i]) load += c.rl[i].loadW;
      double target = std::fmin((double)av, (double)load);
      P += (target - P) * (dt / 2.0);
      if (P > av) P = av;
      double grid = load - P;
      double gridBase = std::fmax(0.0, (double)house - av);
      importKWh += std::fmax(0.0, std::fmax(0.0, grid) - gridBase) * dt / 3600000.0;
      for (int i = 0; i < NUM_RELAYS; i++) {
        if (out.relay[i]) relayKWh[i] += c.rl[i].loadW * dt / 3600000.0;
        if (out.relay[i] && !prev[i]) starts[i]++;
        prev[i] = out.relay[i];
      }
      if (t >= nextPoll) {
        nextPoll = t + 3;
        int day = (int)(t / 86400);
        int minute = (int)((t - day * 86400.0) / 60);
        c.setClock(clock, minute);
        Measurement m;
        m.valid = true;
        m.gridImportW = (float)grid;
        m.pvInputW = (float)P * 1.02f + (av > 0 ? 50 : 0);
        m.inverterActiveW = (float)P;
        out = c.update(m, (uint32_t)(t * 1000));
      }
    }
  }
};

static void pump(RelayParams& r, float w) {
  r.enabled = true; r.kind = RK_PUMP; r.loadW = w;
  r.onDelayMs = 60000; r.offDelayMs = 30000; r.minOnMs = 300000; r.minOffMs = 300000;
}

int main() {
  {
    printf("1. Solo bomba 2 kW, sobran 3 kW: se enciende y se queda\n");
    Sim s; pump(s.c.rl[0], 2000);
    s.avail = [](double) { return 3500.0f; };
    s.run(10, 12);
    CHECK(s.out.relay[0], "la bomba deberia estar encendida");
    CHECK(s.starts[0] == 1, "arranques=%d (esperado 1)", s.starts[0]);
    CHECK(s.importKWh < 0.05, "importacion extra %.3f kWh", s.importKWh);
    CHECK(s.relayKWh[0] > 3.8, "bomba %.2f kWh en 2 h", s.relayKWh[0]);
  }
  {
    printf("2. Solo bomba 2 kW, sobra 1 kW: prueba, falla y cada vez espera mas\n");
    Sim s; pump(s.c.rl[0], 2000);
    s.avail = [](double) { return 1500.0f; };
    s.run(10, 14);
    printf("   arranques en 4 h: %d, importacion extra %.2f kWh, espera actual %u min\n", s.starts[0], s.importKWh,
           s.c.relayBackoffMs(0) / 60000);
    CHECK(s.starts[0] >= 2 && s.starts[0] <= 6, "arranques=%d", s.starts[0]);
    CHECK(s.c.relayBackoffMs(0) >= 1200000, "la espera deberia haber crecido");
    CHECK(s.importKWh < 0.15, "importacion extra %.2f kWh", s.importKWh);
  }
  {
    printf("3. Nubes cada 4 min (5 kW / 0,8 kW): pocos arranques por hora\n");
    Sim s; pump(s.c.rl[0], 2000);
    s.avail = [](double h) { return fmod(h * 60, 8) < 4 ? 5000.0f : 800.0f; };
    s.run(10, 14);
    printf("   arranques en 4 h: %d, bomba %.1f kWh, importacion extra %.2f kWh\n", s.starts[0], s.relayKWh[0], s.importKWh);
    CHECK(s.starts[0] <= 24, "arranques=%d (max 6/h)", s.starts[0]);
  }
  {
    printf("3b. Aire acondicionado con sobra 1 kW: respeta su minimo encendido en cada prueba\n");
    Sim s; pump(s.c.rl[0], 2000); s.c.rl[0].kind = RK_AC; s.c.rl[0].minOnMs = 600000;
    s.avail = [](double) { return 1500.0f; };
    s.run(10, 12);
    printf("   arranques en 2 h: %d\n", s.starts[0]);
    CHECK(s.starts[0] >= 1 && s.starts[0] <= 4, "arranques=%d", s.starts[0]);
  }
  {
    printf("4. Horas minimas: 4 h al dia; dia sin sol: se completa de 0:00 a 8:00\n");
    Sim s; pump(s.c.rl[0], 1000);
    s.c.rl[0].minHoursDay = 4; s.c.rl[0].fillStartMin = 0; s.c.rl[0].fillEndMin = 480;
    s.avail = [](double) { return 0.0f; };
    s.run(20, 32);   // de 20:00 a 8:00 del dia siguiente
    printf("   horas encendida: %.2f, arranques %d\n", s.relayKWh[0], s.starts[0]);
    CHECK(fabs(s.relayKWh[0] - 4.0) < 0.05, "deberia haber funcionado 4 h (%.2f)", s.relayKWh[0]);
    CHECK(s.starts[0] == 1, "arranques=%d", s.starts[0]);
  }
  {
    printf("5. Horas minimas ya cumplidas con sol: de noche no se enciende\n");
    Sim s; pump(s.c.rl[0], 2000);
    s.c.rl[0].minHoursDay = 3; s.c.rl[0].fillStartMin = 0; s.c.rl[0].fillEndMin = 480;
    s.avail = [](double h) { return (h > 10 && h < 15) ? 4000.0f : 0.0f; };
    s.run(9, 16);
    double day = s.relayKWh[0];
    s.run(16, 31);
    printf("   con sol %.1f h; de noche %.2f h\n", day / 2, (s.relayKWh[0] - day) / 2);
    CHECK(day / 2 > 4, "con sol deberia pasar de 4 h");
    CHECK(s.relayKWh[0] - day < 0.01, "de noche no deberia encenderse");
  }
  {
    printf("6. Sin hora valida no hay horas minimas\n");
    Sim s; pump(s.c.rl[0], 1000); s.clock = false;
    s.c.rl[0].minHoursDay = 4;
    s.run(0, 8);
    CHECK(s.relayKWh[0] < 0.001, "no deberia encenderse");
  }
  {
    printf("7. Franja 12:00-14:00: con sol todo el dia solo funciona en la franja\n");
    Sim s; pump(s.c.rl[0], 1000);
    s.c.rl[0].winStartMin = 12 * 60; s.c.rl[0].winEndMin = 14 * 60;
    s.avail = [](double) { return 4000.0f; };
    s.run(9, 17);
    printf("   bomba %.2f h\n", s.relayKWh[0]);
    CHECK(s.relayKWh[0] > 1.7 && s.relayKWh[0] <= 2.05, "deberia funcionar ~2 h (%.2f)", s.relayKWh[0]);
  }
  {
    printf("8. Dos cargas, sobran 2,5 kW: la de prioridad 1 se queda; la otra prueba y se apaga ella\n");
    Sim s; pump(s.c.rl[0], 1500); pump(s.c.rl[1], 1500);
    s.c.rl[0].priority = 2; s.c.rl[1].priority = 1;   // el relé 2 va primero
    s.avail = [](double) { return 3000.0f; };
    s.run(10, 13);
    printf("   rele1 %.2f kWh (%d arranques), rele2 %.2f kWh (%d arranques)\n", s.relayKWh[0], s.starts[0],
           s.relayKWh[1], s.starts[1]);
    CHECK(s.out.relay[1] && !s.out.relay[0], "deberia quedar encendido solo el rele 2");
    CHECK(s.starts[1] == 1, "el rele 2 no deberia apagarse");
  }
  {
    printf("9. Red tolerada 600 W: bomba 2 kW con 1,6 kW de sobra se queda encendida\n");
    Sim s; pump(s.c.rl[0], 2000); s.c.rl[0].allowImportW = 600;
    s.avail = [](double) { return 2100.0f; };
    s.run(10, 12);
    CHECK(s.out.relay[0] && s.starts[0] == 1, "deberia seguir encendida (arranques %d)", s.starts[0]);
  }
  {
    printf("10. Con resistencias de 6 kW y bomba 1,5 kW: las resistencias hacen de sonda\n");
    Sim s; pump(s.c.rl[0], 1500);
    for (int k = 0; k < NUM_CH; k++) { s.c.ch[k].enabled = true; s.c.ch[k].ratedW = 2000; }
    s.avail = [](double) { return 4500.0f; };
    s.run(10, 12);
    CHECK(s.out.relay[0] && s.starts[0] == 1, "la bomba deberia encenderse una vez (arranques %d)", s.starts[0]);
    CHECK(s.importKWh < 0.15, "importacion extra %.3f kWh", s.importKWh);
  }
  {
    printf("11. Se pone el sol con la bomba encendida por sol: se apaga\n");
    Sim s; pump(s.c.rl[0], 1000);
    s.avail = [](double h) { return h < 11 ? 3000.0f : 0.0f; };
    s.run(10, 11.2);
    CHECK(!s.out.relay[0], "deberia estar apagada");
    CHECK(s.out.relayWhy[0] == RW_OFF, "motivo deberia ser apagado");
  }
  printf("12. Horas del dia guardadas: se recuperan si el dia del rele no ha cambiado\n");
  {
    const uint32_t H = 3600000;
    auto left = [&](int nowMin, int fillEnd, uint32_t ago) {
      Controller c; c.rl[0].fillEndMin = fillEnd; c.setClock(true, nowMin); c.restoreRelay(0, 3 * H, ago); return c.relayHours(0);
    };
    CHECK(left(12 * 60, 8 * 60, 10) == 3, "mismo dia");
    CHECK(left(8 * 60 + 5, 8 * 60, 10) == 0, "guardado antes del cambio de dia");
    CHECK(left(8 * 60 + 5, 8 * 60, 5) == 3, "guardado justo en el cambio");
    CHECK(left(2 * 60, 8 * 60, 180) == 3, "pasa la medianoche pero no el cambio");
    CHECK(left(12 * 60, 8 * 60, 1440) == 0, "guardado ayer a la misma hora");
    CHECK(left(12 * 60, 8 * 60, 5000) == 0, "guardado hace dias");
    Controller c; c.restoreRelay(0, 3 * H, 1); CHECK(c.relayHours(0) == 0, "sin hora valida no recupera");
  }
  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
