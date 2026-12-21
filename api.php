<?php
// api.php - Recepción de datos de KoerSolar y API del panel
//   POST api.php                  (KoerSolar, cabecera X-Token) -> guarda el estado y devuelve órdenes
//   GET  api.php?a=status         (panel) estado actual
//   GET  api.php?a=day&d=Y-m-d    (panel) curva del día, medias por minuto
//   GET  api.php?a=energy&p=month&d=Y-m  /  p=year&d=Y   (panel) energía por día o por mes
//   POST api.php?a=command        (panel) {"enabled":true|false}
//   POST api.php?a=token          (panel) nueva clave del equipo
//   POST api.php?a=password       (panel) cambiar la contraseña
//   POST api.php?a=price          (panel) {"price":0.15} precio del kWh para calcular el ahorro
declare(strict_types=1);
require __DIR__ . '/lib.php';

$s = settings();
if (!$s) json_out(['ok' => false, 'error' => 'Sin instalar'], 503);

$action = $_GET['a'] ?? '';
$method = $_SERVER['REQUEST_METHOD'] ?? 'GET';

if ($action === '' && $method === 'POST') ingest($s);

if (!logged_in()) json_out(['ok' => false, 'error' => 'Sin sesión'], 401);
session_write_close();   // no bloquear peticiones simultáneas del panel

switch ($action) {
    case 'status': status(); break;
    case 'day': day((string)($_GET['d'] ?? date('Y-m-d'))); break;
    case 'energy': energy((string)($_GET['p'] ?? 'month'), (string)($_GET['d'] ?? date('Y-m'))); break;
    case 'command': if ($method === 'POST') { check_csrf(); command(); } break;
    case 'token': if ($method === 'POST') { check_csrf(); regen_token(); } break;
    case 'password': if ($method === 'POST') { check_csrf(); change_password(); } break;
    case 'price': if ($method === 'POST') { check_csrf(); set_price(); } break;
}
json_out(['ok' => false, 'error' => 'Petición no válida'], 400);

