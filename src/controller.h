// controller.h - Lógica de control del derivador (C++ puro, sin dependencias de Arduino)
//
// Idea clave para instalaciones SIN EXCEDENTES (antivertido):
//   El contador nunca marca exportación porque el inversor recorta. Por eso no se
//   "persigue la exportación" como en un derivador clásico: se AÑADE carga mientras
//   la red no tenga que aportar nada, y se QUITA en cuanto aparece importación.
//   Al añadir carga, el antivertido deja de recortar y el inversor produce más.
//
// Si el antivertido deja exportar un poco (por ejemplo 200 W), basta con ver exportación
// para saber que sobra: con exportLimitW > 0 el control persigue una exportación pequeña
// (exportTargetW) sin necesidad de sondear.
//
// Convención de signos en este fichero: gridImportW > 0 => estamos comprando a la red.
#pragma once
#include <stdint.h>

#define NUM_CH 3       // salidas moduladas (SSR), una por fase
#define NUM_RELAYS 2   // salidas todo/nada (contactores, bomba de calor...)

struct ControlParams {
  float targetImportW = 40;      // consigna: importación objetivo (W)
  float bandW = 80;              // banda muerta por encima de la consigna (W)
  float rampUpW = 150;           // primer escalón de subida en cada ciclo de sondeo (W)
  float rampMaxW = 1200;         // escalón máximo cuando la subida se mantiene (rampa acelerada)
  float downGain = 1.0f;         // fracción del exceso de importación que se quita por ciclo
  float minPvW = 300;            // por debajo de esta potencia FV todo apagado (W)
  float inverterMaxW = 20000;    // potencia AC máxima del inversor (W)
  float inverterHeadroomPct = 2; // si el inversor está a menos de este % de su máximo, no se sube
  uint32_t holdBaseMs = 6000;    // espera mínima tras una bajada antes de volver a sondear
  uint32_t holdMaxMs = 60000;    // espera máxima (crece si los sondeos fallan seguidos)
  uint32_t dataTimeoutMs = 15000;// sin datos válidos durante este tiempo => todo apagado
  uint8_t distribution = 0;      // 0 = equilibrado entre fases, 1 = secuencial (prioridad 1,2,3)
  float phaseImportLimitW = 0;   // 0 = desactivado. Importación máxima tolerada por fase
  float exportLimitW = 0;        // exportación que permite el antivertido (0 = sin excedentes: sondeo)
  float exportTargetW = 100;     // con exportLimitW > 0: exportación que se intenta mantener
};

struct ChannelParams {
  bool enabled = true;
  float ratedW = 2000;           // potencia nominal de la resistencia de esa fase
  float maxDuty = 1.0f;          // límite de modulación (0..1)
};

// Tipo de carga de un relé. Solo cambia los valores que propone la web y unas protecciones
// mínimas (por ejemplo, un compresor no se vuelve a arrancar antes de 3 minutos).
enum RelayKind : uint8_t { RK_OTHER = 0, RK_PUMP = 1, RK_AC = 2 };

// Cargas todo/nada (relés). Cómo se decide encenderlas:
//  - Con resistencias en los SSR que puedan absorber más que la carga: las resistencias hacen de
//    sonda; si llevan onDelayMs absorbiendo más que la carga, la potencia pasa a la carga.
//  - Sin resistencias (o con menos potencia que la carga): PRUEBA. Si la red no aporta nada y el
//    inversor no está al máximo, se enciende y se mira. Si al poco aparece importación, se apaga
//    y la siguiente prueba espera el doble (hasta 1 h). Si aguanta, se queda.
//  - Horas mínimas al día: si al empezar la franja de completar (fillStartMin) no se han
//    cumplido con sol, se enciende hasta cumplirlas aunque haya que comprar. El "día" de cada
//    relé empieza al acabar esa franja (por defecto de 0:00 a 8:00, horario valle).
struct RelayParams {
  bool enabled = false;
  uint8_t kind = RK_OTHER;
  uint8_t priority = 1;          // 1 = la primera en encenderse y la última en apagarse
  float loadW = 2000;            // consumo aproximado de la carga todo/nada
  uint32_t onDelayMs = 60000;    // excedente sostenido necesario para encender
  uint32_t offDelayMs = 30000;   // importación sostenida necesaria para apagar
  uint32_t minOnMs = 300000;     // tiempo mínimo encendido
  uint32_t minOffMs = 300000;    // tiempo mínimo apagado
  float allowImportW = 0;        // red que se tolera con la carga encendida antes de apagarla
  int16_t winStartMin = 0;       // franja en la que puede usar excedentes (minuto del día;
  int16_t winEndMin = 0;         //   inicio = fin: todo el día)
  float minHoursDay = 0;         // horas mínimas al día (0 = sin mínimo)
  int16_t fillStartMin = 0;      // franja para completar las horas mínimas con red
  int16_t fillEndMin = 480;      //   (también marca el cambio de día de este relé)
};

