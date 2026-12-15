# Registros Modbus TCP del SmartLogger3000 (comprobados en la instalación)

Huawei no publica el mapa de forma abierta. Estos registros se identificaron el 2026-12-15
con `tools/scan_smartlogger.py` (solo lectura), comparando cada valor con la web del
SmartLogger en el mismo minuto. SmartLogger con Modbus TCP en "Habilitar (con límite)",
modo de dirección "Dirección com" y dirección de SmartLogger 0.

Con "Dirección com", el unit ID de cada equipo es su dirección RS485 en el SmartLogger:
el inversor en COM2 dirección 1 responde como unit 1 y el contador en COM1 dirección 11
como unit 11. El propio SmartLogger responde como unit 0.

Todos los valores son de 32 bits con la palabra alta primero (como el resto de Huawei).
Para leer un valor de 32 bits hay que pedir los 2 registros empezando en su dirección:
pedir bloques que no coinciden con el mapa devuelve la excepción Modbus 3.

## Inversor (unit = dirección RS485 del inversor, aquí 1)

| Registro | Tipo | Escala | Dato | Comprobado |
|---|---|---|---|---|
| 32290 | I32 | W | Potencia activa AC | 1454 frente a 1,455 kW |
| 32294 | I32 | W | Potencia de entrada FV (CC) | 1501 frente a 1,502 kW |
| 32277–32279 | U16 | ×0,01 V | Tensión de fase A/B/C | 238,53 V |
| 32283 | U16 | ×0,01 Hz | Frecuencia | 49,98 Hz |
| 32284 | I16 | ×0,001 | Factor de potencia | 1,000 |
| 32285 | U16 | ×0,01 % | Rendimiento | 97,01 % |
| 32286 | I16 | ×0,1 °C | Temperatura | 8,1 °C |

Los registros del inversor con SDongle (32064, 32080) **no** existen a través del
SmartLogger: devuelven la excepción 3.

## Contador DTSU666-H (unit = dirección RS485 del contador, aquí 11)

| Registro | Tipo | Escala | Dato | Comprobado |
|---|---|---|---|---|
| 32260 / 32262 / 32264 | I32 | ×0,01 V | Tensión de fase A/B/C | 237,39 V |
| 32266 / 32268 / 32270 | I32 | ×0,01 V | Tensión de línea AB/BC/CA | 410,50 V |
| 32272 / 32274 / 32276 | I32 | ×0,1 A | Corriente de fase A/B/C | 6,9 A |
| **32278** | I32 | W | **Potencia activa total, positiva = compra a la red** | 2958 frente a 2,96 kW |
| 32280 | I32 | var | Potencia reactiva | −930 frente a −0,93 kvar |
| 32282 | I32 | ×0,01 kWh | Energía activa total (neta: compra − vertido) | 109027,5 kWh |
| 32335 | I32 | W | Potencia activa fase A (+ = compra) | 92 W frente a 0,092 kW |
| 32337 | I32 | W | Potencia activa fase B | −403 W frente a −0,398 kW |
| 32339 | I32 | W | Potencia activa fase C | 395 W frente a 0,350 kW (2026-12-15) |
| 32285 | I32 | ×0,01 kvarh | Energía reactiva total | 56696,7 kvarh |

Signo: con el inversor dando 0,6 kW, el contador marcaba +5,4 kW; la nave estaba
comprando, así que **positivo = importación**. Es el signo contrario al registro 37113
de un inversor con SDongle.

No se encontró la potencia activa por fase (32320 en adelante devuelve la excepción 3).

## SmartLogger (unit 0)

| Registro | Tipo | Escala | Dato |
|---|---|---|---|
| 40525 | I32 | W | Potencia activa de la planta (coincide con la del inversor) |

El resto del bloque 40500–40569 no se ha identificado.
