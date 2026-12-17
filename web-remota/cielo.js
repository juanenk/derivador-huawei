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
