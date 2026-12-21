<?php
// lib.php - Funciones comunes de la web remota de KoerSolar
declare(strict_types=1);

date_default_timezone_set('Europe/Madrid');

// Los datos van fuera de la carpeta pública si se puede (../koersolar-data): así no se pueden
// descargar aunque el servidor ignore el .htaccess, y una publicación nueva desde Git no los toca.
// Si no se puede crear esa carpeta, se usan los de ./data (protegida con .htaccess).
define('DATA_DIR', (function (): string {
    $out = dirname(__DIR__) . '/koersolar-data';
    if (is_dir($out) || (@mkdir($out, 0700) && is_dir($out))) return $out;
    return __DIR__ . '/data';
})());
const SETTINGS_FILE = DATA_DIR . '/ajustes.php';
const ONLINE_S = 40;          // sin datos más tiempo que esto = desconectado
const CMD_TTL_S = 600;        // una orden no recogida en 10 min caduca
const MAX_BODY = 32768;
const MINUTE_KEEP_DAYS = 120; // detalle por minuto; la energía por horas se guarda siempre

// ---------------------------------------------------------------- ajustes
// Se guardan como PHP: aunque el servidor ignorase el .htaccess, no se podrían leer.
function settings(): ?array {
    if (!is_file(SETTINGS_FILE)) return null;
    $s = include SETTINGS_FILE;
    return is_array($s) ? $s : null;
}

function save_settings(array $s): void {
    $php = "<?php\n// Ajustes de KoerSolar remoto. No compartir.\nreturn " . var_export($s, true) . ";\n";
    $tmp = SETTINGS_FILE . '.tmp';
    if (file_put_contents($tmp, $php, LOCK_EX) === false || !rename($tmp, SETTINGS_FILE)) {
        throw new RuntimeException('No se pueden guardar los ajustes: revisa que la carpeta data se pueda escribir');
    }
    if (function_exists('opcache_invalidate')) opcache_invalidate(SETTINGS_FILE, true);
}

function new_token(): string { return bin2hex(random_bytes(16)); }

// ---------------------------------------------------------------- base de datos
function db(): PDO {
    static $pdo = null;
    if ($pdo) return $pdo;
    $s = settings();
    if (!$s) throw new RuntimeException('Sin instalar');
    $pdo = new PDO('sqlite:' . DATA_DIR . '/' . $s['db']);
    $pdo->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
    $pdo->setAttribute(PDO::ATTR_DEFAULT_FETCH_MODE, PDO::FETCH_ASSOC);
    $pdo->exec('PRAGMA busy_timeout = 5000');
    $pdo->exec('PRAGMA journal_mode = WAL');
    $pdo->exec('CREATE TABLE IF NOT EXISTS latest (id INTEGER PRIMARY KEY CHECK (id = 1), ts INTEGER NOT NULL, json TEXT NOT NULL)');
    // Medias por minuto (W). ph* = compra por fase (+) o vertido (-)
    $pdo->exec('CREATE TABLE IF NOT EXISTS minute (ts INTEGER PRIMARY KEY, n INTEGER NOT NULL,
        grid REAL NOT NULL, inv REAL NOT NULL, div REAL NOT NULL, pv REAL NOT NULL,
        nph INTEGER NOT NULL DEFAULT 0, ph1 REAL NOT NULL DEFAULT 0, ph2 REAL NOT NULL DEFAULT 0, ph3 REAL NOT NULL DEFAULT 0)');
    // Energía por hora (Wh). phimp = lo comprado si el contador NO sumara las fases
    $pdo->exec('CREATE TABLE IF NOT EXISTS hourly (ts INTEGER PRIMARY KEY, imp REAL NOT NULL DEFAULT 0,
        exp REAL NOT NULL DEFAULT 0, div REAL NOT NULL DEFAULT 0, inv REAL NOT NULL DEFAULT 0,
        phimp REAL NOT NULL DEFAULT 0, phsecs REAL NOT NULL DEFAULT 0, secs REAL NOT NULL DEFAULT 0)');
    $pdo->exec('CREATE TABLE IF NOT EXISTS cmd (id INTEGER PRIMARY KEY AUTOINCREMENT, ts INTEGER NOT NULL,
        enabled INTEGER NOT NULL, acked INTEGER NOT NULL DEFAULT 0, ack_ts INTEGER)');
    $pdo->exec('CREATE TABLE IF NOT EXISTS events (id INTEGER PRIMARY KEY AUTOINCREMENT, ts INTEGER NOT NULL, text TEXT NOT NULL)');
    migrate($pdo);
    return $pdo;
}

