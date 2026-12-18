// netwatch.h - Decide cuándo reconectar la WiFi o reiniciar por falta de comunicación
//
// Sin dependencias de Arduino: se prueba en el PC (test/test_netwatch.cpp).
// Que la WiFi diga "conectada" no basta: puede no pasar ningún dato. Por eso se mira si
// hay comunicación de verdad con la red de casa (lan) y con la web remota (web).
//   Sin red de casa:  reconecta cada 2 min y reinicia a los 10 min. Si tras ese reinicio sigue
//                     igual, los siguientes son cada hora.
//   Sin web remota:   (la red de casa va bien) reconecta a los 15 min y reinicia a los 30 min,
//                     una sola vez y solo con las cargas apagadas: si lo caído es internet,
//                     reiniciar no lo arregla y la regulación no lo necesita.
#pragma once
#include <stdint.h>

struct NetWatch {
  enum Action { None, Reconnect, Reboot };
  static const uint32_t MIN = 60000;
  static const uint32_t LAN_RECONNECT_MS = 2 * MIN, LAN_REBOOT_MS = 10 * MIN, LAN_REBOOT_NEXT_MS = 60 * MIN;
  static const uint32_t WEB_RECONNECT_MS = 15 * MIN, WEB_REBOOT_MS = 30 * MIN;

  struct In {
    bool lan = false;        // hay comunicación con algo de la red de casa
    bool webUsed = false;    // envío a la web remota activado
    bool web = false;        // la web remota contesta
    bool loadsOn = false;    // hay alguna salida encendida
    bool apClient = false;   // alguien conectado a la red de configuración
  };
  // Deben sobrevivir al reinicio (memoria RTC)
  struct Persist { uint32_t lanReboots, webReboots; };

  Action step(const In& in, Persist& p, uint32_t now) {
    if (!started) { started = true; lanOkAt = webOkAt = lanTryAt = now; }
    if (in.lan) { lanOkAt = lanTryAt = now; p.lanReboots = 0; }
    if (!in.webUsed || in.web || !in.lan) { webOkAt = now; webTried = false; }
    if (in.webUsed && in.web) p.webReboots = 0;

    if (!in.lan) {
      uint32_t limit = p.lanReboots ? LAN_REBOOT_NEXT_MS : LAN_REBOOT_MS;
      if (now - lanOkAt >= limit && !in.apClient) { p.lanReboots++; return Reboot; }
      if (now - lanTryAt >= LAN_RECONNECT_MS && !in.apClient) { lanTryAt = now; return Reconnect; }
      return None;
    }
    uint32_t noWeb = now - webOkAt;
    if (in.loadsOn || in.apClient) return None;
    if (noWeb >= WEB_REBOOT_MS && p.webReboots == 0) { p.webReboots = 1; return Reboot; }
    if (noWeb >= WEB_RECONNECT_MS && !webTried) { webTried = true; return Reconnect; }
    return None;
  }

 private:
  bool started = false, webTried = false;
  uint32_t lanOkAt = 0, lanTryAt = 0, webOkAt = 0;
};

// ¿Merece la pena cambiar de nodo de la mesh? Con margen, para no ir saltando entre dos.
static inline bool worthRoaming(int currentRssi, int bestOtherRssi) {
  return currentRssi < -75 && bestOtherRssi >= currentRssi + 8;
}
