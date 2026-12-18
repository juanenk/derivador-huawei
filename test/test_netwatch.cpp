// Pruebas de netwatch.h (reconexión y reinicio por falta de comunicación)
#include <cstdio>
#include <initializer_list>
#include "netwatch.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const uint32_t MIN = 60000;
struct Run { int rec = 0, boots = 0; uint32_t firstRec = 0, bootAt = 0; };
// Simula hasta `mins` minutos o hasta el primer reinicio
static Run run(NetWatch& w, NetWatch::In in, NetWatch::Persist& p, uint32_t t0, uint32_t mins) {
  Run r;
  for (uint32_t t = 0; t <= mins * MIN; t += 1000) {
    auto a = w.step(in, p, t0 + t);
    if (a == NetWatch::Reconnect && !r.rec++) r.firstRec = t;
    if (a == NetWatch::Reboot) { r.boots++; r.bootAt = t; break; }
  }
  return r;
}
int main() {
  NetWatch::In ok; ok.lan = ok.webUsed = ok.web = true;
  NetWatch::In noLan = ok; noLan.lan = noLan.web = false;
  NetWatch::In noWeb = ok; noWeb.web = false;
  // Desbordamiento de millis() incluido: t0 cerca del máximo
  for (uint32_t t0 : {0u, 0xFFFFFFFFu - 5 * MIN}) {
    { NetWatch w; NetWatch::Persist p{0, 0}; Run r = run(w, ok, p, t0, 300); CHECK(!r.rec && !r.boots); }
    { // sin red: reconecta a los 2 min, reinicia a los 10; el siguiente reinicio, a la hora
      NetWatch::Persist p{0, 0};
      { NetWatch w; Run r = run(w, noLan, p, t0, 300); CHECK(r.firstRec == 2 * MIN); CHECK(r.rec == 4); CHECK(r.bootAt == 10 * MIN); }
      { NetWatch w; Run r = run(w, noLan, p, t0, 300); CHECK(r.bootAt == 60 * MIN); }
      { NetWatch w; w.step(ok, p, t0); CHECK(p.lanReboots == 0); Run r = run(w, noLan, p, t0, 300); CHECK(r.bootAt == 10 * MIN); }
    }
    { // sin web: una reconexión, un reinicio y ya no insiste
      NetWatch::Persist p{0, 0};
      { NetWatch w; Run r = run(w, noWeb, p, t0, 300); CHECK(r.rec == 1 && r.firstRec == 15 * MIN); CHECK(r.bootAt == 30 * MIN); }
      { NetWatch w; Run r = run(w, noWeb, p, t0, 600); CHECK(r.boots == 0 && r.rec == 1); }
      { NetWatch w; w.step(ok, p, t0); CHECK(p.webReboots == 0); }
    }
    { // sin web pero con cargas encendidas: no tocar nada
      NetWatch w; NetWatch::Persist p{0, 0}; NetWatch::In i = noWeb; i.loadsOn = true;
      Run r = run(w, i, p, t0, 600); CHECK(!r.rec && !r.boots);
    }
    { // web remota sin usar
      NetWatch w; NetWatch::Persist p{0, 0}; NetWatch::In i = noWeb; i.webUsed = false;
      Run r = run(w, i, p, t0, 600); CHECK(!r.rec && !r.boots);
    }
    { // alguien configurando por la red propia: ni reconectar ni reiniciar
      NetWatch w; NetWatch::Persist p{0, 0}; NetWatch::In i = noLan; i.apClient = true;
      Run r = run(w, i, p, t0, 600); CHECK(!r.rec && !r.boots);
    }
  }
  CHECK(worthRoaming(-90, -70)); CHECK(!worthRoaming(-90, -85)); CHECK(!worthRoaming(-70, -50));
  printf(fails ? "netwatch: %d fallos\n" : "netwatch: OK\n", fails);
  return fails ? 1 : 0;
}
