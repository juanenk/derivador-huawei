<?php
// index.php - Instalación, acceso y panel de KoerSolar remoto
declare(strict_types=1);
require __DIR__ . '/lib.php';

header('X-Frame-Options: DENY');
header('X-Content-Type-Options: nosniff');
header('Referrer-Policy: same-origin');

$s = settings();
$error = '';
$newToken = null;

// ---------------------------------------------------------------- instalación (solo la primera vez)
if (!$s) {
    $problems = [];
    if (!extension_loaded('pdo_sqlite')) $problems[] = 'El hosting no tiene SQLite para PHP (pdo_sqlite).';
    if (!is_writable(DATA_DIR)) $problems[] = 'No se puede escribir en ' . basename(DATA_DIR) . ': dale permisos de escritura (755 o 775).';
    if (($_SERVER['REQUEST_METHOD'] ?? '') === 'POST' && !$problems) {
        $p1 = (string)($_POST['p1'] ?? '');
        $p2 = (string)($_POST['p2'] ?? '');
        if (strlen($p1) < 10) $error = 'La contraseña debe tener al menos 10 caracteres.';
        elseif ($p1 !== $p2) $error = 'Las dos contraseñas no coinciden.';
        else {
            $newToken = new_token();
            save_settings([
                'password_hash' => password_hash($p1, PASSWORD_DEFAULT),
                'token_hash' => hash('sha256', $newToken),
                'db' => 'koersolar-' . bin2hex(random_bytes(6)) . '.sqlite',
                'created' => date('c'),
            ]);
            db();
            add_event('Web remota instalada');
            start_session();
            session_regenerate_id(true);
            $_SESSION['ok'] = true;
        }
    }
    page_head('Instalar');
    if ($newToken) { ?>
        <div class="box">
          <h2>Instalada</h2>
          <p>Ahora, en la web de KoerSolar en casa, ve a <b>Configuración → Acceso remoto</b> y pon:</p>
          <table class="kv">
            <tr><td>Enviar el estado a la web remota</td><td>marcado</td></tr>
            <tr><td>Dirección de recepción</td><td><code><?= h(base_url() . '/api.php') ?></code></td></tr>
            <tr><td>Clave del equipo</td><td><code class="tok"><?= h($newToken) ?></code></td></tr>
          </table>
          <p class="warn">Copia la clave ahora: por seguridad no se vuelve a mostrar. Si la pierdes, genera otra desde el panel.</p>
          <p><a class="btn" href="./">Ir al panel</a></p>
        </div>
    <?php } else { ?>
        <form class="box" method="post">
          <h2>Instalar KoerSolar remoto</h2>
          <?php foreach ($problems as $pr) echo '<p class="err">' . h($pr) . '</p>'; ?>
          <?php if ($error) echo '<p class="err">' . h($error) . '</p>'; ?>
          <p>Elige la contraseña para entrar en el panel (mínimo 10 caracteres).</p>
          <label>Contraseña<input type="password" name="p1" autocomplete="new-password" required minlength="10"></label>
          <label>Repítela<input type="password" name="p2" autocomplete="new-password" required minlength="10"></label>
          <button class="btn" <?= $problems ? 'disabled' : '' ?>>Instalar</button>
        </form>
    <?php }
    page_foot();
    exit;
}

// ---------------------------------------------------------------- acceso
if (isset($_GET['salir'])) {
    start_session();
    $_SESSION = [];
    session_destroy();
    header('Location: ./');
    exit;
}
if (!logged_in()) {
    if (($_SERVER['REQUEST_METHOD'] ?? '') === 'POST') {
        if (login_blocked()) $error = 'Demasiados intentos fallidos. Espera 15 minutos.';
        elseif (try_login((string)($_POST['p'] ?? ''))) { header('Location: ./'); exit; }
        else $error = 'Contraseña incorrecta.';
    }
    page_head('Entrar'); ?>
    <form class="box" method="post">
      <h2>Entrar</h2>
      <?php if ($error) echo '<p class="err">' . h($error) . '</p>'; ?>
      <label>Contraseña<input type="password" name="p" autocomplete="current-password" required autofocus></label>
      <button class="btn">Entrar</button>
    </form>
    <?php page_foot();
    exit;
}

