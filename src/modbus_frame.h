// modbus_frame.h - Construcción y análisis de tramas Modbus TCP (C++ puro, probado en PC)
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace mbtcp {

enum class Status : uint8_t { Ok, Short, BadTid, BadProtocol, BadUnit, BadFunction, BadLength, Exception };

// Construye "Read Holding Registers" (función 0x03). Devuelve los bytes escritos (siempre 12).
inline size_t buildReadHolding(uint8_t* b, uint16_t tid, uint8_t unit, uint16_t addr, uint16_t count) {
  b[0] = tid >> 8; b[1] = tid & 0xFF;   // transaction id
  b[2] = 0; b[3] = 0;                   // protocol id
  b[4] = 0; b[5] = 6;                   // longitud restante
  b[6] = unit;
  b[7] = 0x03;
  b[8] = addr >> 8; b[9] = addr & 0xFF;
  b[10] = count >> 8; b[11] = count & 0xFF;
  return 12;
}

// Bytes totales que ocupa la respuesta según la cabecera MBAP (necesita al menos 6 bytes)
inline size_t frameLength(const uint8_t* b) { return 6 + (((size_t)b[4] << 8) | b[5]); }

// Analiza la respuesta completa. En caso de excepción Modbus deja el código en *exc.
inline Status parseReadHolding(const uint8_t* b, size_t len, uint16_t tid, uint8_t unit, uint16_t count,
                               uint16_t* out, uint8_t* exc) {
  if (len < 9) return Status::Short;
  if ((((uint16_t)b[0] << 8) | b[1]) != tid) return Status::BadTid;
  if (b[2] != 0 || b[3] != 0) return Status::BadProtocol;
  if (len < frameLength(b)) return Status::Short;
  if (b[6] != unit) return Status::BadUnit;
  if (b[7] == 0x83) { if (exc) *exc = b[8]; return Status::Exception; }
  if (b[7] != 0x03) return Status::BadFunction;
  if (b[8] != count * 2 || len < 9u + count * 2u) return Status::BadLength;
  for (uint16_t i = 0; i < count; i++) out[i] = ((uint16_t)b[9 + 2 * i] << 8) | b[10 + 2 * i];
  return Status::Ok;
}

// Huawei: los valores de 32 bits van con la palabra alta primero
inline int32_t toI32(const uint16_t* r) { return (int32_t)(((uint32_t)r[0] << 16) | r[1]); }
inline uint32_t toU32(const uint16_t* r) { return ((uint32_t)r[0] << 16) | r[1]; }
inline int16_t toI16(const uint16_t* r) { return (int16_t)r[0]; }

}  // namespace mbtcp