// Energía (Wh) a partir de las medias por minuto, como la calcula Huawei: se compensa lo comprado
// y lo vertido dentro de cada tramo de 5 minutos. Un minuto sin lecturas (hasta 5 min) se rellena
// con el valor anterior; un corte más largo no se inventa.
//   $rows: filas [ts, grid, inv, div] ya promediadas y en orden. $next: ts del siguiente punto, o null.
function energy_from_minutes(array $rows, ?int $next, int $now): array {
    $bins = [];
    $n = count($rows);
    foreach ($rows as $i => $r) {
        $ts = (int)$r['ts'];
        $nx = $i + 1 < $n ? (int)$rows[$i + 1]['ts'] : $next;
        $dur = $nx === null ? min(60, max(0, $now - $ts)) : ($nx - $ts <= 360 ? $nx - $ts : 60);
        $b = intdiv($ts, 300);
        $bins[$b] ??= [0.0, 0.0, 0.0];
        $bins[$b][0] += $r['grid'] * $dur / 3600;
        $bins[$b][1] += $r['inv'] * $dur / 3600;
        $bins[$b][2] += $r['div'] * $dur / 3600;
    }
    $e = ['imp' => 0.0, 'exp' => 0.0, 'inv' => 0.0, 'div' => 0.0];
    foreach ($bins as [$g, $i, $d]) {
        $e['imp'] += max(0.0, $g);
        $e['exp'] += max(0.0, -$g);
        $e['inv'] += max(0.0, $i);
        $e['div'] += max(0.0, $d);
    }
    return $e;
}

