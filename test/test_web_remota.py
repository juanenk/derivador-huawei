"""Prueba de la web remota (web-remota/) contra un servidor PHP local.

Uso: php -S 127.0.0.1:8088 -t <copia limpia de web-remota>   y luego   python test_web_remota.py [url]
Instala la web, simula envíos de KoerSolar y comprueba el panel, las órdenes y la seguridad.
Devuelve el código de salida 0 si todo va bien. Deja en la salida la clave del equipo creada.
"""
import http.cookiejar, json, re, sys, time, urllib.request, urllib.error, urllib.parse

BASE = (sys.argv[1] if len(sys.argv) > 1 else 'http://127.0.0.1:8088').rstrip('/')
fails = 0

def check(cond, msg):
    global fails
    print(('OK    ' if cond else 'FALLO ') + msg)
    if not cond: fails += 1

def opener():
    return urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))

def req(op, path, data=None, headers=None, method=None):
    h = dict(headers or {})
    if isinstance(data, (dict, list)) and 'json' in h.pop('_kind', 'json'):
        data = json.dumps(data).encode(); h.setdefault('Content-Type', 'application/json')
    r = urllib.request.Request(BASE + path, data=data, headers=h, method=method)
    try:
        with op.open(r, timeout=10) as resp: return resp.status, resp.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

def sample(grid, inv, div, phases=None, ack=0, enabled=True):
    d = {'fw': '1.2.0', 'uptime': 100, 'ip': '192.168.1.191', 'rssi': -60, 'state': 'ESTABLE', 'enabled': enabled,
         'dataOk': True, 'error': '', 'pvInputW': inv + 100, 'inverterW': inv, 'gridImportW': grid,
         'divertedW': div, 'capacityW': 6000, 'duty': [10, 0, 0], 'relay': [False, False], 'ack': ack,
         'screen': 'AAAA'}
    if phases: d['phaseImportW'] = phases
    return d

admin = opener()
# 1. Instalación
st, html = req(admin, '/')
check(st == 200 and 'Instalar KoerSolar remoto' in html, 'muestra la instalación')
st, html = req(admin, '/', urllib.parse.urlencode({'p1': 'corta', 'p2': 'corta'}).encode())
check('al menos 10' in html, 'rechaza una contraseña corta')
st, html = req(admin, '/', urllib.parse.urlencode({'p1': 'clave-de-prueba-1', 'p2': 'clave-de-prueba-1'}).encode())
m = re.search(r'<code class="tok">([0-9a-f]{32})</code>', html)
check(st == 200 and m is not None, 'instala y muestra la clave del equipo')
token = m.group(1) if m else ''
st, html = req(opener(), '/', urllib.parse.urlencode({'p1': 'otra-clave-123', 'p2': 'otra-clave-123'}).encode())
check('Entrar' in html and 'Instalar' not in html, 'no se puede reinstalar una vez instalada')

# 2. Envíos de KoerSolar
dev = opener()
st, body = req(dev, '/api.php', sample(0, 0, 0), {'X-Token': 'mala'})
check(st == 401, 'rechaza una clave del equipo incorrecta')
st, body = req(dev, '/api.php', sample(500, 3000, 0, [600, -50, -50]), {'X-Token': token})
check(st == 200 and json.loads(body)['ok'], 'acepta el primer envío')
time.sleep(2.2)
st, body = req(dev, '/api.php', sample(-200, 4000, 1000, [100, -150, -150]), {'X-Token': token})
check(st == 200 and json.loads(body)['cmd'] is None, 'segundo envío sin órdenes pendientes')

# 3. Panel
st, body = req(opener(), '/api.php?a=status')
check(st == 401, 'el panel exige sesión')
st, body = req(admin, '/api.php?a=status')
s = json.loads(body)
check(s['ok'] and s['online'] and s['d']['gridImportW'] == -200, 'estado actual en el panel')
t = s['today']
# 2 s comprando 500 W = 0,278 Wh; inversor 3000 W = 1,67 Wh
check(t['inv'] >= 0 and t['exp'] == 0, f'energía integrada {t}')
st, body = req(admin, '/api.php?a=day&d=' + time.strftime('%Y-%m-%d'))
dd = json.loads(body)
check(dd['ok'] and len(dd['points']) >= 1 and dd['points'][-1][5] is not None, 'curva del día con fases')
check(dd['total']['phimp'] > 0, 'mide la compra fase a fase')
st, body = req(admin, '/api.php?a=energy&p=month&d=' + time.strftime('%Y-%m'))
mm = json.loads(body)
check(mm['ok'] and len(mm['rows']) >= 28, 'energía del mes por días')
st, body = req(admin, '/api.php?a=energy&p=year&d=' + time.strftime('%Y'))
check(json.loads(body)['ok'] and len(json.loads(body)['rows']) == 12, 'energía del año por meses')

