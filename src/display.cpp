// display.cpp - Páginas de la pantalla OLED
#include "display.h"
#include <U8g2lib.h>
#include <Wire.h>
#include <qrcode.h>

namespace display {

static U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, PIN_OLED_RST, PIN_OLED_SCL, PIN_OLED_SDA);

static const uint32_t FRAME_MS = 250;
static const uint32_t SLEEP_MS = 5UL * 60UL * 1000UL;   // salvapantallas: las OLED se marcan
static const uint32_t MANUAL_PAGE_MS = 60000;           // tras pulsar, no cambiar de página solo
enum Page : uint8_t { PMain, PInfo, POutputs, NPAGES };
static const uint32_t PAGE_MS[NPAGES] = {8000, 4000, 4000};

static uint8_t page_ = PMain;
static uint32_t pageSince_ = 0, lastFrame_ = 0, lastActivity_ = 0, manualUntil_ = 0;
static bool asleep_ = false, ready_ = false;
static char msg1_[24] = "", msg2_[24] = "";
static uint32_t msgUntil_ = 0;

// ------------------------------------------------------------------ iconos (11x11)
static void iconSun(int x, int y, bool filled) {
  int cx = x + 5, cy = y + 5;
  if (filled) oled.drawDisc(cx, cy, 2); else oled.drawCircle(cx, cy, 2);
  const int8_t d[8][2] = {{0, -5}, {0, 5}, {-5, 0}, {5, 0}, {-4, -4}, {4, 4}, {-4, 4}, {4, -4}};
  for (auto& k : d) oled.drawLine(cx + k[0] * 4 / 5, cy + k[1] * 4 / 5, cx + k[0], cy + k[1]);
}
static void iconPause(int x, int y) { oled.drawBox(x + 2, y + 1, 3, 9); oled.drawBox(x + 6, y + 1, 3, 9); }
static void iconCloud(int x, int y) {
  oled.drawDisc(x + 3, y + 7, 2); oled.drawDisc(x + 6, y + 5, 3); oled.drawDisc(x + 8, y + 7, 2);
  oled.drawBox(x + 3, y + 7, 6, 3);
}
static void iconWarn(int x, int y) {
  oled.drawTriangle(x + 5, y, x, y + 10, x + 10, y + 10);
  oled.setDrawColor(0); oled.drawBox(x + 5, y + 3, 1, 4); oled.drawPixel(x + 5, y + 8); oled.setDrawColor(1);
}
static void iconWifi(int x, int y, bool ok, int rssi) {
  int bars = !ok ? 0 : rssi > -60 ? 4 : rssi > -70 ? 3 : rssi > -80 ? 2 : 1;
  for (int i = 0; i < 4; i++) {
    int h = 3 + i * 2;
    if (i < bars) oled.drawBox(x + i * 3, y + 10 - h, 2, h);
    else oled.drawPixel(x + i * 3, y + 10);
  }
  if (!ok) { oled.drawLine(x, y, x + 9, y + 9); oled.drawLine(x + 9, y, x, y + 9); }
}
// Enlace con el inversor/SmartLogger: dos cajas unidas, o tachadas si no hay datos
static void iconLink(int x, int y, bool ok) {
  oled.drawFrame(x, y + 3, 4, 5); oled.drawFrame(x + 7, y + 3, 4, 5);
  if (ok) oled.drawLine(x + 4, y + 5, x + 6, y + 5);
  else { oled.drawLine(x + 3, y, x + 7, y + 10); }
}
// Logo KoerSolar: sol con un rayo dentro
static void logo(int cx, int cy, int r) {
  oled.drawCircle(cx, cy, r);
  for (int i = 0; i < 12; i++) {
    float a = i * 3.14159f / 6;
    oled.drawLine(cx + cosf(a) * (r + 3), cy + sinf(a) * (r + 3), cx + cosf(a) * (r + 7), cy + sinf(a) * (r + 7));
  }
  int s = r / 2;
  oled.drawTriangle(cx + s / 2, cy - r + 3, cx - s, cy + 1, cx, cy + 1);
  oled.drawTriangle(cx, cy - 1, cx + s, cy - 1, cx - s / 2, cy + r - 3);
}

