# KoerSolar: derivador de excedentes para Huawei SUN2000

Dispositivo basado en ESP32 que aprovecha la producción que el antivertido de un
Huawei SUN2000 trifásico está **recortando**, y la manda a resistencias (agua
caliente, piscina…) y, opcionalmente, a cargas todo/nada (bomba de piscina, bomba de calor, luces…).

Lo inspira [FreeDS](https://github.com/pablozg/freeds) y lee los mismos registros
Huawei que FreeDS (37113 y 32064), pero el código es propio. Hay dos cambios de
fondo respecto a FreeDS:

| | FreeDS | Este derivador |
|---|---|---|
| Qué persigue | La exportación que mide el contador | La **ausencia de importación** (antivertido) |
| Salida | 1 PWM hacia un dimmer monofásico | **3 SSR, uno por fase**, más 2 relés |
| Modulación | Corte de fase (dimmer) | **Ciclos completos** con SSR de paso por cero |

---

## 1. Cómo funciona

Con el antivertido activado, el contador **nunca** marca inyección: el inversor
baja su producción hasta igualar el consumo. Un derivador clásico, que espera ver
excedente, no llega a arrancar nunca.

El control de este derivador funciona al revés:

1. Cada 3 s lee del inversor la potencia en el contador (registro 37113), la FV y la salida AC.
2. **Si la red no aporta casi nada** (importación por debajo de la consigna, 40 W por defecto),
   **sube un poco la carga**. El inversor ve más consumo y deja de recortar.
3. Mientras se siga sin importar, sube cada vez más rápido (rampa acelerada de 150 W a 1.200 W por ciclo).
4. **En cuanto aparece importación** por encima de la banda, quita de golpe el exceso.
5. Si un "sondeo" acaba en importación, espera más antes del siguiente (de 6 s a 60 s).
   Así no se pasa el día pidiendo energía a la red cuando el sol ya está todo aprovechado.
6. Si el inversor está a menos del 2 % de su potencia máxima, deja de subir: ya no hay nada recortado.

El reparto entre fases es **equilibrado** por defecto (mismo porcentaje en L1, L2 y L3),
porque el SUN2000 entrega la misma potencia por fase. Si el contador es trifásico, el
derivador lee también la potencia de cada fase. Opcionalmente puede recortar la salida
de una fase concreta si esa fase importa.

### Resultado en simulación

`test/sim_controller.cpp` simula un día entero contra un inversor con antivertido
(respuesta de 2 s, ruido de medida, consumos de la nave que entran y salen):

| Escenario | Aprovechado del margen disponible | Importación extra provocada | Exportación |
|---|---|---|---|
| Despejado, consumo fijo | ≈100 % | 0,3 % | 0 |
| Despejado, consumos variables | ≈100 % | 0,4 % | 0 |
| Nubes, cambio cada ~90 s | 89 % | 1,4 % | 0 |
| Con carga todo/nada de 1,8 kW | ≈100 % | 0,4 % | 0 |
| Corte de comunicaciones 6 min | 98,5 % (salidas a 0 en <15 s) | 0,3 % | 0 |

"Importación extra" es la energía comprada a la red por culpa de los sondeos,
expresada como porcentaje de la energía aprovechada. Por ejemplo: por cada 10 kWh
calentados se compran unos 30–40 Wh.

---

## 2. Hardware

### Lista de materiales (para 3 resistencias de hasta ~2,5 kW cada una)

| Cant. | Componente | Notas |
|---|---|---|
| 1 | Heltec WiFi Kit 32 (o MakerHawk, con pantalla OLED 0,96") | También vale una ESP32 DevKit V1 sin pantalla |
| 1 | Fuente 5 V carril DIN (Mean Well HDR-15-5 o similar) | Alimenta ESP32, SSR y relés |
| 1 | ULN2003A (o placa con ULN2003) | Excita los SSR y relés desde 5 V |
| 3 | **SSR de paso por cero** AC 25 A, control 3–32 V CC | De marca y con disipador. Recomendado: Carlo Gavazzi RGS1A23D25KKE (carril DIN, disipador integrado) o Crydom D2425 + disipador ≤1,5 K/W. **Evita clones Fotek baratos** |
| 3 | Magnetotérmico 1P+N 16 A (curva C) | Uno por resistencia |
| 1 | Diferencial 30 mA | Si el circuito no tiene ya uno |
| 0–2 | Módulo relé 5 V + contactor | Solo si usas cargas todo/nada |
| 0–1 | Sonda DS18B20 encapsulada + resistencia 4,7 kΩ | Corte por temperatura (recomendado) |
| 1 | Caja de carril DIN con ventilación | Los SSR disipan ~1 W por amperio |

**Cada SSR tiene que ser de paso por cero ("zero cross"), no de fase aleatoria.**
El firmware cuenta con ello para conmutar siempre en ciclos completos.

### Conexionado de control (baja tensión)

```
                 +5V ─────────────┬──────────────┬──────────────┐
                                  │              │              │
                              SSR1 (+)       SSR2 (+)       SSR3 (+)       Relé1/2 módulo (VCC)
                              SSR1 (−)       SSR2 (−)       SSR3 (−)
                                  │              │              │
ESP32 GPIO25 ──► ULN2003 IN1   OUT1 ┘              │              │
ESP32 GPIO26 ──► ULN2003 IN2   OUT2 ───────────────┘              │
ESP32 GPIO27 ──► ULN2003 IN3   OUT3 ──────────────────────────────┘
ESP32 GPIO32 ──► ULN2003 IN4   OUT4 ──► Relé 1 (bobina a +5 V)
ESP32 GPIO33 ──► ULN2003 IN5   OUT5 ──► Relé 2 (bobina a +5 V)
                 ULN2003 GND ── GND común (ESP32 + fuente 5 V)
                 ULN2003 COM ── +5 V (diodos de libre circulación para las bobinas)

ESP32 GPIO13 ─── DQ DS18B20 ── 4,7 kΩ a 3V3      (opcional; el GPIO4 es de la pantalla)
ESP32 5V/VIN ─── +5 V fuente     ESP32 GND ── GND
```

Con el ULN2003 la lógica es **activa a nivel alto** (opción por defecto en la configuración).

### Conexionado de potencia (230 V, una resistencia por fase)

```
 Cuadro           Magnetotérmico     SSR (paso por cero)     Termostato del termo     Resistencia
  L1 ──────────────── [C16] ──────── 1/L1 ▷ 2/T1 ─────────── [termostato + seguridad] ── R1 (2 kW) ──┐
  L2 ──────────────── [C16] ──────── 1/L1 ▷ 2/T1 ─────────── [termostato + seguridad] ── R2 (2 kW) ──┤
  L3 ──────────────── [C16] ──────── 1/L1 ▷ 2/T1 ─────────── [termostato + seguridad] ── R3 (2 kW) ──┤
  N  ───────────────────────────────────────────────────────────────────────────────────────────────┘
```

- **SSR1 en L1, SSR2 en L2 y SSR3 en L3, y en la misma correspondencia que las fases
  A/B/C del contador DTSU666-H.** Si no coinciden, la protección por fase actúa sobre
  la salida equivocada. En el procedimiento de puesta en marcha (apartado 4) se comprueba.
- Vale un termo con resistencia trifásica en estrella (3 elementos L-N), o tres termos
  monofásicos, uno por fase.
- **Los SSR suelen fallar en cortocircuito.** Deja siempre el termostato mecánico del
  termo y su termostato de seguridad (de rearme manual) en serie con la resistencia.
- Toda la parte de potencia (secciones de cable, protecciones, cuadro) debe montarla o
  revisarla un instalador autorizado (REBT). Es una nave y la instalación tiene que quedar documentada.

### Cargas todo/nada (opcional)

Las salidas de relé no excitan nada de potencia directamente: el relé de 5 V acciona la
bobina de un contactor, o la entrada de "marcha/paro" o "contacto libre de tensión" de
una bomba de calor. Respeta los tiempos mínimos de marcha y paro que pida el fabricante.

**Nunca conectes un motor, un compresor ni luces a un SSR**: los SSR modulan la potencia y
solo valen para resistencias. Todo lo demás va por un relé, que enciende o apaga del todo.

En *Configuración → Cargas todo/nada* cada relé tiene:

| Ajuste | Para qué sirve |
|---|---|
| Tipo de carga | *Bomba o motor*, *Aire acondicionado* u *Otros* (luces, cargador…). Propone los tiempos y fija protecciones mínimas: el aire acondicionado no se para ni se vuelve a arrancar antes de 3 min, y una bomba, antes de 1 min |
| Prioridad | 1 = se enciende la primera y se apaga la última |
| Consumo | Potencia aproximada de la carga |
| Red tolerada | Cuánta red se acepta con la carga encendida antes de apagarla (0 = solo excedente) |
| Usar excedente desde/hasta | Franja del día en la que puede encenderse con sol (igual = todo el día) |
| Horas mínimas al día | Si con sol no se cumplen, se completan con red en la franja *completar desde/hasta* (por defecto de 0:00 a 8:00, horario valle). Al final de esa franja empieza el día siguiente del relé |
| Tiempos | Excedente necesario para encender, importación necesaria para apagar, y mínimos encendido y apagado |

Cómo decide encender:

- **Con resistencias** que puedan absorber más que la carga: las resistencias hacen de sonda.
  Si llevan un rato absorbiendo más de lo que consume la carga, esa potencia pasa a la carga.
- **Sin resistencias** (o con menos potencia que la carga): con antivertido el excedente no se
  ve, así que **prueba**. Si la red no aporta nada y el inversor no está al máximo, enciende y
  espera a que el inversor suba. Si aparece importación, apaga en menos de un minuto (el aire
  acondicionado, al cumplir su mínimo) y la siguiente prueba espera 10, 20, 40 y luego 60 min.
  Si aguanta, la carga se queda.
- Con varias cargas, solo cambia una en cada lectura, y la importación apaga primero la de
  menor prioridad.

La pantalla muestra en cada relé `SOL` (encendido con excedente), `MIN` (completando horas
mínimas) o `MAN` (prueba manual). La web muestra además las horas que lleva hoy.

Las horas del día se conservan si KoerSolar se reinicia; con un corte de luz se pierden 5 min como mucho.

**Aire acondicionado:** cortarle la alimentación con un relé no es buena idea; muchos equipos
no vuelven a arrancar solos. Úsalo solo si tu equipo tiene entrada de marcha/paro o lo admite
el fabricante.

---

## 3. Inversor Huawei

1. Necesitas el **contador DTSU666-H** conectado al inversor. Ya lo tienes si el antivertido funciona.
2. Activa **Modbus TCP sin restricciones** ("Unrestricted") en los ajustes de comunicación
   del dongle, desde la puesta en servicio local de la app FusionSolar. El nombre exacto del
   menú cambia según la versión de la app. Si no te aparece la opción, la puede activar tu
   instalador desde FusionSolar Web.
3. Reserva una **IP fija** para el dongle en el router (reserva DHCP).
4. En el derivador: IP del dongle, puerto **502**, Unit ID **1**. Si da "Timeout", prueba Unit ID **0**.
5. **No toques la configuración del antivertido.** El derivador solo consume; quien
   garantiza que no se inyecta sigue siendo el inversor.

**Si la planta tiene un SmartLogger3000** (en lugar de SDongle), el derivador lee de él:
en *Configuración*, pon *Origen de datos* = 1, la IP del SmartLogger, el *Unit ID del
inversor* (su dirección RS485, la que aparece como `COM2-1` → 1) y el *Unit ID del
contador* (por ejemplo `COM1-11` → 11). En el SmartLogger: *Ajustes → Parám comunicación →
Modbus TCP* en "Habilitar (con límite)" con la IP del derivador entre los clientes, y modo
de dirección "Dirección com". Los registros están en
[docs/smartlogger-registros.md](docs/smartlogger-registros.md). Con SmartLogger no hay
potencia por fase del contador, así que el límite por fase no actúa.

**Si tu inversor no tiene SDongle** (algunos SUN2000-20KTL-M0 antiguos), según la
documentación de la integración `huawei_solar` hay dos alternativas:
- Conectarse al WiFi propio del inversor (`SUN2000-<nº serie>`): IP 192.168.200.1,
  puerto **6607** con firmware de diciembre de 2021 en adelante (502 en los anteriores),
  Unit ID 0 o 1. El ESP32 quedaría en esa red y no en la tuya.
- Una pasarela RS485→Modbus TCP en el puerto RS485 libre del inversor.

Antes de comprar nada, confirma qué variante tienes (pegatina lateral del inversor).

> Notas: el dongle se reinicia solo de vez en cuando si pierde el router o la nube de
> FusionSolar. El derivador lo detecta (SIN DATOS), apaga las salidas y se reconecta.
> Si en el futuro otro sistema (por ejemplo, Home Assistant) también lee el inversor, lo más
> robusto es que lo lea uno solo y lo comparta por MQTT.

---

## 4. Puesta en marcha

1. **Compilar y grabar** (con [PlatformIO](https://platformio.org/), extensión de VS Code):
   abre la carpeta del proyecto y pulsa *Upload*, o ejecuta `pio run -t upload`.
2. Sin WiFi configurado, crea la red **KoerSolar-XXXX** (clave `koersolar`) y la pantalla
   muestra un **código QR**: escanéalo con el móvil para unirte. Abre http://192.168.4.1 →
   *Configuración* → pon tu WiFi y una contraseña de administración → *Guardar* (se reinicia).
3. Entra en la IP que muestra la pantalla. En *Configuración*,
   **desactiva el control automático**, rellena los datos del inversor y guarda.
   Si usas el SmartLogger, pon una **IP fija** (el SmartLogger solo atiende a IPs concretas).
4. **De noche o con poco sol**, comprueba en *Estado* que "Red" marca **importación positiva**
   (por ejemplo, +1,2 kW). Si sale negativa, aparecerá un aviso: activa *Invertir signo del contador*.
5. Con las resistencias conectadas (y agua en el depósito), ve a *Pruebas*:
   fuerza **SSR 1 al 100 % durante 60 s** y comprueba con una pinza que consume la fase L1,
   y que en *Fases (importación)* sube la primera cifra. Repite con SSR 2 y SSR 3.
   Prueba también al 30 %: la pinza debe marcar alrededor del 30 % de la corriente nominal.
6. En *Configuración → Salidas SSR*, pon la **potencia real** de cada resistencia
   (V²/R o la medida con la pinza: V × A).
7. Un día de sol, **activa el control automático** y obsérvalo un rato. Con el sol de
   mediodía, el estado debe pasar por SUBIENDO hasta ESTABLE o SATURADO, y la red quedarse
   cerca de la consigna.
8. Si quieres, activa la sonda DS18B20 y el corte por temperatura (75 °C por defecto).
   **Si la sonda falla, el derivador corta**, para no calentar a ciegas.

### Estados

| Estado | Significado |
|---|---|
| SUBIENDO | Hay margen: está añadiendo carga |
| ESTABLE | En la consigna, o el inversor ya está al máximo |
| BAJANDO | Apareció importación: quitando carga |
| ESPERA | Esperando tras una bajada antes de volver a sondear |
| SATURADO | Todas las resistencias al 100 % y aún sobra |
| SIN SOL | FV por debajo del mínimo (300 W por defecto): todo apagado |
| SIN DATOS | Más de 15 s sin leer el inversor: todo apagado |
| SOBRETEMPERATURA | Sonda por encima del límite o desconectada: todo apagado |
| MANUAL / DESACTIVADO | Prueba manual en curso / control automático apagado |

---

## 5. Ajustes de regulación

Los valores por defecto funcionan bien en simulación. Lo que más puede necesitar ajuste:

- **Consigna de importación (40 W) y banda (80 W).** Si el antivertido de tu instalación
  deja siempre una pequeña importación de seguridad (por ejemplo, 100 W), sube la consigna
  un poco por encima de ese valor. Si no, el derivador nunca verá "hueco".
- **Antivertido que deja exportar un poco.** Algunos antivertidos se configuran para permitir
  una pequeña exportación (por ejemplo 200 W) y así no comprar a la red con las fluctuaciones.
  En ese caso pon ese valor en *Exportación que permite el antivertido* y una *Exportación
  objetivo* menor (por defecto la mitad). Entonces el derivador no sondea: ver exportación ya
  indica que sobra energía. En simulación casi no provoca importación (0–1,4 % frente a
  0,3–3,4 % sondeando) y aprovecha más con nubes, a cambio de regalar a la red unos 100 W
  mientras regula. Antes, confirma con tu instalador que esa exportación es admisible en tu
  modalidad de autoconsumo.
- **Intervalo de lectura (3 s).** No bajes de 2 s: el antivertido tarda un par de segundos
  en reaccionar y no conviene saturar el dongle.
- **Reparto secuencial (1)**: llena primero la salida 1, luego la 2 y luego la 3. Es útil si
  una resistencia tiene prioridad (por ejemplo, el termo de agua sanitaria antes que la piscina).
- **Límite por fase**: actívalo (por ejemplo, 300 W) si quieres evitar importar en una fase
  aunque el total cuadre.

---

## 6. Integración

- **Acceso remoto**: KoerSolar puede enviar su estado cada 10 s, por HTTPS, a una web
  propia en PHP (carpeta `web-remota/`, instrucciones en su `LEEME.md`). Desde ella se ve
  todo, con historial y gráficas, y se puede activar o desactivar el control. Funciona
  aunque el router no permita abrir puertos (Starlink). Si se corta la conexión, guarda la media
  de cada minuto (hasta 4 horas) y la envía al volver; con un corte de luz se pierde lo no enviado.
  La conexión se mantiene abierta entre envíos. `GET /api/status` incluye los últimos fallos (`remote.fails`).
- **API JSON**: `GET /api/status`, `GET/POST /api/config`, `POST /api/manual`,
  `POST /api/enable`, `POST /api/reboot`, `GET /api/screen`.
- **MQTT** (opcional): publica el estado en `koersolar/state` y acepta `ON`/`OFF` en
  `koersolar/set/enabled`. Incluye autodescubrimiento para Home Assistant.
- **Actualizaciones**: por WiFi desde PlatformIO (`espota`, ver `platformio.ini`) o
  subiendo el `.bin` en `http://<IP>/update`.
- **Botón PRG**: pulsación corta = siguiente página de la pantalla (o encenderla);
  mantener 3 s y soltar = activar o desactivar el control automático;
  mantener 10 s = borrar la configuración. La pantalla muestra la cuenta atrás.
- **Pantalla**: estado con icono, señal WiFi y enlace con el inversor; red, FV y potencia
  derivada; IP, energía de hoy; salidas por fase. Se apaga a los 5 min (las OLED se marcan)
  y se enciende sola si hay un aviso. La página web muestra una copia en directo (`GET /api/screen`).
- **WiFi**: si se cae, reintenta cada 30 s; a los 5 min abre además su red de configuración
  (con QR en pantalla) y la cierra al volver la WiFi; si pasa 10 min sin comunicación se
  reinicia (y después cada hora mientras siga igual). Vigila que lleguen datos de verdad, no solo
  que la WiFi diga «conectada». Si solo falla la web remota, reconecta a los 15 min y reinicia una
  vez a los 30 min, siempre con las cargas apagadas. Con una red mesh se conecta al nodo con más
  señal y, si baja de -75 dBm, busca otro mejor cada 10 min. Usa 802.11b/g, más estable que el n con
  esta mesh; si así no conecta, prueba también con n. Sin WiFi
  no hay datos, así que las salidas se apagan a los 15 s.
- **IP fija en otra red**: si el router configurado no responde (por ejemplo, al llevarlo a
  otro sitio), pasa solo a IP automática hasta que ese router conteste, sin borrar la IP fija
  guardada, y la pantalla muestra la nueva dirección. Al volver a casa recupera la IP fija.

---

## 7. Estructura del proyecto

```
platformio.ini
src/
  controller.*    Algoritmo de control (C++ puro, probado en PC)
  modbus_frame.h  Tramas Modbus TCP (probado en PC)
  huawei.*        Lectura del inversor y contador por Modbus TCP
  modulator.*     Modulación por ciclos completos de los SSR (temporizador de 20 ms)
  config.*        Configuración persistente (NVS) y pines
  web.cpp, web_page.h   Interfaz web
  mqtt.cpp        MQTT + Home Assistant
  display.*       Pantalla OLED: páginas, iconos, QR de la red de configuración
  backlog.h       Minutos no enviados a la web remota (probado en PC)
  button.h        Pulsaciones del botón PRG (probado en PC)
  remote.cpp      Envío del estado a la web remota y órdenes desde ella
  root_certs.h    Autoridades raíz para HTTPS (Let's Encrypt)
  main.cpp        Arranque, WiFi, tarea de control, seguridad
web-remota/       Web PHP + SQLite para verlo desde fuera (LEEME.md)
tools/
  scan_smartlogger.py  Explora (solo lectura) qué equipos y registros responde el SmartLogger o el dongle
test/
  sim_controller.cpp   Simulación de un día contra inversor con antivertido
  test_huawei.cpp      Prueba del lector Modbus contra mock_huawei.py
  test_config.cpp      Configuración ida y vuelta
  test_modulator.cpp   Modulación y bloqueo de salidas
  test_backlog.cpp     Minutos guardados durante un corte
  test_button.cpp      Pulsación corta, larga y reset
  leer_real.cpp        Lee un SDongle o SmartLogger real con el código del firmware
  test_web_remota.py   Prueba de la web remota con un servidor PHP local
  run_tests.ps1        Ejecuta todas las pruebas en Windows
  mock_huawei.py       Inversor Huawei simulado (pymodbus)
```

Compilar y probar en Windows (PowerShell, con Python 3.12 instalado):

```powershell
python -m venv .venv
.venv\Scripts\python.exe -m pip install -r requirements-dev.txt
.venv\Scripts\python.exe -m platformio run
powershell -ExecutionPolicy Bypass -File test\run_tests.ps1
```

Pruebas en PC (Linux/macOS):

```bash
cd test
g++ -O2 -std=c++17 -I../src sim_controller.cpp ../src/controller.cpp -o sim && ./sim
pip install pymodbus && python3 mock_huawei.py 15020 &
g++ -std=c++17 -Istubs -I../src test_huawei.cpp ../src/huawei.cpp -o th && ./th
```

---

## 8. Seguridad (resumen)

- Al arrancar, todas las salidas quedan apagadas antes de conectar a nada.
- Sin datos del inversor durante 15 s, todo se apaga.
- Watchdog: si la tarea de control se cuelga 30 s, el ESP32 se reinicia. También si la web o una
  actualización se quedan atascadas 90 s. El motivo del último arranque sale en las dos webs.
- La sonda de temperatura, si está activada y falla, también provoca el corte.
- Durante una actualización de firmware (por WiFi o desde `/update`), todo queda apagado.
- El modo manual dura como máximo 10 minutos.
- **Nada de esto sustituye al termostato mecánico ni al de seguridad del depósito.**