// Por qué está encendido un relé
enum RelayWhy : uint8_t { RW_OFF = 0, RW_SUN = 1, RW_FILL = 2, RW_MANUAL = 3 };
const char* relayWhyName(uint8_t w);

struct Measurement {
  bool valid = false;
  float gridImportW = 0;         // >0 importando, <0 exportando
  bool hasPhases = false;
  float phaseImportW[3] = {0, 0, 0};
  float pvInputW = 0;            // potencia de entrada CC del inversor
  float inverterActiveW = 0;     // potencia activa AC del inversor
};

enum class CtrlState : uint8_t {
  Disabled, NoData, NoSun, Manual, Rising, Holding, Stable, Falling, Saturated, OverTemp
};
const char* ctrlStateName(CtrlState s);

struct ControlOutput {
  float duty[NUM_CH] = {0, 0, 0};
  bool relay[NUM_RELAYS] = {false, false};
  uint8_t relayWhy[NUM_RELAYS] = {RW_OFF, RW_OFF};
  float demandW = 0;             // potencia total pedida a las salidas moduladas
  CtrlState state = CtrlState::NoData;
};

class Controller {
 public:
  ControlParams p;
  ChannelParams ch[NUM_CH];
  RelayParams rl[NUM_RELAYS];
  bool enabled = true;
  bool overTemp = false;         // lo activa el sensor de temperatura opcional

  // Llamar en cada lectura nueva (o cada ciclo; si no hay dato nuevo pasar valid=false)
  ControlOutput update(const Measurement& m, uint32_t nowMs);

  // Modo manual de pruebas: fuerza una salida durante un tiempo
  void setManual(int channel, float duty, uint32_t durationMs, uint32_t nowMs);
  void cancelManual() { manualUntil_ = 0; }

  // Hora local (minuto del día, 0..1439). Sin hora no hay franjas ni horas mínimas.
  void setClock(bool valid, int minuteOfDay);
  // Horas que lleva encendido el relé en su día actual
  float relayHours(int i) const { return relayOnMsDay_[i] / 3600000.0f; }
  // Tras un reinicio: recupera el tiempo encendido guardado hace minutesAgo minutos, si el día
  // del relé (que cambia al final de su franja de completar) sigue siendo el mismo.
  // Llamar después de setClock() con hora válida.
  void restoreRelay(int i, uint32_t onMs, uint32_t minutesAgo);
  // Espera actual antes de la siguiente prueba de encendido (0 = ninguna)
  uint32_t relayBackoffMs(int i) const { return relayBackoffMs_[i]; }

  float demandW() const { return demand_; }
  float capacityW() const;
  uint8_t probeFailures() const { return failures_; }
  void reset();

 private:
  void distribute(ControlOutput& o, const Measurement& m);
  CtrlState followExport(float imp, uint32_t now);
  void allOff(ControlOutput& o, CtrlState s, uint32_t now);
  void updateRelays(const Measurement& m, uint32_t nowMs, ControlOutput& o, bool sunOk, bool inverterAtMax);
  void relaysIdle(uint32_t nowMs, ControlOutput& o);
  void relayAccount(uint32_t nowMs);
  bool relayInWindow(int i) const;
  bool relayNeedsFill(int i) const;
  void relaySet(int i, bool on, uint8_t why, uint32_t now);

  float demand_ = 0;
  uint32_t lastValidMs_ = 0;
  bool everValid_ = false;
  uint32_t lastDownMs_ = 0;
  uint32_t lastUpMs_ = 0;
  bool downSeen_ = false;
  uint8_t failures_ = 0;
  uint8_t upStreak_ = 0;
  float cap_[NUM_CH] = {1, 1, 1};   // recorte por fase (protección por fase)

  bool relayOn_[NUM_RELAYS] = {false, false};
  uint32_t relayChangeMs_[NUM_RELAYS] = {0, 0};
  uint32_t relayCondSinceMs_[NUM_RELAYS] = {0, 0};
  bool relayCond_[NUM_RELAYS] = {false, false};
  uint8_t relayWhy_[NUM_RELAYS] = {RW_OFF, RW_OFF};
  uint32_t relayOnMsDay_[NUM_RELAYS] = {0, 0};
  uint32_t relayBackoffMs_[NUM_RELAYS] = {0, 0};
  uint32_t lastAccountMs_ = 0;
  bool accountStarted_ = false;
  bool clockValid_ = false;
  int minuteOfDay_ = 0;
  int lastMinute_ = -1;

  int manualCh_ = -1;
  float manualDuty_ = 0;
  uint32_t manualUntil_ = 0;
};