// ------------------------------------------------------------------ utilidades
static const char* stateText(CtrlState s) {
  switch (s) {
    case CtrlState::Disabled:  return "DESACTIVADO";
    case CtrlState::NoData:    return "SIN DATOS";
    case CtrlState::NoSun:     return "SIN SOL";
    case CtrlState::Manual:    return "MANUAL";
    case CtrlState::Rising:    return "SUBIENDO";
    case CtrlState::Holding:   return "ESPERA";
    case CtrlState::Stable:    return "ESTABLE";
    case CtrlState::Falling:   return "BAJANDO";
    case CtrlState::Saturated: return "SATURADO";
    case CtrlState::OverTemp:  return "TEMP. ALTA";
  }
  return "?";
}
static void fmtW(char* b, size_t n, float w, bool sign) {
  if (fabsf(w) >= 10000) snprintf(b, n, sign ? "%+.1f kW" : "%.1f kW", w / 1000);
  else snprintf(b, n, sign ? "%+.0f W" : "%.0f W", w);
}
static void right(const char* s, int y) { oled.drawUTF8(127 - oled.getUTF8Width(s), y, s); }
static void fmtDur(char* b, size_t n, uint32_t ms) {
  uint32_t s = ms / 1000;
  if (s < 3600) snprintf(b, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  else snprintf(b, n, "%uh%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60));
}

static void header(const View& v) {
  CtrlState s = v.st.out.state;
  bool diverting = v.st.divertedW > 0;
  if (s == CtrlState::Disabled || s == CtrlState::Manual) iconPause(0, 0);
  else if (s == CtrlState::NoData || s == CtrlState::OverTemp) iconWarn(0, 0);
  else if (s == CtrlState::NoSun) iconCloud(0, 0);
  else iconSun(0, 0, diverting);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawUTF8(14, 9, stateText(s));
  iconWifi(103, 0, v.wifiOk, v.rssi);
  iconLink(116, 0, v.st.hw.ok);
  oled.drawHLine(0, 12, 128);
}

// ------------------------------------------------------------------ páginas
static void pageMain(const View& v) {
  char b[24];
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawUTF8(0, 25, "Red");
  oled.drawUTF8(0, 38, "FV");
  oled.drawUTF8(0, 51, "Deriva");
  oled.setFont(u8g2_font_7x13B_tf);
  if (v.st.hw.ok) {
    fmtW(b, sizeof b, v.st.gridImportW, true); right(b, 26);
    fmtW(b, sizeof b, v.st.hw.pvInputW, false); right(b, 39);
  } else { right("--", 26); right("--", 39); }
  fmtW(b, sizeof b, v.st.divertedW, false); right(b, 52);
  // Barra: carga de las resistencias respecto a su capacidad
  float cap = v.st.capacityW > 0 ? v.st.capacityW : 1;
  int w = (int)(126 * fminf(1, fmaxf(0, v.st.divertedW / cap)));
  oled.drawFrame(0, 56, 128, 8);
  oled.drawBox(1, 57, w, 6);
}

static void pageInfo(const View& v) {
  char b[48], d[12];
  oled.setFont(u8g2_font_6x10_tf);
  if (v.wifiOk) {
    snprintf(b, sizeof b, "IP %s", v.ip); oled.drawUTF8(0, 24, b);
    snprintf(b, sizeof b, "%s.local", v.host); oled.drawUTF8(0, 35, b);
  } else {
    fmtDur(d, sizeof d, v.wifiLostMs);
    snprintf(b, sizeof b, "Sin WiFi %s", d); oled.drawUTF8(0, 24, b);
    oled.drawUTF8(0, 35, "Reintentando...");
  }
  snprintf(b, sizeof b, "Hoy %.2f kWh", v.st.kWhToday); oled.drawUTF8(0, 46, b);
  fmtDur(d, sizeof d, millis());
  snprintf(b, sizeof b, "v%s  %s", FW_VERSION, d); oled.drawUTF8(0, 57, b);
  if (v.wifiOk) { snprintf(b, sizeof b, "%d dBm", v.rssi); right(b, 57); }
}

static void pageOutputs(const View& v) {
  char b[24];
  oled.setFont(u8g2_font_6x10_tf);
  for (int k = 0; k < NUM_CH; k++) {
    int y = 15 + k * 11;
    snprintf(b, sizeof b, "L%d", k + 1); oled.drawUTF8(0, y + 8, b);
    float d = v.st.out.duty[k];
    oled.drawFrame(16, y, 80, 9);
    oled.drawBox(17, y + 1, (int)(78 * d), 7);
    snprintf(b, sizeof b, "%3.0f%%", d * 100); right(b, y + 8);
  }
  // Relés: off, SOL (excedente), MIN (completando horas mínimas), MAN (prueba manual)
  static const char* const RW[] = {"off", "SOL", "MIN", "MAN"};
  auto rws = [&](int i) { uint8_t w = v.st.out.relayWhy[i]; return v.st.out.relay[i] ? (w <= 3 && w ? RW[w] : "ON") : "off"; };
  snprintf(b, sizeof b, "R1 %s  R2 %s", rws(0), rws(1));
  oled.drawUTF8(0, 61, b);
  if (v.tempEnabled) {
    if (isnan(v.st.tempC)) right("T --", 61);
    else { snprintf(b, sizeof b, "%.0f\xC2\xB0" "C", v.st.tempC); right(b, 61); }
  }
}

// Red de configuración: QR para unirse desde el móvil, más nombre y clave
static void pageAp(const View& v) {
  char txt[96];
  snprintf(txt, sizeof txt, "WIFI:T:WPA;S:%s;P:%s;;", v.apName, v.apPass);
  QRCode qr;
  uint8_t buf[qrcode_getBufferSize(3)];
  if (qrcode_initText(&qr, buf, 3, ECC_LOW, txt) == 0) {
    int s = qr.size * 2 <= 64 ? 2 : 1, off = (64 - qr.size * s) / 2;
    oled.drawBox(0, 0, 64, 64);
    oled.setDrawColor(0);
    for (int y = 0; y < qr.size; y++)
      for (int x = 0; x < qr.size; x++)
        if (qrcode_getModule(&qr, x, y)) oled.drawBox(off + x * s, off + y * s, s, s);
    oled.setDrawColor(1);
  }
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawUTF8(68, 8, "Configurar:");
  oled.drawUTF8(68, 20, "WiFi");
  oled.drawUTF8(68, 29, v.apName + 0);
  oled.drawUTF8(68, 41, "Clave");
  oled.drawUTF8(68, 50, v.apPass);
  oled.drawUTF8(68, 62, "192.168.4.1");
}

static void overlay(const char* l1, const char* l2) {
  oled.setDrawColor(0); oled.drawBox(6, 18, 116, 34); oled.setDrawColor(1);
  oled.drawFrame(6, 18, 116, 34);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawUTF8(64 - oled.getUTF8Width(l1) / 2, 32, l1);
  oled.drawUTF8(64 - oled.getUTF8Width(l2) / 2, 45, l2);
}

// ------------------------------------------------------------------ API
void begin() {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);
  delay(20);
  oled.setBusClock(400000);
  ready_ = oled.begin();
  oled.enableUTF8Print();
  lastActivity_ = millis();
}

void splash(const char* line) {
  if (!ready_) return;
  oled.clearBuffer();
  logo(18, 24, 9);
  oled.setFont(u8g2_font_helvB12_tf);
  oled.drawUTF8(40, 24, PRODUCT_NAME);
  oled.setFont(u8g2_font_5x8_tf);
  char b[24];
  snprintf(b, sizeof b, "v%s", FW_VERSION);
  oled.drawUTF8(40, 35, b);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawUTF8(64 - oled.getUTF8Width(line) / 2, 58, line);
  oled.sendBuffer();
}

void wake(uint32_t now) {
  lastActivity_ = now;
  if (asleep_) { oled.setPowerSave(0); asleep_ = false; }
}

void nextPage(uint32_t now) {
  bool wasAsleep = asleep_;
  wake(now);
  if (wasAsleep) return;          // la primera pulsación solo enciende
  page_ = (page_ + 1) % NPAGES;
  pageSince_ = now;
  manualUntil_ = now + MANUAL_PAGE_MS;
}

void message(const char* l1, const char* l2, uint32_t now, uint32_t ms) {
  strlcpy(msg1_, l1, sizeof msg1_);
  strlcpy(msg2_, l2, sizeof msg2_);
  msgUntil_ = now + ms;
  wake(now);
}

void loop(const View& v, uint32_t now) {
  if (!ready_ || now - lastFrame_ < FRAME_MS) return;
  lastFrame_ = now;

  bool alert = v.ap || !v.wifiOk || v.st.overTemp || (v.enabled && !v.st.hw.ok) || v.buttonHeldMs > 0;
  if (alert) wake(now);
  if (!asleep_ && now - lastActivity_ > SLEEP_MS) { oled.setPowerSave(1); asleep_ = true; }
  // Con la pantalla apagada se sigue dibujando en memoria (sin enviarla): la web y la
  // web remota muestran siempre la imagen aunque la OLED esté en reposo.

  if ((int32_t)(now - manualUntil_) > 0 && now - pageSince_ > PAGE_MS[page_]) {
    page_ = (page_ + 1) % NPAGES;
    pageSince_ = now;
  }

  oled.clearBuffer();
  if (v.ap && !v.wifiOk) {
    pageAp(v);
  } else {
    header(v);
    if (page_ == PMain) pageMain(v);
    else if (page_ == PInfo) pageInfo(v);
    else pageOutputs(v);
  }

  char a[32], b[32];
  if ((int32_t)(msgUntil_ - now) > 0) {
    overlay(msg1_, msg2_);
  } else if (v.buttonHeldMs >= 1000) {
    if (v.buttonHeldMs < 3000) {
      snprintf(a, sizeof a, "Suelta en %u s:", (unsigned)((3000 - v.buttonHeldMs) / 1000 + 1));
      snprintf(b, sizeof b, v.enabled ? "desactivar" : "activar");
    } else {
      snprintf(a, sizeof a, v.enabled ? "Suelta: desactivar" : "Suelta: activar");
      snprintf(b, sizeof b, "Borrar todo en %u s", (unsigned)((10000 - v.buttonHeldMs) / 1000 + 1));
    }
    overlay(a, b);
  }
  if (!asleep_) oled.sendBuffer();
}

size_t screenPbm(uint8_t* out) {
  if (!ready_) return 0;
  memcpy(out, "P4\n128 64\n", 11);
  uint8_t* p = out + 11;
  const uint8_t* buf = oled.getBufferPtr();   // 8 páginas de 128 columnas, 1 byte = 8 píxeles en vertical
  for (int y = 0; y < 64; y++) {
    for (int xb = 0; xb < 16; xb++) {
      uint8_t v = 0;
      for (int i = 0; i < 8; i++)
        if (buf[(y / 8) * 128 + xb * 8 + i] & (1 << (y & 7))) v |= 0x80 >> i;
      *p++ = v;
    }
  }
  return SCREEN_PBM_BYTES;
}

}  // namespace display
