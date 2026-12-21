// backlog.h - Minutos que no se pudieron enviar a la web remota
//
// Sin dependencias de Arduino: se prueba en el PC (test/test_backlog.cpp).
// Hace la media de cada minuto. Si en ese minuto no llegó ningún envío, la guarda, y se manda
// cuando vuelve la conexión. Caben 4 horas; si se llena, se pierde lo más antiguo.
// Store va en memoria RTC: sobrevive a un reinicio, pero no a un corte de luz.
#pragma once
#include <stdint.h>
#include <string.h>

class Backlog {
 public:
  static const int CAP = 240;
  static const int NV = 7;                 // red, inversor, derivada, FV y las tres fases
  static const int16_t NO_PHASE = INT16_MIN;
  struct Rec { uint32_t min; int16_t v[NV]; };   // min = epoch / 60; potencias en unidades de 2 W
  struct Store { uint32_t magic; uint16_t head, count; Rec r[CAP]; uint32_t sum; };

  // Llamar una vez al arrancar: si lo guardado no es válido, empieza de cero
  void begin(Store* s) {
    s_ = s;
    if (s->magic != MAGIC || s->head >= CAP || s->count > CAP || s->sum != checksum()) {
      memset(s, 0, sizeof(*s));
      s->magic = MAGIC;
      s->sum = checksum();
    }
  }

  // Una lectura buena del inversor. ph = compra por fase, o nullptr
  void add(uint32_t epoch, float grid, float inv, float div, float pv, const float* ph) {
    if (epoch < 1700000000u) return;       // reloj sin poner en hora
    tick(epoch);
    if (!n_) cur_ = epoch / 60;
    float x[NV] = {grid, inv, div, pv, ph ? ph[0] : 0, ph ? ph[1] : 0, ph ? ph[2] : 0};
    for (int k = 0; k < NV; k++) acc_[k] += x[k];
    n_++;
    if (ph) nph_++;
  }

  // Cierra el minuto en curso si ya ha pasado
  void tick(uint32_t epoch) {
    if (!n_ || epoch / 60 == cur_) return;
    if (epoch / 60 > cur_ && cur_ != sent_[0] && cur_ != sent_[1]) push();
    n_ = nph_ = 0;
    memset(acc_, 0, sizeof(acc_));
  }

  // Envío aceptado. Si empezó en un minuto y acabó en otro no se sabe en cuál lo anotó la web:
  // no cuenta, y si ese minuto se manda repetido la web lo ignora
  void sent(uint32_t from, uint32_t to) {
    if (from / 60 != to / 60 || to / 60 == sent_[0]) return;
    sent_[1] = sent_[0];
    sent_[0] = to / 60;
  }

  int count() const { return s_->count; }
  const Rec& at(int i) const { return s_->r[(s_->head + i) % CAP]; }   // 0 = el más antiguo

  // La web ya tiene los minutos hasta min, incluido
  void dropUpTo(uint32_t min) {
    while (s_->count && at(0).min <= min) { s_->head = (s_->head + 1) % CAP; s_->count--; }
    s_->sum = checksum();
  }

 private:
  static const uint32_t MAGIC = 0x424B4C31;
  Store* s_ = nullptr;
  double acc_[NV] = {};
  uint32_t n_ = 0, nph_ = 0, cur_ = 0;
  uint32_t sent_[2] = {0, 0};

  static int16_t pack(double w) {
    w /= 2;
    if (w > 32767) w = 32767;
    if (w < -32767) w = -32767;
    return (int16_t)(w < 0 ? w - 0.5 : w + 0.5);
  }

  void push() {
    if (s_->count == CAP) { s_->head = (s_->head + 1) % CAP; s_->count--; }
    Rec& r = s_->r[(s_->head + s_->count) % CAP];
    r.min = cur_;
    for (int k = 0; k < 4; k++) r.v[k] = pack(acc_[k] / n_);
    for (int k = 4; k < NV; k++) r.v[k] = nph_ ? pack(acc_[k] / nph_) : NO_PHASE;
    s_->count++;
    s_->sum = checksum();
  }

  uint32_t checksum() const {
    uint32_t h = 2166136261u ^ s_->head ^ ((uint32_t)s_->count << 16);
    for (int i = 0; i < s_->count && i < CAP; i++) {
      const Rec& r = s_->r[(s_->head + i) % CAP];
      h = (h ^ r.min) * 16777619u;
      for (int k = 0; k < NV; k++) h = (h ^ (uint16_t)r.v[k]) * 16777619u;
    }
    return h;
  }
};