// ================================================================ KoerSolar -> web
function ingest(array $s): never {
    $tok = (string)($_SERVER['HTTP_X_TOKEN'] ?? '');
    if ($tok === '' || !hash_equals($s['token_hash'], hash('sha256', $tok))) {
        usleep(300000);
        json_out(['ok' => false, 'error' => 'Clave del equipo incorrecta'], 401);
    }
    $body = file_get_contents('php://input', false, null, 0, MAX_BODY + 1);
    if ($body === false || strlen($body) > MAX_BODY) json_out(['ok' => false, 'error' => 'Demasiado grande'], 413);
    $d = json_decode($body, true);
    if (!is_array($d)) json_out(['ok' => false, 'error' => 'JSON no válido'], 400);

    $now = time();
    $pdo = db();
    $pdo->beginTransaction();
    $prev = $pdo->query('SELECT ts, json FROM latest WHERE id = 1')->fetch();
    $p = $prev ? json_decode($prev['json'], true) : null;
    $dt = $prev ? $now - (int)$prev['ts'] : 0;

    // Si el tiempo encendida baja, o la placa se ha reiniciado, o es un envío que llega tarde,
    // después de otro más nuevo (a veces minutos tarde). En un reinicio, la placa arrancó después
    // del último dato recibido; en un envío atrasado, mucho antes: ese se descarta para no pisar el
    // estado más nuevo. Si lo último guardado tiene ya más de 2 min, se acepta siempre: así un
    // envío de antes de un reinicio que llegue después no deja fuera los datos buenos.
    $rebooted = false;
    if ($p && is_numeric($p['uptime'] ?? null) && is_numeric($d['uptime'] ?? null) && $d['uptime'] < $p['uptime']) {
        $bootTs = $now - $d['uptime'];
        if ($bootTs < (int)$prev['ts'] - 30 && $dt <= 120) {
            $pdo->commit();
            json_out(['ok' => true, 'cmd' => null]);
        }
        $rebooted = $p['uptime'] < 4294000;   // a los 49,7 días el contador de la placa vuelve a 0 solo
    }

    // Lo comprado fase a fase se integra con cada muestra; el resto de la energía sale de las
    // medias por minuto (rebuild_hour, más abajo)
    if ($p && $dt > 0 && $dt <= 120) {
        $phimp = 0.0; $phs = 0;
        if (!empty($p['dataOk']) && isset($p['phaseImportW']) && is_array($p['phaseImportW'])) {
            foreach ($p['phaseImportW'] as $w) $phimp += max(0.0, (float)$w);
            $phs = $dt;
        }
        $pdo->prepare('INSERT INTO hourly (ts, phimp, phsecs, secs) VALUES (?,?,?,?)
            ON CONFLICT(ts) DO UPDATE SET phimp = phimp + excluded.phimp, phsecs = phsecs + excluded.phsecs, secs = secs + excluded.secs')
            ->execute([hour_start((int)$prev['ts']), $phimp * $dt / 3600, $phs, $dt]);
    }
    if ($prev && $dt > 120) {
        add_event('KoerSolar vuelve a conectar tras ' . human_secs($dt) . ' sin datos', $now);
    } elseif (!$prev) {
        add_event('Primera conexión de KoerSolar', $now);
    }

    if ($rebooted) {
        $why = is_string($d['bootWhy'] ?? null) ? trim(substr($d['bootWhy'], 0, 60)) : '';
        add_event('KoerSolar se ha reiniciado' . ($why !== '' ? ': ' . $why : ''), $now);
    }

    // Medias por minuto
    if (!empty($d['dataOk'])) {
        $ph = (isset($d['phaseImportW']) && is_array($d['phaseImportW']) && count($d['phaseImportW']) === 3)
            ? array_map('floatval', $d['phaseImportW']) : null;
        $pdo->prepare('INSERT INTO minute (ts, n, grid, inv, div, pv, nph, ph1, ph2, ph3) VALUES (?,1,?,?,?,?,?,?,?,?)
            ON CONFLICT(ts) DO UPDATE SET n = n + 1, grid = grid + excluded.grid, inv = inv + excluded.inv,
            div = div + excluded.div, pv = pv + excluded.pv, nph = nph + excluded.nph,
            ph1 = ph1 + excluded.ph1, ph2 = ph2 + excluded.ph2, ph3 = ph3 + excluded.ph3')
            ->execute([$now - $now % 60, (float)($d['gridImportW'] ?? 0), (float)($d['inverterW'] ?? 0),
                (float)($d['divertedW'] ?? 0), (float)($d['pvInputW'] ?? 0), $ph ? 1 : 0,
                $ph[0] ?? 0, $ph[1] ?? 0, $ph[2] ?? 0]);
    }
    [$saved, $filled] = save_backlog($pdo, $d['backlog'] ?? null, $now);
    if ($filled >= 2) add_event("KoerSolar ha recuperado $filled minutos que no se habían podido enviar", $now);
    $h = hour_start($now);
    if ($prev && hour_start((int)$prev['ts']) !== $h) rebuild_hour($pdo, hour_start((int)$prev['ts']), $now);
    rebuild_hour($pdo, $h, $now);

    // Cambios del control automático hechos en la propia placa o en la web local
    if ($p && isset($p['enabled'], $d['enabled']) && (bool)$p['enabled'] !== (bool)$d['enabled']) {
        add_event('Control automático ' . ($d['enabled'] ? 'activado' : 'desactivado'), $now);
    }

    // Órdenes confirmadas
    $ack = (int)($d['ack'] ?? 0);
    if ($ack > 0) {
        $pdo->prepare('UPDATE cmd SET acked = 1, ack_ts = ? WHERE id <= ? AND acked = 0')->execute([$now, $ack]);
    }

    $pdo->prepare('INSERT INTO latest (id, ts, json) VALUES (1, ?, ?) ON CONFLICT(id) DO UPDATE SET ts = excluded.ts, json = excluded.json')
        ->execute([$now, $body]);

    $cmd = $pdo->prepare('SELECT id, enabled FROM cmd WHERE acked = 0 AND ts > ? ORDER BY id DESC LIMIT 1');
    $cmd->execute([$now - CMD_TTL_S]);
    $c = $cmd->fetch();
    $pdo->commit();

    if ($now % 3600 < 15) prune($pdo, $now);

    json_out(['ok' => true, 'cmd' => $c ? ['id' => (int)$c['id'], 'enabled' => (bool)$c['enabled']] : null]
        + ($saved !== null ? ['saved' => $saved] : []));
}

function prune(PDO $pdo, int $now): void {
    $pdo->prepare('DELETE FROM minute WHERE ts < ?')->execute([$now - MINUTE_KEEP_DAYS * 86400]);
    $pdo->prepare('DELETE FROM events WHERE ts < ?')->execute([$now - 365 * 86400]);
    $pdo->prepare('DELETE FROM cmd WHERE ts < ?')->execute([$now - 90 * 86400]);
}

function human_secs(int $s): string {
    if ($s < 120) return $s . ' s';
    if ($s < 7200) return round($s / 60) . ' min';
    if ($s < 172800) return round($s / 3600, 1) . ' h';
    return round($s / 86400, 1) . ' días';
}

// ================================================================ panel
function sum_energy(int $from, int $to): array {
    $q = db()->prepare('SELECT COALESCE(SUM(imp),0) imp, COALESCE(SUM(exp),0) exp, COALESCE(SUM(div),0) div,
        COALESCE(SUM(inv),0) inv, COALESCE(SUM(phimp),0) phimp, COALESCE(SUM(phsecs),0) phsecs, COALESCE(SUM(secs),0) secs
        FROM hourly WHERE ts >= ? AND ts < ?');
    $q->execute([$from, $to]);
    $r = $q->fetch();
    $kwh = fn(string $k) => round((float)$r[$k] / 1000, 5);
    return ['imp' => $kwh('imp'), 'exp' => $kwh('exp'), 'div' => $kwh('div'), 'inv' => $kwh('inv'),
        'phimp' => $kwh('phimp'), 'phHours' => round((float)$r['phsecs'] / 3600, 2), 'hours' => round((float)$r['secs'] / 3600, 2)];
}

function status(): never {
    $pdo = db();
    $row = $pdo->query('SELECT ts, json FROM latest WHERE id = 1')->fetch();
    $now = time();
    $today = (int)strtotime('today');
    $e = sum_energy($today, $today + 86400);
    $month = sum_energy((int)strtotime(date('Y-m-01 00:00:00')), $today + 86400);
    $cmd = $pdo->prepare('SELECT id, enabled, ts FROM cmd WHERE acked = 0 AND ts > ? ORDER BY id DESC LIMIT 1');
    $cmd->execute([$now - CMD_TTL_S]);
    $pending = $cmd->fetch() ?: null;
    $events = $pdo->query('SELECT ts, text FROM events ORDER BY id DESC LIMIT 15')->fetchAll();
    json_out([
        'ok' => true,
        'now' => $now,
        'ts' => $row ? (int)$row['ts'] : null,
        'online' => $row && $now - (int)$row['ts'] <= ONLINE_S,
        'ageS' => $row ? $now - (int)$row['ts'] : null,
        'd' => $row ? json_decode($row['json'], true) : null,
        'today' => ['imp' => $e['imp'], 'exp' => $e['exp'], 'div' => $e['div'], 'inv' => $e['inv']],
        'month' => ['div' => $month['div']],
        'price' => (float)(settings()['price'] ?? 0),
        'pending' => $pending ? ['id' => (int)$pending['id'], 'enabled' => (bool)$pending['enabled']] : null,
        'events' => $events,
    ]);
}

function day(string $d): never {
    if (!preg_match('/^\d{4}-\d{2}-\d{2}$/', $d)) json_out(['ok' => false], 400);
    $from = (int)strtotime($d . ' 00:00:00');
    $to = (int)strtotime($d . ' 00:00:00 +1 day');
    $q = db()->prepare('SELECT ts, n, grid, inv, div, pv, nph, ph1, ph2, ph3 FROM minute WHERE ts >= ? AND ts < ? ORDER BY ts');
    $q->execute([$from, $to]);
    $pts = [];
    foreach ($q as $r) {
        $n = max(1, (int)$r['n']);
        $nph = (int)$r['nph'];
        $pts[] = [(int)$r['ts'] - $from, round($r['grid'] / $n), round($r['inv'] / $n), round($r['div'] / $n), round($r['pv'] / $n),
            $nph ? [round($r['ph1'] / $nph), round($r['ph2'] / $nph), round($r['ph3'] / $nph)] : null];
    }
    json_out(['ok' => true, 'date' => $d, 'secs' => $to - $from, 'points' => $pts, 'total' => sum_energy($from, $to)]);
}

function energy(string $p, string $d): never {
    $rows = [];
    if ($p === 'month' && preg_match('/^\d{4}-\d{2}$/', $d)) {
        $start = (int)strtotime($d . '-01 00:00:00');
        $n = (int)date('t', $start);
        for ($i = 0; $i < $n; $i++) {
            $a = (int)strtotime("+$i day", $start);
            $rows[] = ['label' => (string)($i + 1)] + sum_energy($a, (int)strtotime('+1 day', $a));
        }
        $total = sum_energy($start, (int)strtotime('+1 month', $start));
    } elseif ($p === 'year' && preg_match('/^\d{4}$/', $d)) {
        $start = (int)strtotime($d . '-01-01 00:00:00');
        $names = ['ene', 'feb', 'mar', 'abr', 'may', 'jun', 'jul', 'ago', 'sep', 'oct', 'nov', 'dic'];
        for ($i = 0; $i < 12; $i++) {
            $a = (int)strtotime("+$i month", $start);
            $rows[] = ['label' => $names[$i]] + sum_energy($a, (int)strtotime('+1 month', $a));
        }
        $total = sum_energy($start, (int)strtotime('+1 year', $start));
    } else {
        json_out(['ok' => false], 400);
    }
    json_out(['ok' => true, 'rows' => $rows, 'total' => $total]);
}

function command(): never {
    $in = json_decode((string)file_get_contents('php://input'), true);
    if (!is_array($in) || !is_bool($in['enabled'] ?? null)) json_out(['ok' => false, 'error' => 'Orden no válida'], 400);
    $pdo = db();
    $pdo->prepare('UPDATE cmd SET acked = 2 WHERE acked = 0')->execute();   // anula órdenes anteriores sin recoger
    $pdo->prepare('INSERT INTO cmd (ts, enabled) VALUES (?, ?)')->execute([time(), $in['enabled'] ? 1 : 0]);
    add_event('Orden desde la web: ' . ($in['enabled'] ? 'activar' : 'desactivar') . ' el control');
    json_out(['ok' => true]);
}

function regen_token(): never {
    $s = settings();
    $t = new_token();
    $s['token_hash'] = hash('sha256', $t);
    save_settings($s);
    add_event('Clave del equipo cambiada: hay que ponerla en KoerSolar');
    json_out(['ok' => true, 'token' => $t]);
}

function change_password(): never {
    $in = json_decode((string)file_get_contents('php://input'), true);
    $old = (string)($in['old'] ?? '');
    $new = (string)($in['new'] ?? '');
    $s = settings();
    if (!password_verify($old, $s['password_hash'])) { usleep(800000); json_out(['ok' => false, 'error' => 'La contraseña actual no es correcta'], 400); }
    if (strlen($new) < 10) json_out(['ok' => false, 'error' => 'La nueva contraseña debe tener al menos 10 caracteres'], 400);
    $s['password_hash'] = password_hash($new, PASSWORD_DEFAULT);
    save_settings($s);
    json_out(['ok' => true]);
}

function set_price(): never {
    $in = json_decode((string)file_get_contents('php://input'), true);
    $p = $in['price'] ?? null;
    if (!is_numeric($p) || (float)$p < 0 || (float)$p > 2) json_out(['ok' => false, 'error' => 'Pon un precio entre 0 y 2 €/kWh'], 400);
    $s = settings();
    $s['price'] = round((float)$p, 4);
    save_settings($s);
    json_out(['ok' => true, 'price' => $s['price']]);
}