// Recalcula la energía de una hora (no toca lo medido fase a fase)
function rebuild_hour(PDO $pdo, int $h, int $now): void {
    $q = $pdo->prepare('SELECT ts, grid / n AS grid, inv / n AS inv, div / n AS div FROM minute WHERE ts >= ? AND ts < ? ORDER BY ts');
    $q->execute([$h, $h + 3600]);
    $rows = $q->fetchAll();
    if (!$rows) return;
    $q = $pdo->prepare('SELECT MIN(ts) FROM minute WHERE ts >= ?');
    $q->execute([$h + 3600]);
    $next = $q->fetchColumn();
    $e = energy_from_minutes($rows, $next ? (int)$next : null, $now);
    $pdo->prepare('INSERT INTO hourly (ts, imp, exp, inv, div) VALUES (?,?,?,?,?)
        ON CONFLICT(ts) DO UPDATE SET imp = excluded.imp, exp = excluded.exp, inv = excluded.inv, div = excluded.div')
        ->execute([$h, $e['imp'], $e['exp'], $e['inv'], $e['div']]);
}

// Minutos que la placa no pudo enviar en su momento: [[epoch/60, red, inversor, derivada, FV, f1, f2, f3], ...]
// Solo rellena los que faltan. Devuelve [último minuto recibido o null, cuántos se han rellenado].
function save_backlog(PDO $pdo, mixed $list, int $now): array {
    if (!is_array($list) || !$list) return [null, 0];
    $ins = $pdo->prepare('INSERT OR IGNORE INTO minute (ts, n, grid, inv, div, pv, nph, ph1, ph2, ph3) VALUES (?,1,?,?,?,?,?,?,?,?)');
    $saved = null; $filled = 0; $hours = [];
    foreach (array_slice($list, 0, 60) as $r) {
        if (!is_array($r) || !is_int($r[0] ?? null)) continue;
        $saved = max($saved ?? 0, $r[0]);
        $v = array_slice($r, 1);
        if (!in_array(count($v), [4, 7], true) || array_filter($v, fn($x) => !is_int($x) && !is_float($x))) continue;
        $ts = $r[0] * 60;
        if ($ts < $now - 86400 || $ts > $now - 30) continue;
        $ph = count($v) === 7 ? array_slice($v, 4) : null;
        $ins->execute([$ts, $v[0], $v[1], $v[2], $v[3], $ph ? 1 : 0, $ph[0] ?? 0, $ph[1] ?? 0, $ph[2] ?? 0]);
        if (!$ins->rowCount()) continue;
        $filled++;
        $h = hour_start($ts);
        $hours[$h] = $hours[hour_start($h - 1)] = true;   // la anterior: cambia la duración de su último minuto
        // Lo comprado por fases: solo el tiempo que esa hora aún no tiene contado
        $q = $pdo->prepare('SELECT secs FROM hourly WHERE ts = ?');
        $q->execute([$h]);
        $dt = min(60, min(3600, $now - $h) - (float)$q->fetchColumn());
        if ($dt <= 0) continue;
        $phimp = 0.0;
        foreach ($ph ?? [] as $w) $phimp += max(0.0, (float)$w);
        $pdo->prepare('INSERT INTO hourly (ts, phimp, phsecs, secs) VALUES (?,?,?,?)
            ON CONFLICT(ts) DO UPDATE SET phimp = phimp + excluded.phimp, phsecs = phsecs + excluded.phsecs, secs = secs + excluded.secs')
            ->execute([$h, $phimp * $dt / 3600, $ph ? $dt : 0, $dt]);
    }
    foreach (array_keys($hours) as $h) rebuild_hour($pdo, $h, $now);
    return [$saved, $filled];
}

// v1: recalcula las horas guardadas con el método anterior, que contaba como cero las lecturas
// fallidas y sumaba cada pico de segundos. Copia de lo que había en hourly_v0.
function migrate(PDO $pdo): void {
    if ((int)$pdo->query('PRAGMA user_version')->fetchColumn() >= 1) return;
    $pdo->exec('BEGIN IMMEDIATE');
    if ((int)$pdo->query('PRAGMA user_version')->fetchColumn() < 1) {
        $pdo->exec('CREATE TABLE IF NOT EXISTS hourly_v0 AS SELECT * FROM hourly');
        $hours = [];
        foreach ($pdo->query('SELECT ts FROM minute ORDER BY ts') as $r) $hours[hour_start((int)$r['ts'])] = true;
        foreach (array_keys($hours) as $h) rebuild_hour($pdo, $h, time());
        $pdo->exec('PRAGMA user_version = 1');
    }
    $pdo->exec('COMMIT');
}

function add_event(string $text, ?int $ts = null): void {
    db()->prepare('INSERT INTO events (ts, text) VALUES (?, ?)')->execute([$ts ?? time(), $text]);
}

function hour_start(int $ts): int { return (int)strtotime(date('Y-m-d H:00:00', $ts)); }

// ---------------------------------------------------------------- sesión
function start_session(): void {
    if (session_status() === PHP_SESSION_ACTIVE) return;
    $https = (!empty($_SERVER['HTTPS']) && $_SERVER['HTTPS'] !== 'off')
        || (($_SERVER['HTTP_X_FORWARDED_PROTO'] ?? '') === 'https');
    session_name('koersolar_sid');
    session_set_cookie_params(['lifetime' => 30 * 86400, 'path' => '/', 'secure' => $https,
        'httponly' => true, 'samesite' => 'Lax']);
    ini_set('session.gc_maxlifetime', (string)(30 * 86400));
    session_start();
}

function logged_in(): bool { start_session(); return !empty($_SESSION['ok']); }

function csrf_token(): string {
    start_session();
    if (empty($_SESSION['csrf'])) $_SESSION['csrf'] = new_token();
    return $_SESSION['csrf'];
}

function check_csrf(): void {
    $t = $_SERVER['HTTP_X_CSRF'] ?? ($_POST['csrf'] ?? '');
    if (!is_string($t) || !hash_equals(csrf_token(), $t)) json_out(['ok' => false, 'error' => 'Sesión caducada: recarga la página'], 403);
}

// Bloqueo sencillo ante contraseñas erróneas: 10 fallos => 15 minutos
function login_blocked(): bool {
    $s = settings();
    return ($s['fails'] ?? 0) >= 10 && time() - ($s['fail_ts'] ?? 0) < 900;
}

function try_login(string $pass): bool {
    $s = settings();
    if (!$s || login_blocked()) return false;
    if (password_verify($pass, $s['password_hash'])) {
        if (($s['fails'] ?? 0) !== 0) { $s['fails'] = 0; save_settings($s); }
        start_session();
        session_regenerate_id(true);
        $_SESSION['ok'] = true;
        return true;
    }
    $s['fails'] = (($s['fails'] ?? 0) >= 10 ? 0 : ($s['fails'] ?? 0)) + 1;
    $s['fail_ts'] = time();
    save_settings($s);
    usleep(800000);
    return false;
}

// ---------------------------------------------------------------- respuestas
function json_out(array $d, int $code = 200): never {
    http_response_code($code);
    header('Content-Type: application/json; charset=utf-8');
    header('Cache-Control: no-store');
    echo json_encode($d, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES);
    exit;
}

function h(string $s): string { return htmlspecialchars($s, ENT_QUOTES, 'UTF-8'); }

function base_url(): string {
    $https = (!empty($_SERVER['HTTPS']) && $_SERVER['HTTPS'] !== 'off')
        || (($_SERVER['HTTP_X_FORWARDED_PROTO'] ?? '') === 'https');
    $dir = rtrim(str_replace('\\', '/', dirname($_SERVER['SCRIPT_NAME'] ?? '/')), '/');
    return ($https ? 'https' : 'http') . '://' . ($_SERVER['HTTP_HOST'] ?? 'localhost') . $dir;
}
