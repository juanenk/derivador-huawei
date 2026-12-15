// app.js - Panel de KoerSolar remoto
'use strict';
const $ = id => document.getElementById(id);
const CSRF = document.querySelector('meta[name=csrf]').content;
const nf = (v, d = 0) => Number(v).toLocaleString('es-ES', {minimumFractionDigits: d, maximumFractionDigits: d});
const W = w => Math.abs(w) >= 1000 ? nf(w / 1000, 2) + ' kW' : nf(w) + ' W';
const kWh = v => nf(v, 2) + ' kWh';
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
let tab = 'now';
document.querySelectorAll('.tabs button').forEach(b => b.onclick = () => {
  document.querySelectorAll('.tabs button').forEach(x => x.classList.toggle('on', x === b));
  document.querySelectorAll('main > section').forEach(s => s.classList.toggle('hide', s.id !== b.dataset.t));
  tab = b.dataset.t;
  if (tab === 'now') refresh();
  if (tab === 'day') loadDay();
  if (tab === 'month') loadEnergy('month');
  if (tab === 'year') loadEnergy('year');
});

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
  else { tog.textContent = d.enabled ? 'Desactivar control' : 'Activar control'; tog.className = 'btn ' + (d.enabled ? 'sec' : ''); tog.disabled = !s.online; }

  $('grid').textContent = d.dataOk ? W(Math.abs(d.gridImportW)) : '-';
  $('gridtxt').textContent = !d.dataOk ? '' : d.gridImportW > 20 ? 'comprando' : d.gridImportW < -20 ? 'saliendo a la red' : 'equilibrado';
  $('grid').style.color = d.dataOk && d.gridImportW > 20 ? 'var(--bad)' : '';
  $('pv').textContent = d.dataOk ? W(d.pvInputW) : '-';
  $('invtxt').textContent = d.dataOk ? 'inversor: ' + W(d.inverterW) : '';
  $('div').textContent = W(d.divertedW);
  $('divb').style.width = (d.capacityW > 0 ? Math.min(100, 100 * d.divertedW / d.capacityW) : 0) + '%';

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
  $('wifi').textContent = `${d.ip || '-'} (${d.rssi} dBm)`;
  // Enlace a la web de la placa con la IP que tiene ahora (solo funciona conectado a su misma WiFi)
  const ipOk = typeof d.ip === 'string' && /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.test(d.ip) && d.ip !== '0.0.0.0';
  $('local').classList.toggle('hide', !ipOk);
  $('localno').classList.toggle('hide', ipOk);
  if (ipOk) { $('local').href = `http://${d.ip}/`; $('local').title = `http://${d.ip}/ — solo desde la misma WiFi que KoerSolar`; }
  $('fw').textContent = d.fw;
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
  const steps = 5;
  for (let i = 0; i <= steps; i++) {
    const v = ymin + (ymax - ymin) * i / steps, y = pad.t + (h - pad.t - pad.b) * (1 - i / steps);
    svgEl('line', {x1: pad.l, x2: w - pad.r, y1: y, y2: y, stroke: v === 0 ? '#9aa39d' : '#e1e4df'}, svg);
    svgEl('text', {x: pad.l - 6, y: y + 4, 'text-anchor': 'end'}, svg).textContent = nf(v, Math.abs(ymax - ymin) < 5 ? 1 : 0);
  }
  svgEl('text', {x: pad.l - 6, y: pad.t - 8, 'text-anchor': 'end'}, svg).textContent = unit;
}
function legend(el, items) { el.innerHTML = items.map(([t, c]) => `<span style="--c:var(${c})">${t}</span>`).join(''); }

// Día: líneas en kW cada minuto
async function loadDay() {
  const dsel = $('dsel');
  if (!dsel.value) dsel.value = new Date().toLocaleDateString('sv-SE');
  const r = await api('day&d=' + dsel.value);
  const el = $('dchart'); el.innerHTML = '';
  const w = el.clientWidth || 800, h = el.clientHeight || 300, pad = {l: 44, r: 10, t: 22, b: 24};
  const svg = svgEl('svg', {viewBox: `0 0 ${w} ${h}`}, el);
  const pts = r.points;
  const hasPh = pts.some(p => p[5]);
  let ymax = 0.5, ymin = 0;
  pts.forEach(p => { ymax = Math.max(ymax, p[1] / 1000, p[2] / 1000, p[3] / 1000); ymin = Math.min(ymin, p[1] / 1000); });
  ymax = niceMax(ymax); ymin = ymin < 0 ? -niceMax(-ymin) : 0;
  axes(svg, w, h, pad, ymin, ymax, 'kW');
  const X = t => pad.l + (w - pad.l - pad.r) * t / r.secs, Y = v => pad.t + (h - pad.t - pad.b) * (ymax - v) / (ymax - ymin);
  for (let hh = 0; hh <= 24; hh += 3) svgEl('text', {x: X(hh * 3600), y: h - 6, 'text-anchor': 'middle'}, svg).textContent = hh + 'h';
  const line = (idx, color, f = v => v) => {
    let d = '', prev = -1e9;
    pts.forEach(p => { const v = f(p[idx]); if (v === null) return; d += (p[0] - prev > 180 ? 'M' : 'L') + X(p[0]).toFixed(1) + ',' + Y(v / 1000).toFixed(1); prev = p[0]; });
    svgEl('path', {d, fill: 'none', stroke: `var(${color})`, 'stroke-width': 1.6, 'stroke-linejoin': 'round'}, svg);
  };
  line(2, '--c-inv'); line(3, '--c-div'); line(1, '--c-grid');
  legend($('dleg'), [['Producción del inversor', '--c-inv'], ['A las resistencias', '--c-div'], ['Red (+ compra, − sale)', '--c-grid']]);
  totals($('dtot'), r.total);
  if (!pts.length) svgEl('text', {x: w / 2, y: h / 2, 'text-anchor': 'middle'}, svg).textContent = 'Sin datos este día';
}

// Mes y año: barras de energía
async function loadEnergy(p) {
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
      svgEl('title', {}, rect).textContent = `${x.label}: ${nf(x[k], 2)} kWh`;
    });
    if (r.rows.length <= 12 || i % 2 === 0) svgEl('text', {x: x0 + slot * 0.4, y: h - 6, 'text-anchor': 'middle'}, svg).textContent = x.label;
  });
  legend($(p === 'month' ? 'mleg' : 'yleg'), [['Producción', '--c-inv'], ['A las resistencias', '--c-div'], ['Comprado', '--c-grid'], ['Salido a la red', '--c-exp']]);
  totals($(p === 'month' ? 'mtot' : 'ytot'), r.total);
}

function totals(el, t) {
  let h = `<tr><td>Producido por el inversor</td><td>${kWh(t.inv)}</td></tr>
    <tr><td>Aprovechado en resistencias</td><td>${kWh(t.div)}</td></tr>
    <tr><td>Comprado a la red</td><td>${kWh(t.imp)}</td></tr>
    <tr><td>Salido a la red (no se paga)</td><td>${kWh(t.exp)}</td></tr>`;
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
window.addEventListener('resize', () => { if (tab === 'day') loadDay(); if (tab === 'month') loadEnergy('month'); if (tab === 'year') loadEnergy('year'); });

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
