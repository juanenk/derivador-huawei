// button.h - Pulsaciones del botón PRG (C++ puro, probado en PC)
//   corta (< 1 s)        -> Short: siguiente página / encender pantalla
//   3 s a 10 s y soltar  -> Long: activar o desactivar el control automático
//   10 s sin soltar      -> Reset: borrar la configuración (se dispara sin esperar a soltar)
#pragma once
#include <stdint.h>

class ButtonFsm {
 public:
  enum Event : uint8_t { None, Short, Long, Reset };
  static const uint32_t SHORT_MAX_MS = 1000;
  static const uint32_t LONG_MS = 3000;
  static const uint32_t RESET_MS = 10000;
  static const uint32_t DEBOUNCE_MS = 40;

  Event update(bool pressed, uint32_t now) {
    if (pressed != raw_) { raw_ = pressed; rawSince_ = now; }
    if ((uint32_t)(now - rawSince_) < DEBOUNCE_MS || raw_ == down_) {
      if (down_ && !resetFired_ && heldMs(now) >= RESET_MS) { resetFired_ = true; return Reset; }
      return None;
    }
    down_ = raw_;
    if (down_) { since_ = rawSince_; resetFired_ = false; return None; }
    uint32_t held = rawSince_ - since_;
    if (resetFired_) return None;
    if (held < SHORT_MAX_MS) return Short;
    if (held >= LONG_MS) return Long;
    return None;
  }
  bool down() const { return down_; }
  uint32_t heldMs(uint32_t now) const { return down_ ? now - since_ : 0; }

 private:
  bool raw_ = false, down_ = false, resetFired_ = false;
  uint32_t rawSince_ = 0, since_ = 0;
};
