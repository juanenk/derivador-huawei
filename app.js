// app.js - Panel de KoerSolar remoto
'use strict';
const $ = id => document.getElementById(id);
const CSRF = document.querySelector('meta[name=csrf]').content;
const nf = (v, d = 0) => Number(v).toLocaleString('es-ES', {minimumFractionDigits: d, maximumFractionDigits: d});
const W = w => Math.abs(w) >= 1000 ? nf(w / 1000, 2) + ' kW' : nf(w) + ' W';
const kWh = v => nf(v, 2) + ' kWh';
const eur = v => nf(v, 2) + ' €';
let price = 0;
const esc = s => String(s).replace(/[&<>"']/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'}[c]));
const fmtTime = ts => new Date(ts * 1000).toLocaleString('es-ES', {day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit'});
const dur = s => s < 90 ? s + ' s' : s < 5400 ? Math.round(s / 60) + ' min' : s < 172800 ? nf(s / 3600, 1) + ' h' : nf(s / 86400, 1) + ' días';

async function api(q, body) {
  const opt = body === undefined ? {} : {method: 'POST', headers: {'Content-Type': 'application/json', 'X-CSRF': CSRF}, body: JSON.stringify(body)};
  const r = await fetch('api.php?a=' + q, opt);
  if (r.status === 401) { location.reload(); throw new Error('sin sesión'); }
  return r.json();
}

// ------------------------------------------------------------------ pestañas
// Transiciones: indicador que se estira hasta la pestaña, salida y entrada en la dirección del cambio y destello dorado
const calm = matchMedia('(prefers-reduced-motion: reduce)'), EASE = 'cubic-bezier(.16,1,.3,1)';
const nav = document.querySelector('.tabs'), tabBtns = [...nav.querySelectorAll('button')];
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

let tab = 'now';
tabBtns.forEach(b => b.onclick = () => {
  switchTab(b);
  tab = b.dataset.t;
  if (tab === 'now') { refresh(); reveal($('spark')); }
  if (tab === 'day') loadDay();
  if (tab === 'month') loadEnergy('month');
  if (tab === 'year') loadEnergy('year');
});
cascade($('now'), 0);

// ------------------------------------------------------------------ ahora
let last = null;
async function refresh() {
  let s;
  try { s = await api('status'); } catch (e) { return; }
  last = s;
  const d = s.d;
  const on = $('online');
  if (!d) { on.textContent = 'Esperando el primer envío'; on.className = 'pill off'; return; }
  on.textContent = s.online ? 'En línea' : 'Sin conexión';
  on.className = 'pill ' + (s.online ? '' : 'bad');
  $('age').textContent = s.online ? '' : 'último dato hace ' + dur(s.ageS) + ' (' + fmtTime(s.ts) + ')';
  const st = $('state');
  st.textContent = d.state;
  st.className = 'pill ' + (['SIN DATOS', 'SOBRETEMPERATURA'].includes(d.state) ? 'bad' : ['DESACTIVADO', 'SIN SOL', 'MANUAL'].includes(d.state) ? 'off' : '');
  $('err').textContent = d.error ? 'Lectura del inversor: ' + d.error : '';
  $('err').classList.toggle('hide', !d.error);

  const pend = s.pending;
  const tog = $('tog');
  if (pend) { tog.textContent = 'Enviando: ' + (pend.enabled ? 'activar' : 'desactivar') + '…'; tog.disabled = true; }
  else { tog.textContent = d.enabled ? 'Desactivar control' : 'Activar control'; tog.className = 'btn sec'; tog.disabled = !s.online; }

  Sky.set({ok: s.online && d.dataOk, pv: d.pvInputW, inv: d.inverterW, grid: d.gridImportW, peak: d.inverterMaxW});
  $('grid').textContent = d.dataOk ? W(Math.abs(d.gridImportW)) : '-';
  $('gridtxt').textContent = !d.dataOk ? '' : d.gridImportW > 20 ? 'comprando' : d.gridImportW < -20 ? 'saliendo a la red' : 'sin comprar';
  $('grid').className = 'v ' + (!d.dataOk ? '' : d.gridImportW > 20 ? 'badc' : 'good');
  $('pv').textContent = d.dataOk ? W(d.pvInputW) : '-';
  $('invtxt').textContent = d.dataOk ? 'inversor: ' + W(d.inverterW) : '';
  const big = Math.abs(d.divertedW) >= 1000 ? [nf(d.divertedW / 1000, 2), 'kW'] : [nf(d.divertedW), 'W'];
  $('div').innerHTML = esc(big[0]) + '<small>' + big[1] + '</small>';
  const pct = d.capacityW > 0 ? Math.min(100, 100 * d.divertedW / d.capacityW) : 0;
  $('divb').style.width = pct + '%';
  $('divtxt').textContent = d.capacityW > 0 ? `${nf(pct)} % de ${W(d.capacityW)} en resistencias` : 'Sin resistencias configuradas';
  $('tdivb').textContent = kWh(s.today.div);
  $('tdivtxt').textContent = 'producido ' + kWh(s.today.inv);
  price = s.price || 0;
  if (document.activeElement !== $('price')) $('price').value = price ? price : '';
  if (price > 0) { $('save').textContent = eur(s.today.div * price); $('savetxt').textContent = 'este mes ' + eur(s.month.div * price); }
  else { $('save').textContent = '-'; $('savetxt').innerHTML = '<a href="#" id="gocfg">pon el precio en Ajustes</a>'; $('gocfg').onclick = e => { e.preventDefault(); document.querySelector('[data-t=cfg]').click(); }; }
  if (!spark.t || Date.now() - spark.t > 60000) loadSpark();

  $('tdiv').textContent = kWh(s.today.div); $('timp').textContent = kWh(s.today.imp);
  $('texp').textContent = kWh(s.today.exp); $('tinv').textContent = kWh(s.today.inv);
  $('phases').innerHTML = d.phaseImportW ? d.phaseImportW.map((w, k) => `<tr><td>L${k + 1}</td><td>${w > 0 ? '+' : ''}${esc(W(w))}</td></tr>`).join('')
    : '<tr><td class="mut">Sin datos por fase</td><td></td></tr>';
  $('outs').innerHTML = (d.duty || []).map((v, k) => `<tr><td>SSR ${k + 1}</td><td>${nf(v)} %</td></tr>`).join('')
    + (d.relay || []).map((v, k) => {
      if (d.relayKind && d.relayKind[k] < 0 && !v) return `<tr><td>Relé ${k + 1}</td><td>off (no usado)</td></tr>`;
      const why = d.relayWhy && d.relayWhy[k] ? ` (${d.relayWhy[k]})` : '';
      const hrs = d.relayHours ? ` · ${d.relayHours[k].toFixed(1)} h hoy` : '';
      return `<tr><td>Relé ${k + 1}</td><td>${v ? 'ON' : 'off'}${why}${hrs}</td></tr>`;
    }).join('');
  $('wifi').textContent = `${d.ip || '-'} (${d.rssi} dBm)` + (d.wifiNode ? ` · nodo ${d.wifiNode}, canal ${d.wifiCh}` : '')
    + (Array.isArray(d.wifiOthers) ? ` · otros nodos: ${d.wifiOthers.length ? d.wifiOthers.join(', ') + ' dBm' : 'ninguno'}` : '');
  // Enlace a la web de la placa con la IP que tiene ahora (solo funciona conectado a su misma WiFi)
  const ipOk = typeof d.ip === 'string' && /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.test(d.ip) && d.ip !== '0.0.0.0';
  $('local').classList.toggle('hide', !ipOk);
  $('localno').classList.toggle('hide', ipOk);
  if (ipOk) { $('local').href = `http://${d.ip}/`; $('local').title = `http://${d.ip}/ — solo desde la misma WiFi que KoerSolar`; }
  const up = d.uptime || 0;
  $('fw').textContent = d.fw + (d.bootWhy ? ` · último arranque: ${d.bootWhy}, hace ${up < 3600 ? Math.round(up / 60) + ' min' : up < 172800 ? Math.round(up / 3600) + ' h' : Math.round(up / 86400) + ' días'}` : '');
  $('up').textContent = dur(d.uptime);
  $('temp').textContent = d.tempC !== undefined ? nf(d.tempC, 1) + ' °C' : '-';
  $('events').innerHTML = s.events.map(e => `<tr><td>${esc(e.text)}</td><td>${fmtTime(e.ts)}</td></tr>`).join('') || '<tr><td class="mut">Nada todavía</td><td></td></tr>';
  drawOled(d.screen);
}

function drawOled(b64) {
  const cv = $('oled'), cx = cv.getContext('2d');
  const im = cx.createImageData(128, 64);
  const bin = b64 ? atob(b64) : '';
  for (let i = 0; i < 128 * 64; i++) {
    const on = bin.length > (i >> 3) && (bin.charCodeAt(i >> 3) & (0x80 >> (i & 7)));
    const p = i * 4;
    im.data[p] = on ? 120 : 0; im.data[p + 1] = on ? 200 : 0; im.data[p + 2] = on ? 255 : 0; im.data[p + 3] = 255;
  }
  cx.putImageData(im, 0, 0);
}

// Mini gráfica de las últimas 3 horas
const spark = {t: 0};
async function loadSpark() {
  spark.t = Date.now();
  let r; try { r = await api('day&d=' + new Date().toLocaleDateString('sv-SE')); } catch (e) { return; }
  const el = $('spark'); el.innerHTML = '';
  const w = el.clientWidth || 400, h = el.clientHeight || 120, pad = {l: 4, r: 4, t: 8, b: 16};
  const svg = svgEl('svg', {viewBox: `0 0 ${w} ${h}`}, el);
  const now = (Date.now() - new Date().setHours(0, 0, 0, 0)) / 1000, za = Math.max(0, now - 3 * 3600), zb = Math.max(now, za + 3600);
  const pts = r.points.filter(p => p[0] >= za);
  let ymax = 0.5, ymin = 0;
  pts.forEach(p => { ymax = Math.max(ymax, p[1] / 1000, p[2] / 1000, p[3] / 1000); ymin = Math.min(ymin, p[1] / 1000); });
  const X = t => pad.l + (w - pad.l - pad.r) * (t - za) / (zb - za), Y = v => pad.t + (h - pad.t - pad.b) * (ymax - v) / (ymax - ymin);
  svgEl('line', {x1: pad.l, x2: w - pad.r, y1: Y(0), y2: Y(0), stroke: 'var(--line)'}, svg);
  for (let t = Math.ceil(za / 3600) * 3600; t <= zb; t += 3600) svgEl('text', {x: X(t), y: h - 2, 'text-anchor': 'middle'}, svg).textContent = (t / 3600 % 24) + 'h';
  [[2, '--c-inv'], [3, '--c-div'], [1, '--c-grid']].forEach(([i, c]) => {
    let d = '', prev = -1e9;
    pts.forEach(p => { d += (p[0] - prev >= 180 ? 'M' : 'L') + X(p[0]).toFixed(1) + ',' + Y(p[i] / 1000).toFixed(1); prev = p[0]; });
    svgEl('path', {d, fill: 'none', stroke: `var(${c})`, 'stroke-width': 2, 'stroke-linejoin': 'round', 'stroke-linecap': 'round'}, svg);
  });
  if (!pts.length) svgEl('text', {x: w / 2, y: h / 2, 'text-anchor': 'middle'}, svg).textContent = 'Sin datos en las últimas 3 h';
  legend($('sleg'), [['Producción', '--c-inv'], ['Resistencias', '--c-div'], ['Red', '--c-grid']]);
}

$('psave').onclick = async () => {
  const v = parseFloat(String($('price').value).replace(',', '.'));
  const r = await api('price', {price: isNaN(v) ? -1 : v});
  $('pricemsg').textContent = r.ok ? 'Guardado.' : (r.error || 'Error');
  $('pricemsg').className = r.ok ? 'mut' : 'err';
  if (r.ok) refresh();
};

$('tog').onclick = async () => {
  if (!last || !last.d) return;
  const en = !last.d.enabled;
  if (!confirm(en ? '¿Activar el control automático? KoerSolar empezará a encender las resistencias cuando sobre energía.'
    : '¿Desactivar el control automático? Las resistencias se apagarán.')) return;
  const r = await api('command', {enabled: en});
  if (!r.ok) alert(r.error || 'No se pudo enviar');
  refresh();
};
setInterval(() => { if (tab === 'now' && !document.hidden) refresh(); }, 5000);
refresh();

// ------------------------------------------------------------------ gráficas (SVG sin librerías)
const NS = 'http://www.w3.org/2000/svg';
function svgEl(tag, attrs, parent) {
  const e = document.createElementNS(NS, tag);
  for (const k in attrs) e.setAttribute(k, attrs[k]);
  if (parent) parent.appendChild(e);
  return e;
}
function niceMax(v) { if (v <= 0) return 1; const p = Math.pow(10, Math.floor(Math.log10(v))); for (const m of [1, 2, 2.5, 5, 10]) if (m * p >= v) return m * p; return 10 * p; }
function axes(svg, w, h, pad, ymin, ymax, unit) {
  // Rayas en valores redondos (0,5 · 1 · 2 · 2,5 · 5 ...), con el 0 siempre incluido
  const step = niceMax((ymax - ymin) / 5), dec = step % 1 ? 1 : 0;
  for (let v = Math.ceil(ymin / step - 1e-9) * step; v <= ymax + 1e-9; v += step) {
    const y = pad.t + (h - pad.t - pad.b) * (ymax - v) / (ymax - ymin), z = Math.abs(v) < 1e-9;
    svgEl('line', {x1: pad.l, x2: w - pad.r, y1: y, y2: y, stroke: z ? 'var(--mut)' : 'var(--line)'}, svg);
    svgEl('text', {x: pad.l - 6, y: y + 4, 'text-anchor': 'end'}, svg).textContent = nf(z ? 0 : v, dec);
  }
  svgEl('text', {x: pad.l - 6, y: pad.t - 8, 'text-anchor': 'end'}, svg).textContent = unit;
}
function legend(el, items) { el.innerHTML = items.map(([t, c]) => `<span style="--c:var(${c})">${t}</span>`).join(''); }

// Día: líneas en kW cada minuto, con zoom por tramo horario
let dayR = null, dayZ = [0, 86400];   // tramo visible en segundos desde las 0:00 (se conserva al cambiar de día)
const hm = s => { s = Math.round(s / 60); return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0'); };

async function loadDay() {
  const dsel = $('dsel');
  if (!dsel.value) dsel.value = new Date().toLocaleDateString('sv-SE');
  dayR = await api('day&d=' + dsel.value);
  drawDay();
  reveal($('dchart'));
}

function setZoom(a, b) {
  const max = dayR ? dayR.secs : 86400;
  a = Math.max(0, Math.min(a, max)); b = Math.max(0, Math.min(b, max));
  if (b - a < 1800) { const c = (a + b) / 2; a = Math.max(0, c - 900); b = Math.min(max, a + 1800); a = b - 1800; }
  dayZ = [a, b];
  drawDay();
}

// Botones de tramo
document.querySelectorAll('[data-z]').forEach(b => b.onclick = () => {
  const z = b.dataset.z, pts = dayR ? dayR.points : [];
  if (z === 'all') return setZoom(0, dayR ? dayR.secs : 86400);
  if (z === 'sun') {
    const sun = pts.filter(p => p[2] > 30);
    if (!sun.length) return setZoom(8 * 3600, 18 * 3600);
    return setZoom(Math.floor((sun[0][0] - 1800) / 3600) * 3600, Math.ceil((sun[sun.length - 1][0] + 1800) / 3600) * 3600);
  }
  if (z === 'last') { const t = pts.length ? pts[pts.length - 1][0] + 60 : 86400; return setZoom(t - 3 * 3600, t); }
  if (z === 'in') { const c = (dayZ[0] + dayZ[1]) / 2, w = (dayZ[1] - dayZ[0]) / 4; return setZoom(c - w, c + w); }
  if (z === 'out') { const c = (dayZ[0] + dayZ[1]) / 2, w = dayZ[1] - dayZ[0]; return setZoom(c - w, c + w); }
  if (z === 'left' || z === 'right') { const w = dayZ[1] - dayZ[0], s = (z === 'left' ? -1 : 1) * w / 2; const a = Math.max(0, Math.min(dayZ[0] + s, (dayR ? dayR.secs : 86400) - w)); return setZoom(a, a + w); }
});
(() => {
  const opts = Array.from({length: 25}, (_, i) => `<option value="${i}">${i}:00</option>`).join('');
  $('zfrom').innerHTML = opts; $('zto').innerHTML = opts;
  const ch = () => { let a = +$('zfrom').value, b = +$('zto').value; if (b <= a) b = Math.min(24, a + 1); setZoom(a * 3600, b * 3600); };
  $('zfrom').onchange = ch; $('zto').onchange = ch;
})();

// Agrupa los puntos de un minuto [s, red, inversor, resistencias, ...] en tramos de `step` segundos
// Tramos seguidos: si faltan 2 minutos o más, la línea se corta
function runs(points) {
  const out = []; let prev = -1e9;
  points.forEach(p => { if (p[0] - prev >= 180) out.push([]); out[out.length - 1].push(p); prev = p[0]; });
  return out;
}

function binDay(points, step) {
  const m = new Map();
  for (const p of points) {
    const t = Math.floor(p[0] / step) * step; let o = m.get(t);
    if (!o) m.set(t, o = {t, n: 0, at: 0, grid: 0, inv: 0, div: 0});
    o.n++; o.at += p[0] + 30; o.grid += p[1]; o.inv += p[2]; o.div += p[3];
  }
  return [...m.values()].map(o => {
    o.at /= o.n;   // centro de los minutos con datos
    o.grid /= o.n; o.inv = Math.max(0, o.inv / o.n); o.div /= o.n;
    o.load = Math.max(0, o.inv + o.grid); o.self = Math.min(o.inv, o.load);
    return o;
  });
}

// Reparto de la producción y del consumo, como en la web de Huawei
function flows(el, t, title) {
  const self = Math.max(0, t.inv - t.exp), load = self + t.imp;
  const bar = (name, total, a, b) => {
    const pa = total > 0 ? a[1] / total * 100 : 0, pb = total > 0 ? 100 - pa : 0;
    return `<div class="flow"><div class="fh"><span>${name}</span><b>${nf(total, 2)} <small>kWh</small></b></div>
      <div class="fv"><div style="--c:var(${a[2]})"><b>${nf(a[1], 2)}</b><span>${a[0]}</span></div><div style="--c:var(${b[2]})"><b>${nf(b[1], 2)}</b><span>${b[0]}</span></div></div>
      <div class="fbar" role="img" aria-label="${a[0]} ${nf(pa, 1)} %, ${b[0]} ${nf(pb, 1)} %"><i style="width:${pa}%;--c:var(${a[2]})"></i><i style="width:${pb}%;--c:var(${b[2]})"></i></div>
      <div class="fp"><span>${nf(pa, 1)} %</span><span>${nf(pb, 1)} %</span></div></div>`;
  };
  el.innerHTML = (title ? `<div class="k">${title}</div>` : '') + '<div class="flows">'
    + bar('Producción FV', t.inv, ['Consumida', self, '--c-inv'], ['A la red', t.exp, '--c-out'])
    + bar('Consumo', load, ['Desde el sol', self, '--c-inv'], ['Desde la red', t.imp, '--c-grid']) + '</div>';
}

function drawDay() {
  if (!dayR) return;
  const r = dayR, [za, zb] = dayZ, narrow = innerWidth < 600;
  const el = $('dchart'); el.innerHTML = '';
  const w = el.clientWidth || 800, h = el.clientHeight || 300, pad = {l: narrow ? 34 : 44, r: 8, t: 22, b: 24};
  const svg = svgEl('svg', {viewBox: `0 0 ${w} ${h}`}, el);
  // Como Huawei: medias de 5 minutos; al ampliar a 4 h o menos, minuto a minuto
  const bin = zb - za <= 4 * 3600 ? 60 : 300, segsAll = runs(r.points).map(q => binDay(q, bin)), bins = segsAll.flat();
  const near = p => p.t >= za - bin && p.t <= zb, segs = segsAll.map(q => q.filter(near)).filter(q => q.length);
  const sel = bins.filter(p => p.t >= za && p.t < zb);
  let ymax = 0.5; const ymin = 0;
  sel.forEach(p => { ymax = Math.max(ymax, p.load / 1000, p.inv / 1000, p.div / 1000); });
  const ys = niceMax(ymax / 5); ymax = Math.ceil(ymax / ys - 1e-9) * ys;   // ajustado: 11 kW -> 12,5 y no 20
  axes(svg, w, h, pad, ymin, ymax, 'kW');
  const pw = w - pad.l - pad.r;
  const X = t => pad.l + pw * (t - za) / (zb - za), Y = v => pad.t + (h - pad.t - pad.b) * (ymax - v) / (ymax - ymin);
  // Marcas de hora: un paso que deje ~60 px entre etiquetas
  const span = zb - za, step = [600, 900, 1800, 3600, 7200, 10800, 21600].find(s => pw / (span / s) >= (narrow ? 48 : 60)) || 21600;
  for (let t = Math.ceil(za / step) * step; t <= zb; t += step) {
    svgEl('line', {x1: X(t), x2: X(t), y1: pad.t, y2: h - pad.b, stroke: 'var(--line2)'}, svg);
    svgEl('text', {x: X(t), y: h - 6, 'text-anchor': 'middle'}, svg).textContent = t % 3600 ? hm(t) : (t / 3600) + 'h';
  }
  const defs = svgEl('defs', {}, svg), clip = svgEl('clipPath', {id: 'dclip'}, defs);
  svgEl('rect', {x: pad.l, y: 0, width: pw, height: h}, clip);
  const hasDiv = sel.some(p => p.div > 0);
  const series = [['load', '--c-grid', 'Consumo total', .28], ['inv', '--c-out', 'Salida de FV', 0], ['self', '--c-inv', 'Consumo fotovoltaico', .38]];
  if (hasDiv) series.push(['div', '--c-div', 'A las resistencias', .3]);
  series.forEach(([k, c, , op]) => {
    // h0: un tramo de un solo punto se ve como un punto
    const L = s => s.map((p, i) => (i ? 'L' : 'M') + X(p.at).toFixed(1) + ',' + Y(p[k] / 1000).toFixed(1)).join('') + (s.length > 1 ? '' : 'h0');
    if (op) {
      const g = svgEl('linearGradient', {id: 'dg-' + k, x1: 0, x2: 0, y1: 0, y2: 1}, defs);
      svgEl('stop', {offset: 0, 'stop-color': `var(${c})`, 'stop-opacity': op}, g);
      svgEl('stop', {offset: 1, 'stop-color': `var(${c})`, 'stop-opacity': .02}, g);
      svgEl('path', {d: segs.map(s => L(s) + `L${X(s[s.length - 1].at).toFixed(1)},${Y(0)}L${X(s[0].at).toFixed(1)},${Y(0)}Z`).join(''), fill: `url(#dg-${k})`, 'clip-path': 'url(#dclip)'}, svg);
    }
    svgEl('path', {d: segs.map(L).join(''), fill: 'none', stroke: `var(${c})`, 'stroke-width': k === 'inv' ? 2.6 : 1.7, 'stroke-linejoin': 'round', 'stroke-linecap': sel.length < 2 || segs.some(s => s.length < 2) ? 'round' : 'butt', 'clip-path': 'url(#dclip)'}, svg);
  });
  if (!sel.length) svgEl('text', {x: pad.l + pw / 2, y: h / 2, 'text-anchor': 'middle'}, svg).textContent = r.points.length ? 'Sin datos en este tramo' : 'Sin datos este día';
  legend($('dleg'), series.map(([, c, t]) => [t, c]));

  // Controles de tramo
  const full = za <= 0 && zb >= r.secs;
  $('zfrom').value = Math.floor(za / 3600); $('zto').value = Math.ceil(zb / 3600);
  document.querySelectorAll('[data-z=left],[data-z=right]').forEach(b => b.disabled = full);
  $('zinfo').textContent = full ? 'Arrastra sobre la gráfica para ampliar un tramo; toca para ver los valores.' : `Viendo de ${hm(za)} a ${hm(zb)}`;

  // Barras de reparto: las del tramo visible o, si se ve todo, las del día
  let e = r.total;
  if (!full) {
    e = {inv: 0, div: 0, imp: 0, exp: 0};
    binDay(r.points.filter(p => p[0] >= za && p[0] < zb), 300).forEach(p => {
      const k = p.n / 60000; e.inv += p.inv * k; e.div += p.div * k; e.imp += Math.max(0, p.grid) * k; e.exp += Math.max(0, -p.grid) * k;
    });
  }
  flows($('dflow'), e, full ? '' : `Entre ${hm(za)} y ${hm(zb)} (aprox.)`);
  totals($('dtot'), r.total);

  // Interacción: tocar = valores; arrastrar en horizontal = ampliar ese tramo
  const cur = svgEl('line', {y1: pad.t, y2: h - pad.b, stroke: 'var(--ink)', 'stroke-dasharray': '3 3', visibility: 'hidden'}, svg);
  const band = svgEl('rect', {y: pad.t, height: h - pad.t - pad.b, fill: 'rgba(232,184,74,.15)', visibility: 'hidden'}, svg);
  const tip = $('dtip');
  const tAt = ev => { const b = svg.getBoundingClientRect(); const x = (ev.clientX - b.left) * w / b.width; return {x, t: za + (x - pad.l) / pw * (zb - za)}; };
  const show = ev => {
    const {t} = tAt(ev);
    if (!sel.length || t < za || t > zb) { tip.classList.add('hide'); cur.setAttribute('visibility', 'hidden'); return; }
    const mid = p => p.at;
    let best = sel[0]; for (const p of sel) if (Math.abs(mid(p) - t) < Math.abs(mid(best) - t)) best = p;
    if (Math.abs(mid(best) - t) > 300) { tip.classList.add('hide'); cur.setAttribute('visibility', 'hidden'); return; }
    const x = X(mid(best)); cur.setAttribute('x1', x); cur.setAttribute('x2', x); cur.setAttribute('visibility', 'visible');
    const row = (c, t, v) => `<br><i style="--c:var(${c})"></i>${t} ${W(v)}`;
    tip.innerHTML = `<b>${hm(best.t)}${bin > 60 ? ' – ' + hm(best.t + bin) : ''}</b>` + row('--c-grid', 'Consumo total', best.load)
      + row('--c-inv', 'Consumo FV', best.self) + row('--c-out', 'Salida FV', best.inv)
      + (best.div > 0 ? row('--c-div', 'Resistencias', best.div) : '') + `<br>Red: ${best.grid >= 0 ? 'compra ' + W(best.grid) : 'sale ' + W(-best.grid)}`;
    tip.classList.remove('hide');
    const b = el.getBoundingClientRect(), px = x * b.width / w, tw = tip.offsetWidth;
    tip.style.left = Math.max(0, Math.min(b.width - tw, px + (px > b.width / 2 ? -tw - 10 : 10))) + 'px';
  };
  let drag = null;
  svg.onpointerdown = ev => { drag = {x0: tAt(ev).x, id: ev.pointerId, moved: false}; };
  svg.onpointermove = ev => {
    if (drag && ev.pointerId === drag.id) {
      const x = tAt(ev).x;
      if (Math.abs(x - drag.x0) > 8) {
        if (!drag.moved) { drag.moved = true; try { svg.setPointerCapture(ev.pointerId); } catch (e) {} }
        const a = Math.max(pad.l, Math.min(x, drag.x0)), b = Math.min(w - pad.r, Math.max(x, drag.x0));
        band.setAttribute('x', a); band.setAttribute('width', b - a); band.setAttribute('visibility', 'visible');
        tip.classList.add('hide'); return;
      }
    }
    if (ev.pointerType === 'mouse' || drag) show(ev);
  };
  svg.onpointerup = ev => {
    if (!drag) return;
    const d = drag; drag = null;
    if (d.moved) {
      const x = tAt(ev).x, T = px => za + (px - pad.l) / pw * (zb - za);
      return setZoom(T(Math.min(x, d.x0)), T(Math.max(x, d.x0)));
    }
    show(ev);
  };
  svg.onpointercancel = () => { drag = null; band.setAttribute('visibility', 'hidden'); };
  svg.onpointerleave = ev => { if (ev.pointerType === 'mouse' && !drag) { tip.classList.add('hide'); cur.setAttribute('visibility', 'hidden'); } };
  svg.ondblclick = () => setZoom(0, r.secs);
}

// Mes y año: barras de energía
async function loadEnergy(p, still) {
  const sel = p === 'month' ? $('msel') : $('ysel');
  if (!sel.value) sel.value = p === 'month' ? new Date().toLocaleDateString('sv-SE').slice(0, 7) : new Date().getFullYear();
  const r = await api(`energy&p=${p}&d=${sel.value}`);
  const el = $(p === 'month' ? 'mchart' : 'ychart'); el.innerHTML = '';
  const w = el.clientWidth || 800, h = el.clientHeight || 300, pad = {l: 44, r: 10, t: 22, b: 24};
  const svg = svgEl('svg', {viewBox: `0 0 ${w} ${h}`}, el);
  const ser = [['inv', '--c-inv'], ['div', '--c-div'], ['imp', '--c-grid'], ['exp', '--c-exp']];
  const ymax = niceMax(Math.max(0.5, ...r.rows.flatMap(x => ser.map(([k]) => x[k]))));
  axes(svg, w, h, pad, 0, ymax, 'kWh');
  const slot = (w - pad.l - pad.r) / r.rows.length, bw = Math.max(1.5, slot * 0.8 / ser.length);
  const Y = v => pad.t + (h - pad.t - pad.b) * (1 - v / ymax);
  r.rows.forEach((x, i) => {
    const x0 = pad.l + slot * i + slot * 0.1;
    ser.forEach(([k, c], j) => {
      const y = Y(x[k]);
      const rect = svgEl('rect', {x: x0 + j * bw, y, width: bw - 0.5, height: Math.max(0, Y(0) - y), fill: `var(${c})`, rx: 1}, svg);
      if (!still) { rect.style.transformBox = 'fill-box'; rect.style.transformOrigin = 'bottom'; anim(rect, [{transform: 'scaleY(0)'}, {transform: 'none'}], {duration: 700, delay: 120 + i * 400 / r.rows.length + j * 30, fill: 'backwards'}); }
      svgEl('title', {}, rect).textContent = `${x.label}: ${nf(x[k], 2)} kWh`;
    });
    if (r.rows.length <= 12 || i % 2 === 0) svgEl('text', {x: x0 + slot * 0.4, y: h - 6, 'text-anchor': 'middle'}, svg).textContent = x.label;
  });
  legend($(p === 'month' ? 'mleg' : 'yleg'), [['Producción', '--c-inv'], ['A las resistencias', '--c-div'], ['Comprado', '--c-grid'], ['Salido a la red', '--c-exp']]);
  flows($(p === 'month' ? 'mflow' : 'yflow'), r.total);
  totals($(p === 'month' ? 'mtot' : 'ytot'), r.total);
}

function totals(el, t) {
  let h = `<tr><td>Producido por el inversor</td><td>${kWh(t.inv)}</td></tr>
    <tr><td>Consumo total</td><td>${kWh(Math.max(0, t.inv - t.exp) + t.imp)}</td></tr>
    <tr><td>Aprovechado en resistencias</td><td>${kWh(t.div)}</td></tr>
    <tr><td>Comprado a la red</td><td>${kWh(t.imp)}</td></tr>
    <tr><td>Salido a la red (no se paga)</td><td>${kWh(t.exp)}</td></tr>`;
  if (price > 0) h += `<tr><td>Ahorro por lo aprovechado</td><td class="goldc">${eur(t.div * price)}</td></tr>`;
  if (t.phHours > 0) h += `<tr><td>Comprado si el contador no sumara las fases<br><span class="mut">medido durante ${nf(t.phHours, 1)} h</span></td><td>${kWh(t.phimp)}</td></tr>`;
  el.innerHTML = h;
}

document.querySelectorAll('[data-nav]').forEach(b => b.onclick = () => {
  const n = +b.dataset.nav;
  if (tab === 'day') { const d = new Date($('dsel').value + 'T12:00'); d.setDate(d.getDate() + n); $('dsel').value = d.toLocaleDateString('sv-SE'); loadDay(); }
  if (tab === 'month') { const [y, m] = $('msel').value.split('-').map(Number); const d = new Date(y, m - 1 + n, 1); $('msel').value = d.toLocaleDateString('sv-SE').slice(0, 7); loadEnergy('month'); }
  if (tab === 'year') { $('ysel').value = +$('ysel').value + n; loadEnergy('year'); }
});
$('dsel').onchange = loadDay;
$('msel').onchange = () => loadEnergy('month');
$('ysel').onchange = () => loadEnergy('year');
window.addEventListener('resize', () => { if (tab === 'now') loadSpark(); if (tab === 'day') drawDay(); if (tab === 'month') loadEnergy('month', true); if (tab === 'year') loadEnergy('year', true); });

// ------------------------------------------------------------------ ajustes
$('newtok').onclick = async () => {
  if (!confirm('KoerSolar dejará de enviar datos hasta que pongas la clave nueva en su configuración. ¿Seguir?')) return;
  const r = await api('token', {});
  $('tokout').textContent = r.ok ? r.token : (r.error || 'Error');
};
$('pchg').onclick = async () => {
  const r = await api('password', {old: $('pold').value, new: $('pnew').value});
  $('pmsg').textContent = r.ok ? 'Cambiada.' : (r.error || 'Error');
  $('pmsg').className = r.ok ? '' : 'err';
  if (r.ok) { $('pold').value = ''; $('pnew').value = ''; }
};
