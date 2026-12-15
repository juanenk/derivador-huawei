"""Explora por Modbus TCP qué equipos y registros responde un SmartLogger (o un SDongle).

SOLO LEE (función 0x03). No escribe nada. Sirve para encontrar, en tu instalación, el
número de equipo (unit ID) y el registro de la potencia del contador, comparando los
valores con los que muestra la web del SmartLogger en ese mismo momento.

Uso:
    .venv\\Scripts\\python.exe tools\\scan_smartlogger.py 192.168.1.45
    .venv\\Scripts\\python.exe tools\\scan_smartlogger.py 192.168.1.45 --units 0 1 11 --pausa 0.2

Guarda el resultado en tools/scan_<ip>.txt para poder revisarlo después.
"""
import argparse
import datetime
import sys
import time

from pymodbus.client import ModbusTcpClient

# Bloques candidatos (dirección inicial, número de registros, descripción).
# Son rangos que Huawei usa en inversores, SDongle y SmartLogger; aquí solo se exploran.
BLOQUES = [
    (30000, 15, "modelo (texto)"),
    (30070, 8, "inversor: modelo / Pmax"),
    (32064, 2, "inversor: potencia FV entrada"),
    (32080, 2, "inversor: potencia activa"),
    (32260, 40, "contador conectado al logger (candidato)"),
    (37100, 40, "contador conectado al inversor/dongle"),
    (40500, 70, "planta / logger (candidato)"),
]


def leer(cli, unit, addr, count):
    """Devuelve la lista de registros o un texto de error."""
    try:
        try:
            rr = cli.read_holding_registers(addr, count=count, device_id=unit)
        except TypeError:  # pymodbus < 3.10
            rr = cli.read_holding_registers(addr, count=count, slave=unit)
    except Exception as e:  # noqa: BLE001 - se informa y se sigue
        return f"error: {e.__class__.__name__}"
    if rr.isError():
        return f"excepcion Modbus {getattr(rr, 'exception_code', '?')}"
    return list(rr.registers)


def i32(hi, lo):
    v = (hi << 16) | lo
    return v - (1 << 32) if v & 0x80000000 else v


def texto(regs):
    b = b"".join(r.to_bytes(2, "big") for r in regs)
    return b.split(b"\0")[0].decode("ascii", "replace").strip()


def leer_bloque(cli, unit, addr, count, pausa):
    """Lee el bloque entero; si el equipo lo rechaza por dirección, lo lee de 2 en 2
    empezando en cada registro (los valores de 32 bits pueden empezar en par o impar)."""
    r = leer(cli, unit, addr, count)
    time.sleep(pausa)
    if not (isinstance(r, str) and r.endswith(" 2")) or count <= 2:
        return r
    regs, alguno = [0] * count, False
    for k in range(0, count - 1):
        x = leer(cli, unit, addr + k, 2)
        time.sleep(pausa)
        if isinstance(x, list):
            regs[k:k + 2] = x
            alguno = True
    return regs if alguno else r


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("host")
    ap.add_argument("--port", type=int, default=502)
    ap.add_argument("--units", type=int, nargs="*", default=[0, 1, 2, 3, 11, 12, 16, 100, 247])
    ap.add_argument("--pausa", type=float, default=0.15, help="segundos entre peticiones (no saturar el RS485)")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    salida = []

    def p(s=""):
        print(s)
        salida.append(s)

    cli = ModbusTcpClient(a.host, port=a.port, timeout=3)
    if not cli.connect():
        print(f"No conecta con {a.host}:{a.port}. ¿Modbus TCP activado y esta IP permitida?")
        return 1
    time.sleep(1.5)  # los equipos Huawei necesitan una pausa tras conectar
    p(f"Exploración de {a.host}:{a.port}  {datetime.datetime.now():%Y-%m-%d %H:%M:%S}")
    for unit in a.units:
        p(f"\n===== unit ID {unit}")
        alguno = False
        for addr, count, desc in BLOQUES:
            r = leer_bloque(cli, unit, addr, count, a.pausa)
            if isinstance(r, str):
                p(f"  {addr}..{addr + count - 1} {desc}: {r}")
                if "error" in r and not cli.connected:
                    cli.connect()
                    time.sleep(1.5)
                continue
            alguno = True
            p(f"  {addr}..{addr + count - 1} {desc}:")
            if addr == 30000:
                p(f"    texto = {texto(r)!r}")
                continue
            for k in range(0, count - 1):
                if r[k] == 0 and r[k + 1] == 0:
                    continue
                p(f"    {addr + k}: u16={r[k]:5d}  i32={i32(r[k], r[k + 1]):11d}")
        if not alguno:
            p("  (ningún bloque respondió)")
    cli.close()
    nombre = f"tools/scan_{a.host.replace('.', '_')}.txt"
    with open(nombre, "w", encoding="utf-8") as f:
        f.write("\n".join(salida) + "\n")
    print(f"\nGuardado en {nombre}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
