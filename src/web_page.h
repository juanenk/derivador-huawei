// web_page.h - Página web embebida (diseño «Noche y oro», igual que la web remota)
#pragma once
#include <pgmspace.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>KoerSolar</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Ccircle cx='32' cy='32' r='30' fill='%230d110f'/%3E%3Cg stroke='%23e8b84a' stroke-width='4' stroke-linecap='round'%3E%3Cpath d='M32 6v7M32 51v7M6 32h7M51 32h7M13.6 13.6l5 5M45.4 45.4l5 5M13.6 50.4l5-5M45.4 18.6l5-5'/%3E%3C/g%3E%3Ccircle cx='32' cy='32' r='14' fill='%23e8b84a'/%3E%3Cpath d='M35 21l-9 13h6l-3 10 9-13h-6z' fill='%230d110f'/%3E%3C/svg%3E">
<meta name="theme-color" content="#0d110f">
<style>
:root{color-scheme:dark;--bg:#0d110f;--card:#151b17;--card2:#1b231e;--ink:#eef1ec;--mut:#8d978f;--line:#26302a;--line2:#1f2722;
 --gold:#e8b84a;--gold-ink:#1a1405;--acc:#5fae7c;--acc-bg:#1c2b21;--bad:#e5786d;--bad-bg:#33201e;--warn:#e3a95a;--warn-bg:#30261a}
*{box-sizing:border-box}body{margin:0;font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink);-webkit-font-smoothing:antialiased}
header{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:12px 18px;border-bottom:1px solid var(--line2);max-width:1000px;margin:0 auto}
header h1{font-size:18px;margin:0;font-weight:600;display:flex;align-items:center;gap:10px}header h1 svg{width:30px;height:30px}header h1 b{color:var(--gold);font-weight:600}header h1 small{font-weight:400;color:var(--mut);font-size:12px}
nav{display:flex;gap:4px;background:var(--card);border:1px solid var(--line2);border-radius:12px;padding:4px}
nav button{background:none;border:0;border-radius:9px;padding:7px 14px;font:inherit;color:var(--mut);cursor:pointer}nav button:hover{color:var(--ink)}
nav button.on{background:var(--card2);color:var(--gold)}nav svg{display:none}
main{max-width:1000px;margin:0 auto;padding:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:12px}
.card{background:var(--card);border:1px solid var(--line2);border-radius:16px;padding:16px;margin-bottom:12px}.grid .card{margin:0}
.k{color:var(--mut);font-size:12px;letter-spacing:.02em;margin-bottom:6px}.v{font-size:22px;font-weight:600;font-variant-numeric:tabular-nums;letter-spacing:-.5px}
.v small{font-size:13px;color:var(--mut);font-weight:400;letter-spacing:0;margin-left:2px}.mut{color:var(--mut);font-size:12px}
.top{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin-bottom:14px}.top .btn{margin-left:auto}
.state{display:inline-block;padding:4px 11px;border-radius:99px;background:var(--acc-bg);color:var(--acc);font-weight:500;font-size:12.5px}
.state.bad{background:var(--bad-bg);color:var(--bad)}.state.warn{background:var(--warn-bg);color:var(--warn)}
.bar{height:6px;background:var(--line);border-radius:6px;overflow:hidden;margin-top:12px}.bar i{display:block;height:100%;width:0;background:var(--gold);border-radius:6px;transition:width .6s}
.alert{padding:10px 12px;border-radius:10px;background:var(--warn-bg);color:var(--warn);margin:0 0 12px;display:none}
.hero{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.3fr);gap:20px;align-items:center;padding:20px}
.big{font-size:52px;font-weight:600;letter-spacing:-2px;line-height:1;font-variant-numeric:tabular-nums}.big small{font-size:20px;color:var(--mut);font-weight:400;letter-spacing:0;margin-left:4px}
.spark{height:120px}.spark svg{width:100%;height:100%;display:block}.spark text{font-size:11px;fill:var(--mut)}
.legend{display:flex;gap:12px;flex-wrap:wrap;font-size:12px;margin-top:6px;color:var(--mut)}
.legend span::before{content:"";display:inline-block;width:9px;height:9px;border-radius:3px;margin-right:5px;background:var(--c)}
.metrics{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:10px;margin-bottom:12px}
.metric{background:var(--card);border:1px solid var(--line2);border-radius:14px;padding:12px 14px}
.good{color:var(--acc)}.badc{color:var(--bad)}
#oled{image-rendering:pixelated;width:100%;max-width:256px;background:#000;border-radius:8px;border:4px solid #050706;display:block}
fieldset{border:1px solid var(--line2);border-radius:16px;background:var(--card);margin:0 0 12px;padding:12px 16px}
legend{font-weight:600;padding:0 6px;color:var(--gold)}legend small{color:var(--mut);font-weight:400}
label{display:grid;grid-template-columns:1fr 190px;gap:12px;align-items:center;padding:7px 0;border-bottom:1px solid var(--line2)}label:last-child{border-bottom:0}
label span small{display:block;color:var(--mut);font-size:12px}
input,select{font:inherit;padding:7px 10px;border:1px solid var(--line);border-radius:9px;width:100%;background:var(--card2);color:var(--ink)}
input:focus,select:focus{outline:2px solid var(--gold);outline-offset:-1px}input[type=checkbox]{width:20px;height:20px;justify-self:start;accent-color:var(--gold)}
.btn{background:var(--gold);color:var(--gold-ink);border:0;border-radius:10px;padding:9px 16px;font:inherit;font-weight:600;cursor:pointer}.btn:hover{filter:brightness(1.08)}
.btn.sec{background:var(--card2);color:var(--ink);border:1px solid var(--line);font-weight:500}.btn.bad{background:var(--bad);color:#200c0a}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.hide{display:none!important}
.save{position:sticky;bottom:0;background:var(--bg);padding:10px 0;border-top:1px solid var(--line2)}
table{width:100%;border-collapse:collapse}td{padding:7px 0;border-bottom:1px solid var(--line2)}tr:last-child td{border-bottom:0}td:last-child{text-align:right;font-variant-numeric:tabular-nums}
.on1{color:var(--acc);font-weight:600}
/* Transiciones entre pestañas */
html{scrollbar-gutter:stable}main{position:relative;overflow-x:clip}
nav{position:relative}nav button{position:relative;z-index:1;transition:color .3s}nav button.on{background:none}
nav .ind{position:absolute;top:4px;bottom:4px;left:0;width:0;border-radius:9px;background:linear-gradient(180deg,color-mix(in srgb,var(--gold) 20%,transparent),color-mix(in srgb,var(--gold) 7%,transparent));box-shadow:inset 0 0 0 1px color-mix(in srgb,var(--gold) 32%,transparent),0 0 18px color-mix(in srgb,var(--gold) 16%,transparent)}
.leaving{position:absolute;left:16px;right:16px;z-index:2;pointer-events:none}
.beam{position:fixed;inset:0;overflow:hidden;pointer-events:none;z-index:4}
.beam i{position:absolute;top:-10%;bottom:-10%;left:0;width:45%;opacity:0;background:linear-gradient(90deg,transparent,color-mix(in srgb,var(--gold) 5%,transparent) 25%,color-mix(in srgb,var(--gold) 22%,transparent) 50%,color-mix(in srgb,var(--gold) 5%,transparent) 75%,transparent)}
@media (max-width:760px){.hero{grid-template-columns:1fr;gap:10px}.metrics{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media (max-width:600px){main{padding:10px 10px 84px}.card{padding:13px;border-radius:14px}.big{font-size:44px}header h1 small{display:none}
 label{grid-template-columns:1fr;gap:6px}.save{bottom:62px}
 nav{position:fixed;left:0;right:0;bottom:0;z-index:5;border-radius:0;border:0;border-top:1px solid var(--line);background:color-mix(in srgb,var(--bg) 94%,transparent);padding:6px 4px calc(6px + env(safe-area-inset-bottom));justify-content:space-around}
 nav button{display:flex;flex-direction:column;align-items:center;gap:2px;padding:4px 8px;font-size:11px;flex:1}
 .leaving{left:10px;right:10px}
  nav .ind{top:-1px;bottom:0;border-radius:0 0 14px 14px;background:linear-gradient(180deg,color-mix(in srgb,var(--gold) 26%,transparent),transparent 80%);box-shadow:inset 0 2px 0 var(--gold)}
 nav svg{display:block;width:22px;height:22px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}}
/*CIELO*/
/* Cielo vivo: los colores de toda la web salen de la hora solar y de la producción (los calcula cielo.js) */
@property --s1{syntax:'<color>';inherits:true;initial-value:#0d110f}
@property --s2{syntax:'<color>';inherits:true;initial-value:#0d110f}
@property --bg{syntax:'<color>';inherits:true;initial-value:#0d110f}
@property --card{syntax:'<color>';inherits:true;initial-value:#151b17}
@property --card2{syntax:'<color>';inherits:true;initial-value:#1b231e}
@property --line{syntax:'<color>';inherits:true;initial-value:#26302a}
@property --line2{syntax:'<color>';inherits:true;initial-value:#1f2722}
@property --gold{syntax:'<color>';inherits:true;initial-value:#e8b84a}
@property --cloud{syntax:'<color>';inherits:true;initial-value:#8b98a3}
html{background:var(--bg);transition:--s1 2.5s,--s2 2.5s,--bg 2.5s,--card 2.5s,--card2 2.5s,--line 2.5s,--line2 2.5s,--gold 2.5s,--cloud 2.5s}
html.lapse{transition:none}body{background:none}
#sky{position:fixed;inset:0;z-index:-1;pointer-events:none;background:linear-gradient(180deg,var(--s1),var(--s2) 270px,var(--bg) 620px)}
#skys{position:absolute;top:0;left:0;right:0;height:760px;z-index:-1;pointer-events:none;overflow:hidden}
#skys>*{position:absolute}
#skys .stars{inset:0;width:100%;height:100%;opacity:0;transition:opacity 2s}
#skys .stars+.stars{animation:twk 5s ease-in-out infinite alternate}
#skys .orb{left:0;top:0;width:0;height:0;transition:transform 2.5s cubic-bezier(.3,0,.2,1),opacity 2s}
.lapse #skys *{transition:none!important}
.orb i{position:absolute;border-radius:50%;translate:-50% -50%}
.sun .glow{width:760px;height:760px;background:radial-gradient(circle,color-mix(in srgb,var(--gold) 55%,transparent),color-mix(in srgb,var(--gold) 20%,transparent) 22%,color-mix(in srgb,var(--gold) 6%,transparent) 45%,transparent 68%);transition:opacity 2s,scale 2s}
.sun .rays{width:420px;height:420px;background:repeating-conic-gradient(color-mix(in srgb,var(--gold) 45%,transparent) 0 4deg,transparent 11deg 19deg,color-mix(in srgb,var(--gold) 28%,transparent) 23deg 25deg,transparent 33deg 40deg);-webkit-mask:radial-gradient(circle,#000 12%,transparent 66%);mask:radial-gradient(circle,#000 12%,transparent 66%);animation:spin 90s linear infinite;transition:opacity 2s,scale 2s}
.sun .disc{width:54px;height:54px;background:radial-gradient(circle,#fffdf2 30%,#ffe9a8 60%,var(--gold));box-shadow:0 0 26px 6px color-mix(in srgb,var(--gold) 75%,transparent);transition:opacity 2s,scale 2s}
.moon .glow{width:460px;height:460px;background:radial-gradient(circle,rgba(176,200,255,.34),rgba(140,170,245,.1) 30%,transparent 65%)}
.moon svg{position:absolute;width:58px;height:58px;translate:-50% -50%;rotate:-18deg}
#skys .cl{top:0;left:0;opacity:0;background:var(--cloud);transition:opacity 2.5s;-webkit-mask-repeat:repeat-x;mask-repeat:repeat-x}
#skys .c1{width:calc(100% + 1100px);height:250px;-webkit-mask-size:1100px 100%;mask-size:1100px 100%;--t:-1100px;animation:drift 150s linear infinite}
#skys .c2{top:30px;width:calc(100% + 720px);height:210px;-webkit-mask-size:720px 100%;mask-size:720px 100%;--t:-720px;animation:drift 70s linear infinite}
#skys .shoot{top:40px;left:70%;width:130px;height:2px;border-radius:2px;background:linear-gradient(90deg,#fff,transparent);opacity:0;rotate:-28deg}
.night #skys .shoot{animation:shoot 17s 4s ease-in infinite}
@keyframes twk{from{filter:opacity(.15)}to{filter:opacity(1)}}
@keyframes spin{to{rotate:360deg}}
@keyframes drift{to{transform:translateX(var(--t))}}
@keyframes shoot{0%,94%{opacity:0;transform:none}95%{opacity:.9}100%{opacity:0;transform:translateX(-420px)}}
header h1{text-shadow:0 1px 10px rgba(0,0,0,.55)}header h1 small{color:rgba(255,255,255,.7)}header{border-color:rgba(255,255,255,.1)}
/* Ventana al cielo en la primera pestaña */
.skybox{position:relative;height:196px;margin:-4px 0 14px;cursor:pointer;text-align:center;-webkit-tap-highlight-color:transparent}
.skybox svg{position:absolute;inset:0;width:100%;height:100%;overflow:visible}
.skybox path{fill:none;stroke:rgba(255,255,255,.28);stroke-width:1.3;stroke-dasharray:2 6;stroke-linecap:round}
.skybox line{stroke:rgba(255,255,255,.2)}
.skybox .t{position:absolute;left:64px;right:64px;bottom:24px;text-shadow:0 1px 12px rgba(0,0,0,.6)}
.skybox b{display:block;font-size:25px;font-weight:600;letter-spacing:-.5px;line-height:1.15}.skybox .t span{display:block;font-size:13px;color:rgba(255,255,255,.8);margin-top:5px}
.skybox small{position:absolute;bottom:0;font-size:11.5px;color:rgba(255,255,255,.8);text-shadow:0 0 5px #000,0 0 3px #000;font-variant-numeric:tabular-nums}.skybox small:nth-of-type(1){left:0}.skybox small:nth-of-type(2){right:0}
@media (max-width:600px){.skybox{height:176px}.skybox b{font-size:20px}.skybox .t{left:56px;right:56px}}
@media (prefers-reduced-motion:reduce){html,#skys *{transition:none!important;animation:none!important}.skybox{cursor:default}}
/*FIN*/
</style></head><body>
<header><h1><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><circle cx="32" cy="32" r="30" fill="#151b17"/><g stroke="#e8b84a" stroke-width="4" stroke-linecap="round"><path d="M32 6v7M32 51v7M6 32h7M51 32h7M13.6 13.6l5 5M45.4 45.4l5 5M13.6 50.4l5-5M45.4 18.6l5-5"/></g><circle cx="32" cy="32" r="14" fill="#e8b84a"/><path d="M35 21l-9 13h6l-3 10 9-13h-6z" fill="#151b17"/></svg><span>Koer<b>Solar</b> <small>local</small></span></h1>
<nav><button data-t="st" class="on"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.5 1.5M17.5 17.5L19 19M5 19l1.5-1.5M17.5 6.5L19 5"/></svg>Estado</button><button data-t="cf"><svg viewBox="0 0 24 24"><path d="M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12M20 18h0"/><circle cx="16" cy="6" r="2"/><circle cx="10" cy="12" r="2"/><circle cx="18" cy="18" r="2"/></svg>Ajustes</button><button data-t="mn"><svg viewBox="0 0 24 24"><path d="M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.6 2.6-2.4-.6-.6-2.4z"/></svg>Pruebas</button></nav></header>
<main>
<section id="st">
 <div class="top"><span id="state" class="state">...</span><span id="err" style="color:var(--bad)"></span><button id="tog" class="btn sec">...</button></div>
 <div id="signw" class="alert">El contador marca inyección sin sol: probablemente el signo está invertido. Revisa «Invertir signo del contador».</div>
 <div class="skybox" id="skybox" title="Toca para ver un día completo"><svg aria-hidden="true"></svg><div class="t"><b></b><span></span></div><small></small><small></small></div>
 <div class="card hero"><div><div class="k">Sobrante aprovechado ahora</div><div class="big" id="div">-</div><div class="bar"><i id="divb"></i></div><div class="mut" id="divtxt" style="margin-top:8px"></div></div>
  <div><div class="spark" id="spark"></div><div class="legend"><span style="--c:#e8b84a">Inversor</span><span style="--c:var(--acc)">Resistencias</span><span style="--c:var(--bad)">Red</span><span id="sspan"></span></div></div></div>
 <div class="metrics">
  <div class="metric"><div class="k">Producción FV</div><div class="v" id="pv">-</div><div class="mut" id="invtxt"></div></div>
  <div class="metric"><div class="k">Red</div><div class="v" id="grid">-</div><div class="mut" id="gridtxt"></div></div>
  <div class="metric"><div class="k">Aprovechado hoy</div><div class="v" id="eday">-</div><div class="mut">en resistencias</div></div>
  <div class="metric"><div class="k">Total acumulado</div><div class="v" id="etot">-</div><div class="mut">desde la instalación</div></div>
 </div>
 <div class="grid">
  <div class="card"><div class="k">Salidas</div><table id="outs"></table></div>
  <div class="card"><div class="k">Pantalla de la placa</div><canvas id="oled" width="128" height="64"></canvas></div>
  <div class="card"><div class="k">Equipo</div><table>
   <tr><td>Fases (importación)</td><td id="ph">-</td></tr><tr><td>Temperatura</td><td id="temp">-</td></tr>
   <tr><td>Lecturas OK / error</td><td id="cnt">-</td></tr><tr><td>Pmax inversor</td><td id="pmax">-</td></tr>
   <tr><td>WiFi</td><td id="wifi">-</td></tr><tr><td>Firmware</td><td id="fw">-</td></tr></table></div>
 </div>
</section>

<section id="cf" class="hide"><form id="f"></form>
 <div class="row save"><button class="btn" id="save">Guardar</button><span id="saved"></span></div></section>

<section id="mn" class="hide"><div class="card">
 <p style="margin-top:0">Fuerza una salida durante un tiempo para comprobar el cableado (máx. 10 min). La sobretemperatura sigue protegiendo. <b>Ojo:</b> en modo manual el antivertido sigue mandando, pero lo forzado puede importar de la red.</p>
 <div class="row"><select id="mch" style="width:auto"><option value="0">SSR 1 (L1)</option><option value="1">SSR 2 (L2)</option><option value="2">SSR 3 (L3)</option><option value="3">Relé 1</option><option value="4">Relé 2</option></select>
 <input id="mduty" type="number" min="0" max="100" value="50" style="width:90px"> %
 <input id="msec" type="number" min="5" max="600" value="60" style="width:90px"> s</div>
 <div class="row" style="margin-top:12px"><button class="btn" id="mgo">Forzar</button><button class="btn sec" id="mstop">Volver a automático</button>
 <button class="btn bad" id="rb" style="margin-left:auto">Reiniciar</button></div></div></section>
</main>
<script>
//CIELO
// cielo.js - Cielo vivo: sol, nubes, crepúsculo y luna según la hora solar y lo que producen las placas
// Uso: Sky.set({ok, pv, inv, grid, peak}). La web local lleva una copia de este archivo en src/web_page.h
const Sky = (() => {
  const LAT = 40.45, LON = -4;   // Villanueva de la Cañada (Madrid)
  const R = Math.PI / 180, root = document.documentElement, box = document.getElementById('skybox');
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const clamp = v => Math.max(0, Math.min(1, v)), smooth = (a, b, v) => { v = clamp((v - a) / (b - a)); return v * v * (3 - 2 * v); };
  const hex = h => [1, 3, 5].map(i => parseInt(h.substr(i, 2), 16));
  const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
  const css = (c, a) => `rgba(${c.map(v => Math.round(v)).join(',')},${a === undefined ? 1 : a})`;
  const kw = w => Math.abs(w) >= 1000 ? (w / 1000).toFixed(2).replace('.', ',') + ' kW' : Math.round(w) + ' W';
  const hhmm = t => new Date(t).toLocaleTimeString('es-ES', {hour: '2-digit', minute: '2-digit'});
  // Cada ambiente: cielo arriba, cielo en el horizonte, fondo, color de acento y nubes
  const P = {dim: ['#2c4f70', '#41606f', '#0c1317', '#d9b871', '#c3ced6'], day: ['#1769b0', '#3b7fa0', '#0c1519', '#f6c445', '#dfe9f0'], cloud: ['#46535e', '#36424b', '#0f1315', '#b3c5d3', '#a7b4bf'],
    dusk: ['#3a2a6b', '#b4503a', '#170f14', '#ff9c54', '#d98a86'], night: ['#060a1d', '#15214d', '#090c18', '#a3bcf5', '#3a4670']};
  for (const k in P) P[k] = P[k].map(hex);

  // ---- Sol y luna
  function solar(t) {
    const d = new Date(t), y0 = Date.UTC(d.getFullYear(), 0, 1), n = (t - y0) / 864e5, g = 2 * Math.PI * (n - .5) / 365;
    const eot = 229.18 * (.000075 + .001868 * Math.cos(g) - .032077 * Math.sin(g) - .014615 * Math.cos(2 * g) - .040849 * Math.sin(2 * g));
    const dec = .006918 - .399912 * Math.cos(g) + .070257 * Math.sin(g) - .006758 * Math.cos(2 * g) + .000907 * Math.sin(2 * g);
    const noon = Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()) + (720 - 4 * LON - eot) * 6e4;
    const H = Math.acos((Math.sin(-.833 * R) - Math.sin(LAT * R) * Math.sin(dec)) / (Math.cos(LAT * R) * Math.cos(dec))) / R * 24e4;
    const ha = (t - noon) / 24e4 * R, rise = noon - H, set = noon + H;
    const elev = Math.asin(Math.sin(LAT * R) * Math.sin(dec) + Math.cos(LAT * R) * Math.cos(dec) * Math.cos(ha)) / R;
    return {elev, rise, set, noon};
  }
  function moon(t) {
    const p = ((t - Date.UTC(2000, 0, 6, 18, 14)) / 864e5 / 29.530588853 % 1 + 1) % 1, lit = (1 - Math.cos(2 * Math.PI * p)) / 2;
    const name = lit < .03 ? 'Luna nueva' : lit > .97 ? 'Luna llena' : Math.abs(lit - .5) < .06 ? (p < .5 ? 'Cuarto creciente' : 'Cuarto menguante') : (p < .5 ? 'Luna creciente' : 'Luna menguante');
    return {p, lit, name};
  }
  function moonSvg(m) {
    const q = m.p < .5 ? m.p : 1 - m.p, rx = 28 * Math.abs(Math.cos(2 * Math.PI * q));
    return `<svg viewBox="0 0 64 64"><defs><radialGradient id="mg" cx=".4" cy=".35"><stop offset="0" stop-color="#fffef6"/><stop offset="1" stop-color="#cbd6ee"/></radialGradient>
      <clipPath id="mc"><path d="M32 4A28 28 0 0 1 32 60A${rx} 28 0 0 ${q < .25 ? 0 : 1} 32 4Z"/></clipPath></defs><g${m.p < .5 ? '' : ' transform="matrix(-1 0 0 1 64 0)"'}>
      <circle cx="32" cy="32" r="28" fill="#26315a"/><g clip-path="url(#mc)"><circle cx="32" cy="32" r="28" fill="url(#mg)"/><g fill="#8f9dc2" opacity=".38"><circle cx="40" cy="20" r="6"/><circle cx="46" cy="34" r="4.5"/><circle cx="36" cy="44" r="7"/><circle cx="26" cy="27" r="5"/><circle cx="20" cy="40" r="3.5"/><circle cx="48" cy="46" r="2.5"/></g></g></g></svg>`;
  }

  // ---- Escena
  const add = (p, tag, cls) => { const e = p.appendChild(document.createElement(tag)); if (cls) e.className = cls; return e; };
  const back = add(document.body, 'div'), sc = add(document.body, 'div'); back.id = 'sky'; sc.id = 'skys';
  const stars = [add(sc, 'canvas', 'stars'), add(sc, 'canvas', 'stars')]; add(sc, 'i', 'shoot');
  const mo = add(sc, 'div', 'orb moon'); mo.innerHTML = '<i class="glow"></i>' + moonSvg(moon(Date.now()));
  const su = add(sc, 'div', 'orb sun'); su.innerHTML = '<i class="glow"></i><i class="rays"></i><i class="disc"></i>';
  const [glow, rays, disc] = su.children;
  const cls = [add(sc, 'div', 'cl c1'), add(sc, 'div', 'cl c2')];
  let seed = 7; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
  // Nubes: ruido fractal que encaja consigo mismo por los lados
  cls.forEach((el, k) => {
    const w = 256, h = 64, cv = document.createElement('canvas'), cx = cv.getContext('2d'); cv.width = w; cv.height = h;
    const im = cx.createImageData(w, h), f = new Float32Array(w * h);
    for (let o = 0, n = 5 + k, amp = .5; o < 5; o++, n *= 2, amp /= 2) {
      const ny = Math.ceil(n / 2) + 2, g = Array.from({length: n * ny}, rnd);
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        const u = x / w * n, v = y / h * n / 2, i = u | 0, j = v | 0, a = smooth(0, 1, u - i), b = smooth(0, 1, v - j), i2 = (i + 1) % n;
        f[y * w + x] += amp * ((g[j * n + i] * (1 - a) + g[j * n + i2] * a) * (1 - b) + (g[(j + 1) * n + i] * (1 - a) + g[(j + 1) * n + i2] * a) * b);
      }
    }
    for (let i = 0; i < w * h; i++) im.data[i * 4 + 3] = 255 * smooth(k ? .47 : .38, k ? .68 : .7, f[i]) * Math.sin(Math.PI * Math.pow((i / w | 0) / h, k ? 1 : .6));
    cx.putImageData(im, 0, 0);
    el.style.webkitMaskImage = el.style.maskImage = `url(${cv.toDataURL()})`;
  });
  let geo = null;
  function layout() {
    const W = root.clientWidth, dpr = Math.min(2, devicePixelRatio || 1);
    if (!geo || geo.W !== W) { seed = 99; stars.forEach((cv, k) => {
      cv.width = W * dpr; cv.height = 760 * dpr; const cx = cv.getContext('2d'); cx.scale(dpr, dpr);
      for (let i = Math.round(W / (k ? 14 : 7)); i--;) { const y = rnd() ** 1.5 * 740; cx.globalAlpha = (.35 + .65 * rnd()) * (1 - y / 760); cx.fillStyle = rnd() > .8 ? '#ffe6c0' : '#e2eaff'; cx.beginPath(); cx.arc(rnd() * W, y, .4 + rnd() * (k ? 1.3 : .8), 0, 7); cx.fill(); }
    }); }
    if (box.offsetWidth) {
      const m = box.closest('main'), w = box.offsetWidth, h = box.offsetHeight, rx = w / 2 - 34, ry = h - 58, hz = h - 22;
      geo = {x: m.offsetLeft + box.offsetLeft + w / 2, y: m.offsetTop + box.offsetTop + hz, rx, ry};
      box.querySelector('svg').innerHTML = `<path d="M${w / 2 - rx} ${hz}A${rx} ${ry} 0 0 1 ${w / 2 + rx} ${hz}"/><line x1="0" x2="${w}" y1="${hz}" y2="${hz}"/>`;
    } else if (geo) geo.W = -1;
    if (geo && box.offsetWidth) geo.W = W;
  }
  const put = (el, f, o) => { if (!geo) return; const a = Math.PI * (1 - f); el.style.transform = `translate(${geo.x + geo.rx * Math.cos(a)}px,${geo.y - geo.ry * Math.sin(a)}px)`; el.style.opacity = o; };

  // ---- Pintar un instante: hora t, sol s (0 = tapado, 1 = despejado) y fuerza q (0 a 1 según los kW producidos)
  function paint(t, s, q) {
    const o = solar(t), night = 1 - smooth(-7, 1, o.elev), dusk = smooth(-7, 0, o.elev) * (1 - smooth(5, 14, o.elev)), gray = 1 - s;
    let c = P.day.map((d, i) => mix(mix(mix(P.dim[i], d, smooth(0, .75, q)), P.dusk[i], dusk), P.cloud[i], gray * .92));
    c = c.map((d, i) => mix(d, P.night[i], night));
    const [a, b, bg, ac, cl] = c, W = [255, 255, 255], v = {s1: css(a), s2: css(b), bg: css(bg), gold: css(ac), cloud: css(cl),
      card: css(mix(bg, mix(b, W, .1), .16), .8), card2: css(mix(bg, mix(b, W, .2), .27)), line: css(mix(bg, mix(b, W, .35), .34)), line2: css(mix(bg, mix(b, W, .35), .26), .8)};
    for (const k in v) root.style.setProperty('--' + k, v[k]);
    root.classList.toggle('night', night > .8);
    const up = t >= o.rise && t <= o.set, fd = (t - o.rise) / (o.set - o.rise), low = o.set - o.rise, fn = (t > o.noon ? t - o.set : t - o.rise + 864e5 - low) / (864e5 - low);
    put(su, Math.max(-.06, Math.min(1.06, fd)), smooth(-5, 0, o.elev)); put(mo, clamp(fn), up ? 0 : night);
    glow.style.opacity = (.15 + .85 * s) * (.2 + .8 * q); glow.style.scale = .45 + 1.1 * q; rays.style.opacity = (.25 + .75 * s) * smooth(.05, .8, q); rays.style.scale = .45 + 1.05 * q;
    disc.style.opacity = (.35 + .65 * s) * (.6 + .4 * q); disc.style.scale = .62 + .75 * q;
    stars.forEach(e => e.style.opacity = night * (1 - .6 * gray * (up ? 1 : 0)));
    cls[0].style.opacity = (.1 + .65 * gray) * (1 - .75 * night); cls[1].style.opacity = (.18 + .72 * Math.min(1, gray * 1.8)) * (1 - .6 * night);
    const [l, r] = box.querySelectorAll('small'); l.textContent = (up ? '↑ ' : '↓ ') + hhmm(up ? o.rise : o.set); r.textContent = (up ? '↓ ' : '↑ ') + hhmm(up ? o.set : o.rise);
    return o;
  }
  // Intensidad del sol: crece con los kW; la raíz hace que también se noten los cambios con poca producción
  const power = (pv, peak) => Math.sqrt(clamp(Math.max(0, pv || 0) / (peak || 20000)));
  const say = (a, b) => { box.querySelector('b').textContent = a; box.querySelector('.t span').textContent = b; };

  // ---- Datos reales
  let cur = null, s = null, lapse = 0;
  function draw() {
    if (lapse) return;
    layout();
    const t = Date.now(), o = solar(t), d = cur;
    if (!d || !d.ok) { paint(t, .55, 0); say(o.elev > 0 ? 'Cielo de hoy' : 'Noche', d ? 'Sin datos recientes de las placas' : 'Esperando datos'); return; }
    const inv = Math.max(0, d.inv || 0), imp = Math.max(0, d.grid || 0), cover = inv + imp > 0 ? inv / (inv + imp) : 0;
    const q = power(d.pv, d.peak);
    // Con el antivertido, producir poco no significa que esté nublado: si no se compra, el sol está cubriéndolo todo
    const pw = clamp(Math.max(0, d.pv || 0) / ((d.peak || 20000) * Math.max(.08, Math.sin(o.elev * R)))), now = clamp(Math.max(cover, pw));
    s = s === null ? now : s + (now - s) * .4;
    paint(t, o.elev > 0 ? s : 1, q);
    const m = moon(t);
    if (o.elev < -.8 && inv < 30) say(m.name, `${Math.round(m.lit * 100)} % iluminada · sin producción`);
    else if (inv < 30) { const am = t < o.noon; say(o.elev > 8 ? 'Sin producción' : am ? 'Amaneciendo' : 'Atardeciendo', o.elev > 8 ? 'Las placas no están produciendo' : am ? 'Las placas aún no producen' : 'Las placas ya no producen'); }
    else say(cover > .97 ? 'El sol lo cubre todo' : `El sol cubre el ${Math.round(cover * 100)} %`, `Produciendo ${kw(inv)}` + (cover > .97 ? ' · sin comprar' : ` · comprando ${kw(imp)}`));
  }
  // ---- Al tocar el cielo: un día entero en 16 segundos
  function play() {
    if (still) return;
    if (lapse) { cancelAnimationFrame(lapse); lapse = 0; root.classList.remove('lapse'); draw(); return; }
    layout(); root.classList.add('lapse');
    const t0 = Date.now(), p0 = performance.now(), D = 16000;
    const f = p => {
      const k = (p - p0) / D; if (k >= 1) { lapse = 0; root.classList.remove('lapse'); draw(); return; }
      const t = t0 + k * 864e5, o = solar(t), h = (t - o.noon) / 36e5, sun = 1 - .95 * Math.exp(-((h - 1.6) ** 2) / .9);
      const top = Math.sin(solar(o.noon).elev * R), pv = 16000 * Math.max(0, Math.sin(o.elev * R)) / top * (.12 + .88 * sun);
      paint(t, sun, power(pv)); say(hhmm(t), 'Simulación de un día' + (pv > 30 ? ' · ' + kw(pv) : '')); lapse = requestAnimationFrame(f);
    };
    lapse = requestAnimationFrame(f);
  }
  box.onclick = play;
  addEventListener('resize', draw); setInterval(draw, 60000); draw();
  return {set(d) { cur = d; draw(); }, paint, say, layout};
})();
//FIN
const $=id=>document.getElementById(id);const W=v=>v==null?'-':(Math.abs(v)>=1000?(v/1000).toFixed(2).replace('.',',')+'<small>kW</small>':Math.round(v)+'<small>W</small>');
// Transiciones: indicador que se estira hasta la pestaña, salida y entrada en la dirección del cambio y destello dorado
const calm = matchMedia('(prefers-reduced-motion: reduce)'), EASE = 'cubic-bezier(.16,1,.3,1)';
const nav = document.querySelector('nav'), tabBtns = [...nav.querySelectorAll('button')];
const ind = nav.insertBefore(document.createElement('i'), nav.firstChild); ind.className = 'ind';
const fxEl = document.body.appendChild(document.createElement('div')); fxEl.className = 'beam'; fxEl.innerHTML = '<i></i>';
const anim = (el, kf, o) => !calm.matches && el.animate ? el.animate(kf, {easing: EASE, ...o}) : null;
const stop = el => el.getAnimations && el.getAnimations().forEach(a => a.cancel());
function moveInd(slide) {
  const b = nav.querySelector('.on'), n = nav.getBoundingClientRect(), from = ind.getBoundingClientRect();
  const x0 = from.left - n.left - nav.clientLeft, w0 = from.width, x1 = b.offsetLeft, w1 = b.offsetWidth;
  stop(ind);
  ind.style.left = x1 + 'px'; ind.style.width = w1 + 'px';
  if (!slide || !w0) return;
  const l = Math.min(x0, x1), r = Math.max(x0 + w0, x1 + w1);
  anim(ind, [{left: x0 + 'px', width: w0 + 'px', easing: 'cubic-bezier(.5,0,.6,1)'},
    {left: l + 'px', width: r - l + 'px', offset: .35, easing: 'cubic-bezier(.3,1.5,.5,1)'},
    {left: x1 + 'px', width: w1 + 'px'}], {duration: 520, easing: 'linear'});
}
// Las tarjetas entran en cascada
function cascade(box, dir) {
  const items = [...box.children].flatMap(c => c.matches('.grid,.metrics,form') ? [...c.children] : [c]);
  items.forEach((el, i) => { stop(el); anim(el, [{opacity: 0, transform: `translate(${dir * 56}px,${dir ? 10 : 26}px) scale(.95)`}, {opacity: 1, transform: 'none'}],
    {duration: 620, delay: (dir ? 90 : 0) + Math.min(i, 9) * 45, fill: 'backwards'}); });
}
// Las gráficas se dibujan de izquierda a derecha
const reveal = el => { stop(el); anim(el, [{clipPath: 'inset(0 100% 0 0)'}, {clipPath: 'inset(0 0 0 0)'}], {duration: 1000, delay: 120, fill: 'backwards', easing: 'cubic-bezier(.5,0,.2,1)'}); };
function endLeave(s) { stop(s); s.classList.remove('leaving'); s.style.top = ''; }
function switchTab(b) {
  const old = nav.querySelector('.on'), out = $(old.dataset.t), inn = $(b.dataset.t), dir = Math.sign(tabBtns.indexOf(b) - tabBtns.indexOf(old));
  if (!dir) return;
  document.querySelectorAll('.leaving').forEach(s => { endLeave(s); s.classList.add('hide'); });
  const top = out.offsetTop - scrollY;
  old.classList.remove('on'); b.classList.add('on');
  out.classList.add('hide'); inn.classList.remove('hide');
  scrollTo(0, 0);
  moveInd(true);
  if (calm.matches || !out.animate) return;
  // La que sale se queda flotando encima mientras se desvanece: la nueva ya ocupa su sitio
  out.style.top = top + 'px'; out.classList.remove('hide'); out.classList.add('leaving');
  const a = anim(out, [{opacity: 1, transform: 'none'}, {opacity: 0, transform: `translateX(${-dir * 70}px) scale(.97)`}], {duration: 240, easing: 'cubic-bezier(.4,0,1,1)', fill: 'forwards'});
  a.onfinish = () => { out.classList.add('hide'); endLeave(out); };
  cascade(inn, dir);
  const g = fxEl.firstChild; stop(g);
  anim(g, [{transform: `translateX(${dir > 0 ? 260 : -120}%) skewX(-14deg)`, opacity: 0}, {opacity: 1, offset: .3}, {opacity: 1, offset: .6},
    {transform: `translateX(${dir > 0 ? -120 : 260}%) skewX(-14deg)`, opacity: 0}], {duration: 850, easing: 'cubic-bezier(.4,0,.3,1)'});
  const ic = b.querySelector('svg');
  if (ic) anim(ic, [{transform: 'none'}, {transform: 'translateY(-5px) scale(1.25) rotate(' + dir * 10 + 'deg)', offset: .35}, {transform: 'none'}], {duration: 520, easing: 'ease-out'});
}
window.ResizeObserver ? new ResizeObserver(() => moveInd(false)).observe(nav) : addEventListener('resize', () => moveInd(false));
moveInd(false);
tabBtns.forEach(b=>b.onclick=()=>{switchTab(b);if(b.dataset.t=='cf')loadCfg();if(b.dataset.t=='st'){spark();reveal($('spark'));}});cascade($('st'),0);
const post=(u,o)=>fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)}).then(r=>r.json());
let en=true;const H=[];
function spark(){const el=$('spark');if(!el.offsetWidth)return;const w=el.offsetWidth,h=el.offsetHeight,p=4;
 if(H.length<2){el.innerHTML=`<svg><text x="${w/2}" y="${h/2}" text-anchor="middle">Recogiendo datos…</text></svg>`;return;}
 const t0=H[0][0],t1=H[H.length-1][0];let mx=100,mn=0;H.forEach(r=>{mx=Math.max(mx,r[1],r[2],r[3]);mn=Math.min(mn,r[3]);});
 const X=t=>p+(w-2*p)*(t-t0)/Math.max(1,t1-t0),Y=v=>h-14-(h-32)*(v-mn)/(mx-mn);
 const L=(i,c,f)=>{let d=H.map((r,j)=>(j?'L':'M')+X(r[0]).toFixed(1)+' '+Y(r[i]).toFixed(1)).join('');
  return (f?`<path d="${d}L${X(t1)} ${Y(0)}L${X(t0)} ${Y(0)}Z" fill="${f}"/>`:'')+`<path d="${d}" fill="none" stroke="${c}" stroke-width="1.8" stroke-linejoin="round"/>`;};
 el.innerHTML=`<svg><line x1="${p}" x2="${w-p}" y1="${Y(0)}" y2="${Y(0)}" stroke="var(--line)"/>`+L(1,'#e8b84a','rgba(232,184,74,.12)')+L(2,'var(--acc)','rgba(95,174,124,.18)')+L(3,'var(--bad)')
  +`<text x="${p}" y="${h-1}">${Math.round((t1-t0)/60000)} min</text><text x="${w-p}" y="${h-1}" text-anchor="end">ahora</text><text x="${w-p}" y="11" text-anchor="end">${W(mx).replace(/<\/?small>/g,' ')}</text></svg>`;}
addEventListener('resize',spark);
async function tick(){try{const s=await (await fetch('/api/status')).json();en=s.enabled;
 const st=$('state');st.textContent=s.state;st.className='state'+(['SIN DATOS','SOBRETEMPERATURA'].includes(s.state)?' bad':(['DESACTIVADO','MANUAL','SIN SOL'].includes(s.state)?' warn':''));
 $('err').textContent=s.error||'';$('tog').textContent=en?'Desactivar control':'Activar control';
 Sky.set({ok:s.dataOk,pv:s.pvInputW,inv:s.inverterW,grid:s.gridImportW,peak:s.inverterMaxW});
 $('div').innerHTML=W(s.divertedW);const pc=s.capacityW?Math.min(100,100*s.demandW/s.capacityW):0;$('divb').style.width=pc+'%';
 $('divtxt').textContent=s.capacityW?Math.round(pc)+' % de '+Math.round(s.capacityW)+' W en resistencias':'Sin resistencias configuradas';
 $('pv').innerHTML=W(s.pvInputW);$('invtxt').textContent='inversor '+(s.inverterW==null?'-':Math.round(s.inverterW)+' W');
 const g=$('grid');g.innerHTML=W(s.gridImportW);g.className='v '+(s.gridImportW>50?'badc':'good');$('gridtxt').textContent=s.gridImportW>50?'comprando':(s.gridImportW<-50?'vertiendo':'sin comprar');
 $('eday').innerHTML=s.kWhToday.toFixed(2).replace('.',',')+'<small>kWh</small>';$('etot').innerHTML=s.kWhTotal.toFixed(1).replace('.',',')+'<small>kWh</small>';
 let h='';s.duty.forEach((d,i)=>h+=`<tr><td>SSR ${i+1} (L${i+1})</td><td${d>0?' class="on1"':''}>${d.toFixed(1)} %</td></tr>`);s.relay.forEach((r,i)=>{const unused=s.relayKind&&s.relayKind[i]<0&&!r?' (no usado)':'';const why=s.relayWhy&&s.relayWhy[i]?' ('+s.relayWhy[i]+')':'';const hh=s.relayHours?' · '+s.relayHours[i].toFixed(1)+' h hoy':'';const w=s.relayWaitS&&s.relayWaitS[i]&&!r?' · próxima prueba en espera '+Math.round(s.relayWaitS[i]/60)+' min':'';h+=`<tr><td>Relé ${i+1}</td><td>${r?'<span class="on1">ON</span>':'off'}${unused}${why}${unused?'':hh}${w}</td></tr>`;});$('outs').innerHTML=h;
 $('temp').textContent=s.tempC!=null?s.tempC.toFixed(1)+' °C'+(s.overTemp?' (corte)':''):'-';
 $('ph').textContent=s.phaseImportW?s.phaseImportW.map(x=>Math.round(x)).join(' / ')+' W':'-';
 $('cnt').textContent=s.okCount+' / '+s.errCount;$('pmax').textContent=s.inverterMaxW?s.inverterMaxW+' W':'-';
 $('wifi').textContent=s.ip+' ('+s.rssi+' dBm, IP '+(s.ipMode||'')+')'+(s.wifiNode?' · nodo '+s.wifiNode+', canal '+s.wifiCh:'')+(s.wifiOthers?' · otros nodos: '+(s.wifiOthers.length?s.wifiOthers.join(', ')+' dBm':'ninguno'):'');$('fw').textContent=s.fw+(s.bootWhy?' · último arranque: '+s.bootWhy+', hace '+(s.uptime<3600?Math.round(s.uptime/60)+' min':s.uptime<172800?Math.round(s.uptime/3600)+' h':Math.round(s.uptime/86400)+' días'):'');$('signw').style.display=s.signWarning?'block':'none';
 H.push([Date.now(),s.inverterW||0,s.divertedW||0,s.gridImportW||0]);while(H.length&&Date.now()-H[0][0]>15*60000)H.shift();spark();
}catch(e){$('state').textContent='SIN CONEXIÓN';$('state').className='state bad';}}
setInterval(tick,2000);tick();
$('tog').onclick=()=>post('/api/enable',{enabled:!en}).then(tick);
$('mgo').onclick=()=>post('/api/manual',{ch:+$('mch').value,duty:$('mduty').value/100,seconds:+$('msec').value});
$('mstop').onclick=()=>post('/api/manual',{cancel:true});
async function oled(){try{const r=await fetch('/api/screen');if(!r.ok)return;const b=new Uint8Array(await r.arrayBuffer());
 const cv=$('oled'),cx=cv.getContext('2d'),im=cx.createImageData(128,64);
 for(let i=0;i<128*64;i++){const on=b[11+(i>>3)]&(0x80>>(i&7)),p=i*4;im.data[p]=on?120:0;im.data[p+1]=on?200:0;im.data[p+2]=on?255:0;im.data[p+3]=255;}
 cx.putImageData(im,0,0);}catch(e){}}
setInterval(()=>{if(!$('st').classList.contains('hide'))oled()},1000);oled();
$('rb').onclick=()=>{if(confirm('¿Reiniciar KoerSolar?'))post('/api/reboot',{})};
// ---- Configuración
// Campos de cada relé. Tipos: s = lista, h = hora (minutos del día), sec = segundos (se guarda en ms)
const KINDS='0=Otros (luces, cargador…)|1=Bomba o motor|2=Aire acondicionado';
const RLF=i=>{const r='rl.'+i+'.',n='Relé '+(i+1)+': ';return [[r+'enabled',n+'activo','b'],[r+'kind',n+'tipo de carga<small>Al cambiarlo se proponen tiempos adecuados</small>','s:'+KINDS],[r+'priority',n+'prioridad<small>1 = se enciende la primera y se apaga la última</small>','n'],[r+'loadW',n+'consumo (W)','n'],[r+'allowImportW',n+'red tolerada encendida (W)<small>0 = solo con excedente</small>','n'],[r+'winStartMin',n+'usar excedente desde','h'],[r+'winEndMin',n+'hasta<small>Igual que el inicio = todo el día</small>','h'],[r+'minHoursDay',n+'horas mínimas al día<small>0 = sin mínimo. Si no se cumplen con sol, se completan con red en la franja siguiente</small>','n'],[r+'fillStartMin',n+'completar con red desde','h'],[r+'fillEndMin',n+'hasta<small>Por ejemplo 0:00–8:00 (valle). A esta hora empieza el día siguiente de este relé</small>','h'],[r+'onDelayMs',n+'excedente necesario para encender (s)','sec'],[r+'offDelayMs',n+'importación necesaria para apagar (s)','sec'],[r+'minOnMs',n+'mínimo encendido (s)','sec'],[r+'minOffMs',n+'mínimo apagado (s)','sec']];};
// Tiempos propuestos por tipo (s): encender, apagar, mínimo encendido, mínimo apagado
const KDEF={0:[30,20,60,60],1:[60,30,300,300],2:[120,60,600,300]};
const hm=m=>String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
const F=[
['Red WiFi',[['wifiSsid','Nombre de la red (SSID)','t'],['wifiPass','Contraseña WiFi','p'],['hostname','Nombre del equipo (hostname.local)','t'],['staticIp','IP fija<small>Vacío = automática. Si la pones, rellena también la puerta de enlace</small>','t'],['gateway','Puerta de enlace (router)','t'],['netmask','Máscara de red','t'],['dns','DNS<small>Vacío = la puerta de enlace</small>','t'],['adminPass','Contraseña de la web (usuario admin; vacío = sin clave)','p']]],
['Inversor Huawei (Modbus TCP)',[['source','Origen de datos (0 = SDongle o inversor, 1 = SmartLogger)','n'],['inverterIp','IP del SDongle, inversor o SmartLogger','t'],['inverterPort','Puerto','n'],['unitId','Unit ID del inversor<small>SDongle: 1; WiFi interno del inversor: 0; SmartLogger: dirección RS485 del inversor</small>','n'],['meterUnitId','Unit ID del contador<small>Solo SmartLogger: dirección RS485 del contador</small>','n'],['pollMs','Intervalo de lectura (ms)','n'],['gapMs','Pausa entre peticiones (ms)','n'],['invertGridSign','Invertir signo del contador','b'],['readPhases','Leer potencia por fase','b']]],
['Regulación',[['controlEnabled','Control automático activo','b'],['ctrl.exportLimitW','Exportación que permite el antivertido (W)<small>0 = sin excedentes (el derivador sondea). Si el antivertido deja exportar, pon aquí su límite</small>','n'],['ctrl.exportTargetW','Exportación objetivo (W)<small>Solo si la anterior es mayor que 0. Menor que el límite, por ejemplo la mitad</small>','n'],['ctrl.targetImportW','Consigna de importación (W)<small>Solo sin excedentes: se añade carga mientras la red aporte menos que esto</small>','n'],['ctrl.bandW','Banda muerta (W)','n'],['ctrl.rampUpW','Escalón de subida inicial (W)','n'],['ctrl.rampMaxW','Escalón de subida máximo (W)','n'],['ctrl.downGain','Ganancia de bajada (0,2–1,5)','n'],['ctrl.holdBaseMs','Espera tras bajar (ms)','n'],['ctrl.holdMaxMs','Espera máxima (ms)','n'],['ctrl.minPvW','FV mínima para funcionar (W)','n'],['ctrl.inverterMaxW','Potencia máx. inversor (W)','n'],['ctrl.inverterHeadroomPct','Margen inversor saturado (%)','n'],['ctrl.dataTimeoutMs','Corte por falta de datos (ms)','n'],['ctrl.distribution','Reparto (0 = equilibrado, 1 = secuencial)','n'],['ctrl.phaseImportLimitW','Límite de importación por fase (W, 0 = off)','n']]],
['Salidas SSR',[['ssrActiveHigh','SSR activo a nivel alto (requiere reinicio)','b'],['ch.0.enabled','SSR 1 (L1) activo','b'],['ch.0.ratedW','SSR 1 potencia resistencia (W)','n'],['ch.0.maxDuty','SSR 1 modulación máx. (0–1)','n'],['ch.1.enabled','SSR 2 (L2) activo','b'],['ch.1.ratedW','SSR 2 potencia resistencia (W)','n'],['ch.1.maxDuty','SSR 2 modulación máx. (0–1)','n'],['ch.2.enabled','SSR 3 (L3) activo','b'],['ch.2.ratedW','SSR 3 potencia resistencia (W)','n'],['ch.2.maxDuty','SSR 3 modulación máx. (0–1)','n']]],
['Cargas todo/nada (relés)<small> — bombas, aire acondicionado, luces… Nunca en un SSR</small>',[['relayActiveHigh','Relés activos a nivel alto','b']].concat(RLF(0),RLF(1))],
['Temperatura (DS18B20 opcional)',[['tempEnabled','Sensor activo (si falla, corta)','b'],['tempMaxC','Temperatura de corte (°C)','n'],['tempHystC','Histéresis (°C)','n']]],
['Acceso remoto (web propia)',[['remoteEnabled','Enviar el estado a la web remota','b'],['remoteUrl','Dirección de recepción<small>Por ejemplo https://solar.hotelperros.com/api.php</small>','t'],['remoteToken','Clave del equipo<small>La que muestra la web remota al instalarla</small>','p']]],
['MQTT (opcional, Home Assistant)',[['mqttEnabled','MQTT activo','b'],['mqttHost','Servidor','t'],['mqttPort','Puerto','n'],['mqttUser','Usuario','t'],['mqttPass','Contraseña','p'],['mqttTopic','Tema base','t']]]];
const get=(o,p)=>p.split('.').reduce((a,k)=>a==null?a:a[k],o);
const set=(o,p,v)=>{const ks=p.split('.');let a=o;ks.slice(0,-1).forEach((k,i)=>{if(a[k]==null)a[k]=/^\d+$/.test(ks[i+1])?[]:{};a=a[k];});a[ks[ks.length-1]]=v;};
let cfg={};
async function loadCfg(){cfg=await (await fetch('/api/config')).json();let h='';
 F.forEach(([t,fs])=>{h+=`<fieldset><legend>${t}</legend>`;fs.forEach(([p,l,ty])=>{const v=get(cfg,p);
  let inp;
  if(ty=='b')inp=`<input type=checkbox data-p="${p}" data-t="b" ${v?'checked':''}>`;
  else if(ty.startsWith('s:'))inp=`<select data-p="${p}" data-t="s">`+ty.slice(2).split('|').map(o=>{const[k,t]=o.split('=');return `<option value="${k}" ${String(v)==k?'selected':''}>${t}</option>`}).join('')+'</select>';
  else if(ty=='h')inp=`<input type=time data-p="${p}" data-t="h" value="${hm(v||0)}">`;
  else if(ty=='sec')inp=`<input type=number step=1 min=0 data-p="${p}" data-t="sec" value="${v==null?'':Math.round(v/1000)}">`;
  else inp=`<input type="${ty=='p'?'password':(ty=='n'?'number':'text')}" step="any" data-p="${p}" data-t="${ty}" value="${v??''}">`;
  h+=`<label><span>${l}</span>${inp}</label>`;});h+='</fieldset>';});
 const first=!$('f').children.length;$('f').innerHTML=h;if(first)cascade($('f'),1);
 document.querySelectorAll('#f select[data-p$=".kind"]').forEach(sel=>sel.onchange=()=>{const r=sel.dataset.p.replace('kind','');
  ['onDelayMs','offDelayMs','minOnMs','minOffMs'].forEach((k,j)=>{const e=document.querySelector(`#f [data-p="${r+k}"]`);if(e)e.value=KDEF[sel.value][j];});});}
$('save').onclick=async()=>{const o={};document.querySelectorAll('#f input,#f select').forEach(i=>{const t=i.dataset.t;const v=i.value;
  set(o,i.dataset.p,t=='b'?i.checked:t=='n'||t=='s'?Number(v):t=='sec'?Math.round(Number(v)*1000):t=='h'?(v?Number(v.slice(0,2))*60+Number(v.slice(3,5)):0):v);});
 const r=await post('/api/config',o);
 $('saved').textContent=r.saved?(r.reboot?' Guardado. Reiniciando...':' Guardado.'):' Error al guardar';};
</script></body></html>)HTML";
