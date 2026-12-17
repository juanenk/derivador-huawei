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
nav .ind{position:absolute;top:4px;bottom:4px;left:0;width:0;border-radius:9px;background:linear-gradient(180deg,rgba(232,184,74,.2),rgba(232,184,74,.07));box-shadow:inset 0 0 0 1px rgba(232,184,74,.32),0 0 18px rgba(232,184,74,.16)}
.leaving{position:absolute;left:16px;right:16px;z-index:2;pointer-events:none}
.beam{position:fixed;inset:0;overflow:hidden;pointer-events:none;z-index:4}
.beam i{position:absolute;top:-10%;bottom:-10%;left:0;width:45%;opacity:0;background:linear-gradient(90deg,transparent,rgba(232,184,74,.05) 25%,rgba(255,222,140,.2) 50%,rgba(232,184,74,.05) 75%,transparent)}
@media (max-width:760px){.hero{grid-template-columns:1fr;gap:10px}.metrics{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media (max-width:600px){main{padding:10px 10px 84px}.card{padding:13px;border-radius:14px}.big{font-size:44px}header h1 small{display:none}
 label{grid-template-columns:1fr;gap:6px}.save{bottom:62px}
 nav{position:fixed;left:0;right:0;bottom:0;z-index:5;border-radius:0;border:0;border-top:1px solid var(--line);background:rgba(13,17,15,.96);padding:6px 4px calc(6px + env(safe-area-inset-bottom));justify-content:space-around}
 nav button{display:flex;flex-direction:column;align-items:center;gap:2px;padding:4px 8px;font-size:11px;flex:1}
 .leaving{left:10px;right:10px}
  nav .ind{top:-1px;bottom:0;border-radius:0 0 14px 14px;background:linear-gradient(180deg,rgba(232,184,74,.26),transparent 80%);box-shadow:inset 0 2px 0 var(--gold)}
 nav svg{display:block;width:22px;height:22px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}}
</style></head><body>
<header><h1><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><circle cx="32" cy="32" r="30" fill="#151b17"/><g stroke="#e8b84a" stroke-width="4" stroke-linecap="round"><path d="M32 6v7M32 51v7M6 32h7M51 32h7M13.6 13.6l5 5M45.4 45.4l5 5M13.6 50.4l5-5M45.4 18.6l5-5"/></g><circle cx="32" cy="32" r="14" fill="#e8b84a"/><path d="M35 21l-9 13h6l-3 10 9-13h-6z" fill="#151b17"/></svg><span>Koer<b>Solar</b> <small>local</small></span></h1>
<nav><button data-t="st" class="on"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.5 1.5M17.5 17.5L19 19M5 19l1.5-1.5M17.5 6.5L19 5"/></svg>Estado</button><button data-t="cf"><svg viewBox="0 0 24 24"><path d="M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12M20 18h0"/><circle cx="16" cy="6" r="2"/><circle cx="10" cy="12" r="2"/><circle cx="18" cy="18" r="2"/></svg>Ajustes</button><button data-t="mn"><svg viewBox="0 0 24 24"><path d="M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.6 2.6-2.4-.6-.6-2.4z"/></svg>Pruebas</button></nav></header>
<main>
<section id="st">
 <div class="top"><span id="state" class="state">...</span><span id="err" style="color:var(--bad)"></span><button id="tog" class="btn sec">...</button></div>
 <div id="signw" class="alert">El contador marca inyección sin sol: probablemente el signo está invertido. Revisa «Invertir signo del contador».</div>
 <div class="card hero"><div><div class="k">Sobrante aprovechado ahora</div><div class="big" id="div">-</div><div class="bar"><i id="divb"></i></div><div class="mut" id="divtxt" style="margin-top:8px"></div></div>
  <div><div class="spark" id="spark"></div><div class="legend"><span style="--c:var(--gold)">Inversor</span><span style="--c:var(--acc)">Resistencias</span><span style="--c:var(--bad)">Red</span><span id="sspan"></span></div></div></div>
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
 el.innerHTML=`<svg><line x1="${p}" x2="${w-p}" y1="${Y(0)}" y2="${Y(0)}" stroke="var(--line)"/>`+L(1,'var(--gold)','rgba(232,184,74,.12)')+L(2,'var(--acc)','rgba(95,174,124,.18)')+L(3,'var(--bad)')
  +`<text x="${p}" y="${h-1}">${Math.round((t1-t0)/60000)} min</text><text x="${w-p}" y="${h-1}" text-anchor="end">ahora</text><text x="${w-p}" y="11" text-anchor="end">${W(mx).replace(/<\/?small>/g,' ')}</text></svg>`;}
addEventListener('resize',spark);
async function tick(){try{const s=await (await fetch('/api/status')).json();en=s.enabled;
 const st=$('state');st.textContent=s.state;st.className='state'+(['SIN DATOS','SOBRETEMPERATURA'].includes(s.state)?' bad':(['DESACTIVADO','MANUAL','SIN SOL'].includes(s.state)?' warn':''));
 $('err').textContent=s.error||'';$('tog').textContent=en?'Desactivar control':'Activar control';
 $('div').innerHTML=W(s.divertedW);const pc=s.capacityW?Math.min(100,100*s.demandW/s.capacityW):0;$('divb').style.width=pc+'%';
 $('divtxt').textContent=s.capacityW?Math.round(pc)+' % de '+Math.round(s.capacityW)+' W en resistencias':'Sin resistencias configuradas';
 $('pv').innerHTML=W(s.pvInputW);$('invtxt').textContent='inversor '+(s.inverterW==null?'-':Math.round(s.inverterW)+' W');
 const g=$('grid');g.innerHTML=W(s.gridImportW);g.className='v '+(s.gridImportW>50?'badc':'good');$('gridtxt').textContent=s.gridImportW>50?'comprando':(s.gridImportW<-50?'vertiendo':'sin comprar');
 $('eday').innerHTML=s.kWhToday.toFixed(2).replace('.',',')+'<small>kWh</small>';$('etot').innerHTML=s.kWhTotal.toFixed(1).replace('.',',')+'<small>kWh</small>';
 let h='';s.duty.forEach((d,i)=>h+=`<tr><td>SSR ${i+1} (L${i+1})</td><td${d>0?' class="on1"':''}>${d.toFixed(1)} %</td></tr>`);s.relay.forEach((r,i)=>{const unused=s.relayKind&&s.relayKind[i]<0&&!r?' (no usado)':'';const why=s.relayWhy&&s.relayWhy[i]?' ('+s.relayWhy[i]+')':'';const hh=s.relayHours?' · '+s.relayHours[i].toFixed(1)+' h hoy':'';const w=s.relayWaitS&&s.relayWaitS[i]&&!r?' · próxima prueba en espera '+Math.round(s.relayWaitS[i]/60)+' min':'';h+=`<tr><td>Relé ${i+1}</td><td>${r?'<span class="on1">ON</span>':'off'}${unused}${why}${unused?'':hh}${w}</td></tr>`;});$('outs').innerHTML=h;
 $('temp').textContent=s.tempC!=null?s.tempC.toFixed(1)+' °C'+(s.overTemp?' (corte)':''):'-';
 $('ph').textContent=s.phaseImportW?s.phaseImportW.map(x=>Math.round(x)).join(' / ')+' W':'-';
 $('cnt').textContent=s.okCount+' / '+s.errCount;$('pmax').textContent=s.inverterMaxW?s.inverterMaxW+' W':'-';
 $('wifi').textContent=s.ip+' ('+s.rssi+' dBm, IP '+(s.ipMode||'')+')';$('fw').textContent=s.fw;$('signw').style.display=s.signWarning?'block':'none';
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
