// Simulación en PC del controlador contra un inversor con antivertido.
// Compilar: g++ -O2 -std=c++17 -I../src sim_controller.cpp ../src/controller.cpp -o sim && ./sim
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "controller.h"

struct Scenario {
  const char* name;
  bool clouds;
  bool relay;
  bool dropData;     // cortar comunicaciones un rato
  bool bigLoadSteps; // consumos de la nave que entran y salen
  float sigma = 1.0f; // escala de nubes
  float houseW = 1500; // consumo base de la nave
};

struct Result { double avail, baseExport, diverted, extraImport, export_, relayKWh; int relaySwitches; bool safeOnDataLoss; };

static float pvAvailable(double tHours, std::mt19937& rng, bool clouds, float& cloudFactor) {
  // Curva de día despejado de diciembre/junio aprox: 19,1 kWp, pico ~15 kW AC
  double x = (tHours - 13.5) / 4.2;  // mediodía solar ~13:30 en Madrid (hora oficial)
  float clear = (std::fabs(x) < 1.0) ? 15500.0f * (float)std::pow(std::cos(x * M_PI / 2), 1.3) : 0.0f;
  if (clouds) {
    std::uniform_real_distribution<float> u(0, 1);
    if (u(rng) < 1.0f / 900.0f) cloudFactor = (u(rng) < 0.5f) ? 0.25f + 0.3f * u(rng) : 1.0f;  // cambios cada ~90 s
  } else cloudFactor = 1.0f;
  return clear * cloudFactor;
}

// exportLimitW: exportación que permite el antivertido (0 = sin excedentes)
static Result run(const Scenario& sc, float exportLimitW, bool verbose) {
  std::mt19937 rng(42);
  std::normal_distribution<float> noise(0, 12);
  Controller c;
  for (int k = 0; k < NUM_CH; k++) { c.ch[k].enabled = true; c.ch[k].ratedW = 2000; c.ch[k].maxDuty = 1; }
  c.p.inverterMaxW = 20000;
  c.p.exportLimitW = exportLimitW;
  c.p.exportTargetW = exportLimitW / 2;
  if (sc.relay) {
    c.rl[0].enabled = true; c.rl[0].loadW = 1800;
    c.rl[0].onDelayMs = 60000; c.rl[0].offDelayMs = 30000; c.rl[0].minOnMs = 300000; c.rl[0].minOffMs = 300000;
  }

  const double dt = 0.1;             // paso de simulación 100 ms
  const double tau = 2.0;            // respuesta del antivertido Huawei (s)
  const uint32_t pollMs = 3000;
  double P = 0;                      // potencia AC del inversor
  float cloud = 1;
  ControlOutput out;
  Result r{};
  r.safeOnDataLoss = true;
  bool prevRelay = false;
  uint32_t nextPoll = 0;

  for (double t = 6 * 3600; t < 21 * 3600; t += dt) {
    uint32_t nowMs = (uint32_t)(t * 1000);
    double h = t / 3600;
    float avail = std::fmin(pvAvailable(h, rng, sc.clouds, cloud), 20000.0f);
    // Consumo de la nave
    float house = sc.houseW;
    if (sc.bigLoadSteps) {
      if (h > 10 && h < 10.5) house += 3500;
      if (h > 12.2 && h < 12.25) house += 6000;
      if (h > 15 && h < 16) house += 2500;
    }
    float ours = 0;
    for (int k = 0; k < NUM_CH; k++) ours += out.duty[k] * c.ch[k].ratedW;
    float relayW = out.relay[0] ? c.rl[0].loadW : 0;
    float load = house + ours + relayW;
    // Antivertido: el inversor intenta producir min(disponible, consumo + exportación permitida)
    double target = std::fmin((double)avail, (double)load + exportLimitW);
    P += (target - P) * (dt / tau);
    if (P > avail) P = avail;        // si baja el sol, la producción cae al instante
    double grid = load - P;          // >0 importación
    double gridNoDevice = std::fmax(0.0, (double)house - avail);
    double exportNoDevice = std::fmin(std::fmax(0.0, (double)avail - house), (double)exportLimitW);

    r.avail += std::fmax(0.0, std::fmin((double)avail - house - exportNoDevice, 6000.0 + (sc.relay ? c.rl[0].loadW : 0.0))) * dt / 3600000.0;
    r.baseExport += exportNoDevice * dt / 3600000.0;
    r.diverted += ours * dt / 3600000.0;
    r.relayKWh += relayW * dt / 3600000.0;
    r.extraImport += std::fmax(0.0, std::fmax(0.0, grid) - gridNoDevice) * dt / 3600000.0;
    r.export_ += std::fmax(0.0, -grid) * dt / 3600000.0;
    if (out.relay[0] != prevRelay) { r.relaySwitches++; prevRelay = out.relay[0]; }

    if (nowMs >= nextPoll) {
      nextPoll = nowMs + pollMs;
      Measurement m;
      bool dataLost = sc.dropData && h > 12 && h < 12.1;
      m.valid = !dataLost;
      m.gridImportW = (float)grid + noise(rng);
      m.pvInputW = (float)P * 1.02f;
      m.inverterActiveW = (float)P;
      out = c.update(m, nowMs);
      if (dataLost && (h > 12 + 20.0 / 3600) ) {
        for (int k = 0; k < NUM_CH; k++) if (out.duty[k] > 0) r.safeOnDataLoss = false;
      }
      if (verbose && ((int)(t) % 600 == 0))
        printf("%5.2fh avail=%6.0f house=%5.0f P=%6.0f grid=%6.0f demand=%5.0f duty=%.2f/%.2f/%.2f relay=%d %s\n",
               h, avail, house, P, grid, out.demandW, out.duty[0], out.duty[1], out.duty[2], out.relay[0],
               ctrlStateName(out.state));
    }
  }
  return r;
}

