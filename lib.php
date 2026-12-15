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
    return $pdo;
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