// ---------------------------------------------------------------- panel
page_head('Panel', csrf_token()); ?>
<nav class="tabs"><button data-t="now" class="on"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3v2M12 19v2M3 12h2M19 12h2M5.6 5.6l1.4 1.4M17 17l1.4 1.4M5.6 18.4L7 17M17 7l1.4-1.4"/><circle cx="12" cy="12" r="4"/></svg>Ahora</button><button data-t="day"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 17l5-6 4 4 5-7 4 5"/><path d="M3 21h18"/></svg>Día</button><button data-t="month"><svg viewBox="0 0 24 24" aria-hidden="true"><rect x="4" y="5" width="16" height="16" rx="2"/><path d="M8 3v4M16 3v4M4 10h16"/></svg>Mes</button><button data-t="year"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 20V11M10 20V5M15 20v-7M20 20V8"/></svg>Año</button><button data-t="cfg"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="3"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1"/></svg>Ajustes</button></nav>

<section id="now">
  <div class="top">
    <span id="online" class="pill">...</span><span id="state" class="pill">...</span>
    <span id="age" class="mut"></span>
    <button id="tog" class="btn sec">...</button>
  </div>
  <p id="err" class="err hide"></p>
  <div class="skybox" id="skybox" title="Toca para ver un día completo"><svg aria-hidden="true"></svg><div class="t"><b></b><span></span></div><small></small><small></small></div>
  <div class="card hero">
    <div>
      <div class="k">Sobrante aprovechado ahora</div>
      <div class="big" id="div">-</div>
      <div class="bar"><i id="divb"></i></div>
      <div class="mut" id="divtxt" style="margin-top:8px"></div>
    </div>
    <div><div class="spark" id="spark"></div><div class="legend" id="sleg"></div></div>
  </div>
  <div class="metrics">
    <div class="metric"><div class="k">Producción</div><div class="v" id="pv">-</div><div class="mut" id="invtxt"></div></div>
    <div class="metric"><div class="k">Red</div><div class="v" id="grid">-</div><div class="mut" id="gridtxt"></div></div>
    <div class="metric"><div class="k">Aprovechado hoy</div><div class="v" id="tdivb">-</div><div class="mut" id="tdivtxt"></div></div>
    <div class="metric"><div class="k">Ahorro hoy</div><div class="v goldc" id="save">-</div><div class="mut" id="savetxt"></div></div>
  </div>
  <div class="grid">
    <div class="card"><div class="k">Hoy</div><table class="kv">
      <tr><td>Aprovechado en resistencias</td><td id="tdiv">-</td></tr>
      <tr><td>Comprado a la red</td><td id="timp">-</td></tr>
      <tr><td>Salido a la red</td><td id="texp">-</td></tr>
      <tr><td>Producido (inversor)</td><td id="tinv">-</td></tr></table>
      <div class="k" style="margin-top:14px">Pantalla de la placa</div><canvas id="oled" width="128" height="64"></canvas></div>
    <div class="card"><div class="k">Fases (+ compra / − vierte)</div><table class="kv" id="phases"></table>
      <div class="k" style="margin-top:10px">Salidas</div><table class="kv" id="outs"></table></div>
    <div class="card"><div class="k">Equipo</div><table class="kv">
      <tr><td>WiFi</td><td id="wifi">-</td></tr>
      <tr><td>En casa</td><td><a id="local" class="btn sec small hide" target="_blank" rel="noopener noreferrer">Abrir KoerSolar</a><span id="localno" class="mut">-</span></td></tr>
      <tr><td>Firmware</td><td id="fw">-</td></tr>
      <tr><td>Encendido desde</td><td id="up">-</td></tr><tr><td>Temperatura</td><td id="temp">-</td></tr></table></div>
  </div>
  <div class="card"><div class="k">Últimos sucesos</div><table class="kv" id="events"></table></div>
</section>

