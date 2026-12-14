"""Servidor Modbus TCP que imita un Huawei SUN2000 + DTSU666-H (para pruebas en PC).
Unit 1: contador trifásico.  Unit 2: sin registros por fase (excepción en 37132)."""
import sys
from pymodbus.server import StartTcpServer
from pymodbus.datastore import ModbusSparseDataBlock, ModbusServerContext
try:
    from pymodbus.datastore import ModbusDeviceContext as Ctx
except ImportError:
    from pymodbus.datastore import ModbusSlaveContext as Ctx

def i32(v):
    v &= 0xFFFFFFFF
    return [v >> 16, v & 0xFFFF]

def regs(phases=True):
    d = {}
    def put(a, words):
        for i, w in enumerate(words):
            d[a + i] = w
    put(30075, i32(22000))
    put(32064, i32(12345))
    put(32080, i32(11800))
    put(37113, i32(-250))         # comprando 250 W
    if phases:
        put(37132, i32(-100)); put(37134, i32(-80)); put(37136, i32(-70))
    return d

def block(d):
    return ModbusSparseDataBlock(dict(d))

port = int(sys.argv[1]) if len(sys.argv) > 1 else 15020
ctx = ModbusServerContext(devices={1: Ctx(hr=block(regs(True))), 2: Ctx(hr=block(regs(False)))}, single=False)
StartTcpServer(context=ctx, address=("127.0.0.1", port))
