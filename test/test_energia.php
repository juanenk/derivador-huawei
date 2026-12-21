<?php
// Pruebas del cálculo de energía a partir de las medias por minuto (web-remota/lib.php)
require ($argv[1] ?? __DIR__ . '/../web-remota') . '/lib.php';   // carpeta de la web: mejor una copia temporal
$fails = 0;
function check(bool $c, string $m): void { global $fails; echo ($c ? 'OK    ' : 'FALLO ') . $m . "\n"; if (!$c) $fails++; }
function near(float $a, float $b): bool { return abs($a - $b) < 0.01; }
function rows(array $mins, callable $f): array {
    return array_map(fn($m) => ['ts' => 1699999200 + $m * 60] + $f($m), $mins);   // múltiplo de 3600
}
$t0 = 1699999200; $end = $t0 + 3600; $far = $t0 + 9999;
$flat = fn($m) => ['grid' => 1000.0, 'inv' => 3000.0, 'div' => 600.0];
$e = energy_from_minutes(rows(range(0, 59), $flat), $end, $far);
check(near($e['imp'], 1000) && near($e['inv'], 3000) && near($e['div'], 600) && $e['exp'] == 0, 'una hora constante');
$e = energy_from_minutes(rows(array_values(array_diff(range(0, 59), [20, 21, 33])), $flat), $end, $far);
check(near($e['inv'], 3000), 'rellena minutos sueltos sin lectura');
$e = energy_from_minutes(rows(array_merge(range(0, 19), range(40, 59)), $flat), $end, $far);
check(near($e['inv'], 3000 * 40 / 60), 'un corte de 20 min no se inventa');
$e = energy_from_minutes(rows(range(0, 59), fn($m) => ['grid' => $m % 2 ? 500.0 : -500.0, 'inv' => 0.0, 'div' => 0.0]), $end, $far);
check($e['imp'] + $e['exp'] < 101, 'compensa los picos dentro de cada 5 min');
$e = energy_from_minutes(rows(range(0, 59), fn($m) => ['grid' => $m < 30 ? 1000.0 : -1000.0, 'inv' => 0.0, 'div' => 0.0]), $end, $far);
check(near($e['imp'], 500) && near($e['exp'], 500), 'no compensa tramos distintos');
$e = energy_from_minutes(rows([0], $flat), null, $t0 + 30);
check(near($e['inv'], 25), 'el minuto en curso cuenta solo lo transcurrido');
// Migración: recalcula lo antiguo, guarda copia y no repite
$pdo = new PDO('sqlite::memory:');
$pdo->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION); $pdo->setAttribute(PDO::ATTR_DEFAULT_FETCH_MODE, PDO::FETCH_ASSOC);
$pdo->exec('CREATE TABLE minute (ts INTEGER PRIMARY KEY, n INTEGER, grid REAL, inv REAL, div REAL)');
$pdo->exec('CREATE TABLE hourly (ts INTEGER PRIMARY KEY, imp REAL DEFAULT 0, exp REAL DEFAULT 0, div REAL DEFAULT 0, inv REAL DEFAULT 0, phimp REAL DEFAULT 0, phsecs REAL DEFAULT 0, secs REAL DEFAULT 0)');
for ($i = 0; $i < 60; $i++) $pdo->exec('INSERT INTO minute VALUES (' . ($t0 + $i * 60) . ', 6, 6000, 18000, 0)');
$pdo->exec("INSERT INTO hourly VALUES ($t0, 900, 50, 0, 2800, 1234, 3400, 3500), ($t0 - 3600, 7, 7, 7, 7, 7, 7, 7)");
migrate($pdo);
$r = $pdo->query("SELECT * FROM hourly WHERE ts = $t0")->fetch();
check(near($r['imp'], 1000) && near($r['inv'], 3000) && $r['exp'] == 0, 'migra la hora con detalle');
check($r['phimp'] == 1234 && $r['secs'] == 3500, 'la migración no toca lo medido por fases');
check($pdo->query("SELECT inv FROM hourly WHERE ts = $t0 - 3600")->fetchColumn() == 7, 'conserva las horas sin detalle');
check($pdo->query("SELECT inv FROM hourly_v0 WHERE ts = $t0")->fetchColumn() == 2800, 'guarda copia de lo anterior');
$pdo->exec('UPDATE hourly SET inv = 1'); migrate($pdo);
check($pdo->query("SELECT inv FROM hourly WHERE ts = $t0")->fetchColumn() == 1, 'solo migra una vez');
// Minutos atrasados: 20 min de corte en una hora con el resto ya contado
$pdo->exec('DROP TABLE minute; DROP TABLE hourly');
$pdo->exec('CREATE TABLE minute (ts INTEGER PRIMARY KEY, n INTEGER, grid REAL, inv REAL, div REAL, pv REAL, nph INTEGER, ph1 REAL, ph2 REAL, ph3 REAL)');
$pdo->exec('CREATE TABLE hourly (ts INTEGER PRIMARY KEY, imp REAL DEFAULT 0, exp REAL DEFAULT 0, div REAL DEFAULT 0, inv REAL DEFAULT 0, phimp REAL DEFAULT 0, phsecs REAL DEFAULT 0, secs REAL DEFAULT 0)');
for ($i = 0; $i < 60; $i++) if ($i < 20 || $i >= 40) $pdo->exec('INSERT INTO minute VALUES (' . ($t0 + $i * 60) . ', 6, 6000, 18000, 0, 18600, 6, 6600, 0, 0)');
$pdo->exec("INSERT INTO hourly VALUES ($t0, 667, 0, 0, 2000, 733.3333, 2400, 2400)");
$list = array_map(fn($m) => [intdiv($t0, 60) + $m, 1000, 3000, 0, 3100, 1100, -50, -50], range(18, 41));   // 4 ya los tiene
[$saved, $filled] = save_backlog($pdo, $list, $t0 + 3700);
$r = $pdo->query("SELECT * FROM hourly WHERE ts = $t0")->fetch();
check($saved === intdiv($t0, 60) + 41 && $filled === 20, 'rellena solo los 20 minutos que faltan');
check(near($r['inv'], 3000) && near($r['imp'], 1000), 'la hora queda completa');
check(near($r['phimp'], 1100) && $r['secs'] == 3600 && $r['phsecs'] == 3600, 'completa lo comprado por fases');
[, $filled] = save_backlog($pdo, $list, $t0 + 3710);
$r = $pdo->query("SELECT * FROM hourly WHERE ts = $t0")->fetch();
check($filled === 0 && near($r['phimp'], 1100) && near($r['inv'], 3000), 'repetirlos no cambia nada');
echo 'RESULTADO: ' . ($fails ? "$fails fallos" : 'OK') . "\n";
exit($fails ? 1 : 0);