# 4. Órdenes
html = req(admin, '/')[1]
csrf = re.search(r'name="csrf" content="([0-9a-f]+)"', html).group(1)
st, body = req(admin, '/api.php?a=command', {'enabled': False})
check(st == 403, 'orden sin protección CSRF rechazada')
st, body = req(admin, '/api.php?a=command', {'enabled': False}, {'X-CSRF': csrf})
check(st == 200 and json.loads(body)['ok'], 'orden de desactivar aceptada')
s = json.loads(req(admin, '/api.php?a=status')[1])
check(s['pending'] and s['pending']['enabled'] is False, 'la orden queda pendiente')
time.sleep(1.1)
st, body = req(dev, '/api.php', sample(0, 4000, 1000), {'X-Token': token})
cmd = json.loads(body)['cmd']
check(cmd and cmd['enabled'] is False, 'KoerSolar recibe la orden')
time.sleep(1.1)
st, body = req(dev, '/api.php', sample(0, 4000, 0, ack=cmd['id'], enabled=False), {'X-Token': token})
check(json.loads(body)['cmd'] is None, 'tras confirmarla no se repite')
s = json.loads(req(admin, '/api.php?a=status')[1])
check(s['pending'] is None and any('desactivado' in e['text'] for e in s['events']), 'confirmada y anotada en sucesos')

# Reinicio de la placa
d = sample(0, 0, 0, enabled=False); d['uptime'] = 5; d['bootWhy'] = 'encendido o corte de luz'
req(dev, '/api.php', d, {'X-Token': token})
s = json.loads(req(admin, '/api.php?a=status')[1])
check(sum('reiniciado: encendido o corte de luz' in e['text'] for e in s['events']) == 1, 'anota el reinicio y su motivo')

# Un envío que llega tarde, después de otro más nuevo, no es un reinicio
for up in (1000, 960, 400, 1010):   # 400: diez minutos tarde
    d = sample(up, 0, 0, enabled=False); d['uptime'] = up
    st, body = req(dev, '/api.php', d, {'X-Token': token})
    check(json.loads(body)['ok'], f'acepta el envío con {up} s encendida')
    if up in (960, 400):
        s = json.loads(req(admin, '/api.php?a=status')[1])
        check(s['d']['uptime'] == 1000, 'un envío atrasado no pisa el más nuevo')
s = json.loads(req(admin, '/api.php?a=status')[1])
check(sum('reiniciado' in e['text'] for e in s['events']) == 1 and s['d']['uptime'] == 1010, 'un envío atrasado no cuenta como reinicio')

d = sample(1, 0, 0, enabled=False); d['uptime'] = 8; d['bootWhy'] = 'prueba'
req(dev, '/api.php', d, {'X-Token': token})
s = json.loads(req(admin, '/api.php?a=status')[1])
check(sum('reiniciado: prueba' in e['text'] for e in s['events']) == 1 and s['d']['uptime'] == 8, 'un reinicio de verdad se sigue anotando')

# Minutos sin conexión que la placa manda después
now_min = int(time.time()) // 60
d = sample(100, 0, 0, enabled=False); d['uptime'] = 20
late = [[now_min - k, 1000, 6000, 0, 6100, 600, -100, 500] for k in range(30, 10, -1)]
d['backlog'] = late + [['x', 1], [now_min - 5, 1, 'a', 0, 0], [now_min - 3000, 1, 1, 1, 1]]
r = json.loads(req(dev, '/api.php', d, {'X-Token': token})[1])
check(r['ok'] and r.get('saved') == now_min - 5, 'confirma los minutos atrasados')
def minutes():
    days = {time.strftime('%Y-%m-%d', time.localtime((now_min - k) * 60)) for k in (0, 40)}
    return sum(len(json.loads(req(admin, '/api.php?a=day&d=' + x)[1])['points']) for x in days)
n1 = minutes()
d['uptime'] = 30
r = json.loads(req(dev, '/api.php', d, {'X-Token': token})[1])
check(minutes() == n1 and n1 >= 21, f'rellena los que faltan y no los repite ({n1})')
s = json.loads(req(admin, '/api.php?a=status')[1])
check(sum('recuperado 20 minutos' in e['text'] for e in s['events']) == 1, 'anota una vez los minutos recuperados')
d.pop('backlog'); d['uptime'] = 40
check('saved' not in json.loads(req(dev, '/api.php', d, {'X-Token': token})[1]), 'sin atrasos no confirma nada')

# 5. Clave nueva
st, body = req(admin, '/api.php?a=token', {}, {'X-CSRF': csrf})
new = json.loads(body).get('token', '')
check(len(new) == 32, 'genera una clave nueva')
check(req(dev, '/api.php', sample(0, 0, 0), {'X-Token': token})[0] == 401, 'la clave antigua deja de valer')
check(req(dev, '/api.php', sample(0, 0, 0), {'X-Token': new})[0] == 200, 'la nueva funciona')

# 6. Acceso
st, html = req(opener(), '/', urllib.parse.urlencode({'p': 'mala'}).encode())
check('incorrecta' in html, 'contraseña incorrecta rechazada')
o = opener()
req(o, '/', urllib.parse.urlencode({'p': 'clave-de-prueba-1'}).encode())
check(json.loads(req(o, '/api.php?a=status')[1])['ok'], 'entra con la contraseña correcta')

print('TOKEN', new)
print('RESULTADO:', 'OK' if not fails else f'{fails} fallos')
sys.exit(1 if fails else 0)