int main(int argc, char**) {
  bool verbose = argc > 1;
  Scenario scs[] = {
      {"Despejado, consumo fijo", false, false, false, false},
      {"Despejado, consumos variables", false, false, false, true},
      {"Nubes (cambio cada ~90 s)", true, false, false, true},
      {"Despejado + carga todo/nada 1,8 kW", false, true, false, true},
      {"Corte de comunicaciones 12:00-12:06", false, false, true, false},
      {"Nave 5 kW + variables, nubes", true, false, false, true, 1.0f, 5000},
  };
  int fails = 0;
  for (float limit : {0.0f, 200.0f}) {
  printf(limit > 0 ? "\n== Antivertido que deja exportar %.0f W (el derivador mantiene %.0f W)\n"
                   : "== Antivertido a 0 W (el derivador sondea)\n", limit, limit / 2);
  for (auto& sc : scs) {
    Result r = run(sc, limit, verbose);
    double pct = r.avail > 0 ? 100.0 * (r.diverted + r.relayKWh) / r.avail : 0;
    double impPct = (r.diverted + r.relayKWh) > 0 ? 100.0 * r.extraImport / (r.diverted + r.relayKWh) : 0;
    printf("%-38s margen=%6.1f kWh  aprovechado=%6.1f kWh (%5.1f%%)  import.extra=%5.2f kWh (%4.1f%%)  export=%5.2f kWh (sin derivador %5.2f)  rele=%4.1f kWh/%d conm.  %s\n",
           sc.name, r.avail, r.diverted + r.relayKWh, pct, r.extraImport, impPct, r.export_, r.baseExport, r.relayKWh,
           r.relaySwitches, r.safeOnDataLoss ? "" : "FALLO-SEGURIDAD");
    if (!r.safeOnDataLoss) fails++;
    if (impPct > 5.0 || r.export_ > r.baseExport + 0.05) { printf("  -> FALLO: demasiada importacion/exportacion\n"); fails++; }
  }
  }
  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
