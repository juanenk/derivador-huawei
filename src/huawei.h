// huawei.h - Lectura del inversor Huawei SUN2000 y su contador (DTSU666-H) por Modbus TCP
//
// Registros (fuente: Huawei "Solar Inverter Modbus Interface Definitions" y la librería
// huawei-solar-lib; FreeDS usa los mismos 37113 y 32064):
//   32064  I32  W   potencia de entrada FV (CC)
//   32080  I32  W   potencia activa AC del inversor
//   37113  I32  W   potencia activa en el contador  (>0 = inyectando a red, <0 = comprando)
//   37132/37134/37136 I32 W  potencia por fase A/B/C del contador trifásico
//   30075  U32  W   potencia máxima del inversor (Pmax)
//
// A través de un SmartLogger3000 (ver docs/smartlogger-registros.md) el inversor y el
// contador son equipos distintos, cada uno con su unit ID (su dirección RS485):
//   inversor  32290 I32 W potencia activa AC, 32294 I32 W potencia de entrada FV
//   contador  32278 I32 W potencia activa total (>0 = comprando: signo contrario al 37113)
#pragma once
#include <Arduino.h>
#include <WiFiClient.h>
#include "controller.h"

enum class HuaweiSource : uint8_t { Inverter = 0, SmartLogger = 1 };

struct HuaweiData {
  bool ok = false;
  int32_t meterW = 0;           // contador con el signo de Huawei/37113: >0 = inyectando
  int32_t phaseW[3] = {0, 0, 0};
  bool phasesOk = false;
  int32_t pvInputW = 0;
  int32_t activeW = 0;
  uint32_t pMaxW = 0;
  uint32_t okCount = 0, errCount = 0;
  uint32_t lastOkMs = 0;
  char lastError[64] = "";
};

class HuaweiReader {
 public:
  // unitId: inversor (SDongle) o inversor dentro del SmartLogger. meterUnitId: solo SmartLogger
  void configure(const char* host, uint16_t port, uint8_t unitId, uint16_t gapMs, bool readPhases,
                 HuaweiSource source = HuaweiSource::Inverter, uint8_t meterUnitId = 11);
  // Hace una lectura completa. Devuelve true si los registros imprescindibles se leyeron bien.
  bool poll(HuaweiData& d);
  // Convierte a la convención del controlador (importación positiva)
  static Measurement toMeasurement(const HuaweiData& d, bool invertSign);
  void disconnect();

 private:
  bool ensureConnected(HuaweiData& d);
  bool readRegs(uint8_t unit, uint16_t addr, uint16_t count, uint16_t* out, HuaweiData& d);
  bool pollInverter(HuaweiData& d);
  bool pollSmartLogger(HuaweiData& d);
  void fail(HuaweiData& d, const char* msg);

  WiFiClient client_;
  char host_[64] = "";
  uint16_t port_ = 502;
  uint8_t unit_ = 1;
  uint8_t meterUnit_ = 11;
  HuaweiSource source_ = HuaweiSource::Inverter;
  uint16_t gapMs_ = 50;
  bool readPhases_ = true;
  bool phasesSupported_ = true;
  uint16_t tid_ = 1;
  uint32_t connectedAtMs_ = 0;
  uint32_t nextConnectMs_ = 0;
};
