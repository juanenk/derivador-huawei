// web_page.h - Página web embebida
#pragma once
#include <pgmspace.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>KoerSolar</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Ccircle cx='32' cy='32' r='30' fill='%231d2320'/%3E%3Cg stroke='%23f5b82e' stroke-width='4' stroke-linecap='round'%3E%3Cpath d='M32 6v7M32 51v7M6 32h7M51 32h7M13.6 13.6l5 5M45.4 45.4l5 5M13.6 50.4l5-5M45.4 18.6l5-5'/%3E%3C/g%3E%3Ccircle cx='32' cy='32' r='14' fill='%23f5b82e'/%3E%3Cpath d='M35 21l-9 13h6l-3 10 9-13h-6z' fill='%231d2320'/%3E%3C/svg%3E">
<meta name="theme-color" content="#1d2320">
<style>
:root{--bg:#f4f5f2;--card:#fff;--ink:#1d2320;--mut:#6b736e;--acc:#2f7d4f;--warn:#b5651d;--bad:#b23a3a;--line:#e1e4df}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--ink)}
header{display:flex;justify-content:space-between;align-items:center;padding:14px 18px;background:var(--ink);color:#fff}
header h1{font-size:18px;margin:0;font-weight:700;display:flex;align-items:center;gap:10px;letter-spacing:.01em}header h1 svg{width:30px;height:30px}header h1 b{color:#f5b82e}header h1 small{font-weight:400;color:#9aa39d;font-size:12px}
#oled{image-rendering:pixelated;width:256px;max-width:100%;background:#000;border-radius:6px;border:6px solid #111}nav button{background:none;border:0;color:#cfd6d1;font:inherit;margin-left:14px;cursor:pointer}
nav button.on{color:#fff;border-bottom:2px solid #8fd1a8}
main{max-width:980px;margin:0 auto;padding:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px}
.k{color:var(--mut);font-size:12px;text-transform:uppercase;letter-spacing:.04em}.v{font-size:26px;font-weight:600;font-variant-numeric:tabular-nums}
.v small{font-size:14px;color:var(--mut);font-weight:400}
.state{display:inline-block;padding:3px 10px;border-radius:99px;background:#e6f2ea;color:var(--acc);font-weight:600;font-size:13px}
.state.bad{background:#f6e3e3;color:var(--bad)}.state.warn{background:#f7ecdf;color:var(--warn)}
.bar{height:10px;background:#eceee9;border-radius:6px;overflow:hidden;margin-top:6px}.bar i{display:block;height:100%;background:var(--acc)}
.alert{padding:10px 12px;border-radius:8px;background:#f7ecdf;color:#6b3b0e;margin:10px 0;display:none}
fieldset{border:1px solid var(--line);border-radius:10px;background:var(--card);margin:0 0 12px;padding:12px 14px}
legend{font-weight:600;padding:0 6px}label{display:grid;grid-template-columns:1fr 160px;gap:10px;align-items:center;margin:6px 0}
label span small{display:block;color:var(--mut);font-size:12px}
input,select{font:inherit;padding:6px 8px;border:1px solid #c9cec8;border-radius:6px;width:100%}input[type=checkbox]{width:auto;justify-self:start}
.btn{background:var(--acc);color:#fff;border:0;border-radius:8px;padding:9px 16px;font:inherit;font-weight:600;cursor:pointer}
.btn.sec{background:#e4e7e2;color:var(--ink)}.btn.bad{background:var(--bad)}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.hide{display:none}
table{width:100%;border-collapse:collapse}td{padding:4px 0;border-bottom:1px solid var(--line)}td:last-child{text-align:right;font-variant-numeric:tabular-nums}
</style></head><body>
<header><h1><svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><circle cx="32" cy="32" r="30" fill="#1d2320"/><g stroke="#f5b82e" stroke-width="4" stroke-linecap="round"><path d="M32 6v7M32 51v7M6 32h7M51 32h7M13.6 13.6l5 5M45.4 45.4l5 5M13.6 50.4l5-5M45.4 18.6l5-5"/></g><circle cx="32" cy="32" r="14" fill="#f5b82e"/><path d="M35 21l-9 13h6l-3 10 9-13h-6z" fill="#1d2320"/></svg><span>Koer<b>Solar</b> <small>derivador de excedentes</small></span></h1>
<nav><button data-t="st" class="on">Estado</button><button data-t="cf">Configuración</button><button data-t="mn">Pruebas</button></nav></header>
<main>
<section id="st">
 <div class="row" style="justify-content:space-between;margin-bottom:12px">
  <div><span id="state" class="state">...</span> <span id="err" style="color:var(--bad);margin-left:8px"></span></div>
  <button id="tog" class="btn sec">...</button></div>
 <div id="signw" class="alert">El contador marca inyección sin sol: probablemente el signo está invertido. Revisa «Invertir signo del contador».</div>
 <div class="grid">
  <div class="card"><div class="k">Red (importación +)</div><div class="v" id="grid">-</div></div>
  <div class="card"><div class="k">Producción FV (CC)</div><div class="v" id="pv">-</div></div>
  <div class="card"><div class="k">Salida inversor (CA)</div><div class="v" id="inv">-</div></div>
  <div class="card"><div class="k">Derivando ahora</div><div class="v" id="div">-</div><div class="bar"><i id="divb" style="width:0"></i></div></div>
 </div>
 <div class="grid" style="margin-top:12px">
  <div class="card"><div class="k">Salidas</div><table id="outs"></table></div>
  <div class="card"><div class="k">Energía aprovechada</div><table>
   <tr><td>Hoy</td><td id="eday">-</td></tr><tr><td>Total</td><td id="etot">-</td></tr>
   <tr><td>Temperatura</td><td id="temp">-</td></tr><tr><td>Fases (importación)</td><td id="ph">-</td></tr></table></div>
  <div class="card"><div class="k">Pantalla</div><canvas id="oled" width="128" height="64"></canvas></div>
  <div class="card"><div class="k">Comunicación</div><table>
   <tr><td>Lecturas OK / error</td><td id="cnt">-</td></tr><tr><td>Pmax inversor</td><td id="pmax">-</td></tr>
   <tr><td>WiFi</td><td id="wifi">-</td></tr><tr><td>Firmware</td><td id="fw">-</td></tr></table></div>
 </div>
</section>

<section id="cf" class="hide"><form id="f"></form>
 <div class="row"><button class="btn" id="save">Guardar</button><span id="saved"></span></div></section>

<section id="mn" class="hide"><div class="card">
 <p>Fuerza una salida durante un tiempo para comprobar el cableado (máx. 10 min). La sobretemperatura sigue protegiendo. <b>Ojo:</b> en modo manual el antivertido sigue mandando, pero lo forzado puede importar de la red.</p>
 <div class="row"><select id="mch" style="width:auto"><option value="0">SSR 1 (L1)</option><option value="1">SSR 2 (L2)</option><option value="2">SSR 3 (L3)</option><option value="3">Relé 1</option><option value="4">Relé 2</option></select>
 <input id="mduty" type="number" min="0" max="100" value="50" style="width:90px"> %
 <input id="msec" type="number" min="5" max="600" value="60" style="width:90px"> s
 <button class="btn" id="mgo">Forzar</button><button class="btn sec" id="mstop">Volver a automático</button>
 <button class="btn bad" id="rb">Reiniciar</button></div></div></section>
</main>
<script>
const $=id=>document.getElementById(id);const W=v=>v==null?'-':(Math.abs(v)>=1000?(v/1000).toFixed(2)+' <small>kW</small>':Math.round(v)+' <small>W</small>');
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('on',x==b));
 ['st','cf','mn'].forEach(s=>$(s).classList.toggle('hide',s!=b.dataset.t));if(b.dataset.t=='cf')loadCfg();});
const post=(u,o)=>fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)}).then(r=>r.json());
let en=true;
async function tick(){try{const s=await (await fetch('/api/status')).json();en=s.enabled;
 const st=$('state');st.textContent=s.state;st.className='state'+(['SIN DATOS','SOBRETEMPERATURA'].includes(s.state)?' bad':(['DESACTIVADO','MANUAL','SIN SOL'].includes(s.state)?' warn':''));
 $('err').textContent=s.error||'';$('tog').textContent=en?'Desactivar':'Activar';
 $('grid').innerHTML=W(s.gridImportW);$('pv').innerHTML=W(s.pvInputW);$('inv').innerHTML=W(s.inverterW);$('div').innerHTML=W(s.divertedW);
 $('divb').style.width=(s.capacityW?Math.min(100,100*s.demandW/s.capacityW):0)+'%';
 let h='';s.duty.forEach((d,i)=>h+=`<tr><td>SSR ${i+1} (L${i+1})</td><td>${d.toFixed(1)} %</td></tr>`);s.relay.forEach((r,i)=>{const unused=s.relayKind&&s.relayKind[i]<0&&!r?' (no usado)':'';const why=s.relayWhy&&s.relayWhy[i]?' ('+s.relayWhy[i]+')':'';const hh=s.relayHours?' · '+s.relayHours[i].toFixed(1)+' h hoy':'';const w=s.relayWaitS&&s.relayWaitS[i]&&!r?' · próxima prueba en espera '+Math.round(s.relayWaitS[i]/60)+' min':'';h+=`<tr><td>Relé ${i+1}</td><td>${r?'ON':'off'}${unused}${why}${unused?'':hh}${w}</td></tr>`;});$('outs').innerHTML=h;
 $('eday').textContent=s.kWhToday.toFixed(2)+' kWh';$('etot').textContent=s.kWhTotal.toFixed(1)+' kWh';
 $('temp').textContent=s.tempC!=null?s.tempC.toFixed(1)+' °C'+(s.overTemp?' (corte)':''):'-';
 $('ph').textContent=s.phaseImportW?s.phaseImportW.map(x=>Math.round(x)).join(' / ')+' W':'-';
 $('cnt').textContent=s.okCount+' / '+s.errCount;$('pmax').textContent=s.inverterMaxW?s.inverterMaxW+' W':'-';
 $('wifi').textContent=s.ip+' ('+s.rssi+' dBm, IP '+(s.ipMode||'')+')';$('fw').textContent=s.fw;$('signw').style.display=s.signWarning?'block':'none';
}catch(e){$('state').textContent='SIN CONEXIÓN';}}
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
 $('f').innerHTML=h;
 document.querySelectorAll('#f select[data-p$=".kind"]').forEach(sel=>sel.onchange=()=>{const r=sel.dataset.p.replace('kind','');
  ['onDelayMs','offDelayMs','minOnMs','minOffMs'].forEach((k,j)=>{const e=document.querySelector(`#f [data-p="${r+k}"]`);if(e)e.value=KDEF[sel.value][j];});});}
$('save').onclick=async()=>{const o={};document.querySelectorAll('#f input,#f select').forEach(i=>{const t=i.dataset.t;const v=i.value;
  set(o,i.dataset.p,t=='b'?i.checked:t=='n'||t=='s'?Number(v):t=='sec'?Math.round(Number(v)*1000):t=='h'?(v?Number(v.slice(0,2))*60+Number(v.slice(3,5)):0):v);});
 const r=await post('/api/config',o);
 $('saved').textContent=r.saved?(r.reboot?' Guardado. Reiniciando...':' Guardado.'):' Error al guardar';};
</script></body></html>)HTML";
