// modulator.cpp
#include "modulator.h"
#include <Arduino.h>
#include <esp_timer.h>
#include <driver/gpio.h>

namespace modulator {

static uint8_t pins_[NUM_CH];
static bool activeHigh_ = true;
static volatile uint16_t dutyQ_[NUM_CH] = {0, 0, 0};  // 0..1000
static uint16_t acc_[NUM_CH] = {0, 0, 0};
static esp_timer_handle_t timer_ = nullptr;

static inline void writePin(int k, bool on) {
  gpio_set_level((gpio_num_t)pins_[k], (on == activeHigh_) ? 1 : 0);
}

static void tick(void*) {
  for (int k = 0; k < NUM_CH; k++) {
    uint16_t d = dutyQ_[k];
    bool on;
    if (d == 0) { on = false; acc_[k] = 0; }
    else if (d >= 1000) { on = true; }
    else {
      acc_[k] += d;
      if (acc_[k] >= 1000) { acc_[k] -= 1000; on = true; } else on = false;
    }
    writePin(k, on);
  }
}

void begin(const uint8_t pins[NUM_CH], bool activeHigh) {
  activeHigh_ = activeHigh;
  for (int k = 0; k < NUM_CH; k++) {
    pins_[k] = pins[k];
    writePin(k, false);          // fijar el nivel "apagado" antes de pasar a salida
    pinMode(pins_[k], OUTPUT);
    writePin(k, false);
    // Desfase inicial para que las tres fases no conmuten a la vez
    acc_[k] = (uint16_t)(k * 333);
  }
  esp_timer_create_args_t args = {};
  args.callback = &tick;
  args.name = "ssr";
  esp_timer_create(&args, &timer_);
  esp_timer_start_periodic(timer_, 20000);  // 20 ms
}

void setDuty(int ch, float duty) {
  if (ch < 0 || ch >= NUM_CH) return;
  if (duty < 0) duty = 0;
  if (duty > 1) duty = 1;
  dutyQ_[ch] = (uint16_t)(duty * 1000.0f + 0.5f);
}

float getDuty(int ch) { return (ch >= 0 && ch < NUM_CH) ? dutyQ_[ch] / 1000.0f : 0; }

void allOff() {
  for (int k = 0; k < NUM_CH; k++) { dutyQ_[k] = 0; writePin(k, false); }
}

}  // namespace modulator