<section id="day" class="hide">
  <div class="top"><button class="btn sec" data-nav="-1">‹</button><input type="date" id="dsel"><button class="btn sec" data-nav="1">›</button></div>
  <div class="card">
    <div id="dflow"></div>
    <div class="zoom">
      <button class="btn sec small" data-z="all">Todo el día</button><button class="btn sec small" data-z="sun">Horas de sol</button><button class="btn sec small" data-z="last">Últimas 3 h</button>
      <span class="zr">de <select id="zfrom" aria-label="Desde"></select> a <select id="zto" aria-label="Hasta"></select></span>
      <span class="zr"><button class="btn sec small" data-z="left" aria-label="Antes">‹</button><button class="btn sec small" data-z="out" aria-label="Alejar">−</button><button class="btn sec small" data-z="in" aria-label="Acercar">+</button><button class="btn sec small" data-z="right" aria-label="Después">›</button></span>
    </div>
    <div class="chartwrap"><div id="dchart" class="chart day"></div><div id="dtip" class="tip hide"></div></div>
    <div class="legend" id="dleg"></div><div class="mut" id="zinfo"></div>
  </div>
  <div class="card"><table class="kv" id="dtot"></table></div>
</section>

<section id="month" class="hide">
  <div class="top"><button class="btn sec" data-nav="-1">‹</button><input type="month" id="msel"><button class="btn sec" data-nav="1">›</button></div>
  <div class="card"><div id="mflow"></div><div id="mchart" class="chart"></div><div class="legend" id="mleg"></div></div>
  <div class="card"><table class="kv" id="mtot"></table></div>
</section>

<section id="year" class="hide">
  <div class="top"><button class="btn sec" data-nav="-1">‹</button><input type="number" id="ysel" min="2020" max="2100" style="width:100px"><button class="btn sec" data-nav="1">›</button></div>
  <div class="card"><div id="yflow"></div><div id="ychart" class="chart"></div><div class="legend" id="yleg"></div></div>
  <div class="card"><table class="kv" id="ytot"></table></div>
</section>

<section id="cfg" class="hide">
  <div class="card">
    <div class="k">Precio de la electricidad</div>
    <p class="mut">Para calcular el ahorro: lo que te cuesta cada kWh que dejas de comprar (con impuestos). Si las resistencias sustituyen gas o gasóleo, pon lo que te costaría ese kWh de calor.</p>
    <div class="price"><input type="number" id="price" min="0" max="2" step="0.001" placeholder="0,150" aria-label="Euros por kWh"> €/kWh <button class="btn sec" id="psave">Guardar</button> <span id="pricemsg" class="mut"></span></div>
  </div>
  <div class="card">
    <div class="k">Clave del equipo</div>
    <p>KoerSolar se identifica con esta clave. Si crees que alguien la conoce, genera otra y ponla en KoerSolar (Configuración → Acceso remoto). Hasta entonces dejará de enviar datos.</p>
    <button class="btn sec" id="newtok">Generar clave nueva</button> <code id="tokout" class="tok"></code>
    <p class="mut">Dirección de recepción: <code><?= h(base_url() . '/api.php') ?></code></p>
  </div>
  <div class="card">
    <div class="k">Contraseña del panel</div>
    <label>Actual<input type="password" id="pold" autocomplete="current-password"></label>
    <label>Nueva (mín. 10)<input type="password" id="pnew" autocomplete="new-password"></label>
    <button class="btn sec" id="pchg">Cambiar</button> <span id="pmsg"></span>
  </div>
  <p><a href="?salir=1">Cerrar sesión</a></p>
</section>
<script src="cielo.js?v=<?= filemtime(__DIR__ . '/cielo.js') ?>"></script>
<script src="app.js?v=<?= filemtime(__DIR__ . '/app.js') ?>"></script>
<?php page_foot();

// ---------------------------------------------------------------- plantilla
function page_head(string $title, string $csrf = ''): void { ?>
<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>KoerSolar · <?= h($title) ?></title>
<meta name="robots" content="noindex,nofollow">
<?php if ($csrf) echo '<meta name="csrf" content="' . h($csrf) . '">'; ?>
<link rel="icon" href="icon.svg">
<meta name="theme-color" content="#0d110f">
<link rel="stylesheet" href="app.css?v=<?= filemtime(__DIR__ . '/app.css') ?>">
<link rel="stylesheet" href="cielo.css?v=<?= filemtime(__DIR__ . '/cielo.css') ?>">
</head><body>
<header><h1><img src="icon.svg" alt=""><span>Koer<b>Solar</b> <small>remoto</small></span></h1></header>
<main>
<?php }

function page_foot(): void { ?>
</main></body></html>
<?php }
