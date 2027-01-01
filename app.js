const $ = (s, e = document) => e.querySelector(s), $$ = (s, e = document) => [...e.querySelectorAll(s)];
const still = matchMedia('(prefers-reduced-motion: reduce)').matches;

// Reproductor común: lista de pasos, avance solo mientras se ve, y pausa en cuanto alguien elige un paso.
function player(list, playBtn, zone, show, ms) {
  let steps = [], at = 0, playing = !still, seen = false, timer;
  const tick = () => { clearTimeout(timer); if (playing && seen) timer = setTimeout(() => go((at + 1) % steps.length), ms); };
  function go(i) {
    const prev = at; at = i;
    $$('button', list).forEach((b, k) => k === i ? b.setAttribute('aria-current', 'step') : b.removeAttribute('aria-current'));
    show(steps[i], i, prev); tick();
  }
  const label = () => playBtn.textContent = playing ? 'Pausar' : 'Reproducir';
  playBtn.onclick = () => { playing = !playing; label(); playing ? go((at + 1) % steps.length) : tick(); };
  new IntersectionObserver(e => { seen = e[0].isIntersecting; tick(); }, { threshold: .25 }).observe(zone);
  label();
  return s => {
    steps = s; at = 0;
    list.replaceChildren(...s.map((x, i) => {
      const li = document.createElement('li'), b = document.createElement('button');
      b.type = 'button'; b.innerHTML = `<b>${x.t}</b><span>${x.d}</span>`;
      b.onclick = () => { playing = false; label(); go(i); };
      li.append(b); return li;
    }));
    go(0);
  };
}
function tabs(group, pick) {
  const all = $$('[role=tab]', group);
  const sel = b => {
    all.forEach(x => { x.setAttribute('aria-selected', x === b); x.tabIndex = x === b ? 0 : -1; });
    document.getElementById(b.getAttribute('aria-controls')).setAttribute('aria-labelledby', b.id);
    pick(b);
  };
  all.forEach((b, i) => {
    b.onclick = () => sel(b);
    b.onkeydown = e => {
      const d = { ArrowRight: 1, ArrowLeft: -1 }[e.key];
      if (d) { const n = all[(i + d + all.length) % all.length]; n.focus(); sel(n); }
    };
  });
}

// ── Dónde va cada archivo ──
let nsp = 'oot-prueba202.nsp';
const board = $('#board'), tray = $('#tray');
const ways = {
  easy: () => [
    { t: 'Descarga gondog.nro', d: 'Es el único archivo que necesitas.', tray: ['gondog.nro'], out: 'Conecta la SD o la consola a la PC.' },
    { t: 'Ponlo en switch/gondog', d: 'Si la carpeta gondog no existe, créala.', fly: ['gondog.nro'], hot: ['gondog'], out: 'Debe quedar: switch/gondog/gondog.nro' },
    { t: 'Ve a la Switch y ábrelo', d: 'En el menú homebrew, con Wi-Fi y con Zelda cerrado.', on: ['gondog.nro'], hot: ['gondog.nro'], out: 'Listo. No hay que copiar nada más: lo demás lo hace la app.' },
  ],
  hand: () => [
    { t: 'Descarga los tres archivos', d: 'El .nsp, game.ini y settings.ini, de la misma versión.', tray: ['nsp', 'game.ini', 'settings.ini'], out: 'No mezcles archivos de versiones distintas.' },
    { t: 'Copia el .nsp a install', d: 'Puede ir en cualquier carpeta; esta es la de siempre.', tray: ['nsp', 'game.ini', 'settings.ini'], fly: ['nsp'], hot: ['install'], out: 'Debe quedar: switch/ounce2nx/install/' },
    { t: 'Instálalo en la consola', d: 'Con tu instalador de NSP, encima del que tienes. No desinstales el juego.', tray: ['game.ini', 'settings.ini'], on: ['nsp'], hot: ['nsp'], out: 'Hazlo antes de copiar los .ini.' },
    { t: 'Copia los dos .ini a oot-test', d: 'Reemplaza los que ya están. Lo demás no se toca.', tray: ['game.ini', 'settings.ini'], fly: ['game.ini', 'settings.ini'], on: ['nsp'], hot: ['oot-test'], out: 'Debe quedar: switch/ounce2nx/games/oot-test/' },
    { t: 'Abre el juego', d: 'Desde el menú HOME, como siempre.', on: ['nsp', 'game.ini', 'settings.ini'], out: 'Listo.' },
  ],
};
const nameOf = f => f === 'nsp' ? nsp : f, slot = f => $(`[data-slot="${f}"]`);
let run = 0;
function chip(f) { const c = document.createElement('span'); c.className = 'chip'; c.textContent = nameOf(f); return c; }
function showFiles(s) {
  const id = ++run;
  $$('.fly', board).forEach(x => x.remove());
  $$('.row', board).forEach(r => r.classList.remove('hot', 'on'));
  (s.on || []).forEach(f => slot(f).classList.add('on'));
  (s.hot || []).forEach(h => ($(`[data-dir="${h}"]`) || slot(h)).classList.add('hot'));
  const fly = s.fly || [], here = [...new Set([...(s.tray || []), ...fly])];
  const chips = Object.fromEntries(here.map(f => [f, chip(f)]));
  tray.replaceChildren(...Object.values(chips));
  $('#result').textContent = s.out;
  fly.forEach((f, i) => {
    const c = chips[f], to = slot(f);
    if (still) { c.remove(); to.classList.add('on'); return; }
    const B = board.getBoundingClientRect(), a = c.getBoundingClientRect(), b = to.getBoundingClientRect(), g = chip(f);
    const indent = parseFloat(getComputedStyle(to).paddingLeft);
    g.classList.add('fly'); g.style.left = a.left - B.left + 'px'; g.style.top = a.top - B.top + 'px';
    const dx = b.left + indent - a.left, dy = b.top - a.top;
    const m = g.animate([{ transform: 'none' }, { transform: `translate(${dx * .4}px,${dy * .3 - 24}px) scale(1.08)`, offset: .4 }, { transform: `translate(${dx}px,${dy}px) scale(.9)` }],
      { duration: 1100, delay: 500 + i * 350, easing: 'cubic-bezier(.5,0,.2,1)', fill: 'both' });
    board.append(g); c.style.opacity = .25;
    m.onfinish = () => { g.remove(); if (id === run) to.classList.add('on'); };
  });
}
const setFiles = player($('#fsteps'), $('#fplay'), board, showFiles, 4200);
let way = 'easy';
function pickWay(w) { way = w; $$('.tree [data-way]').forEach(r => r.hidden = r.dataset.way !== w); setFiles(ways[w]()); }
tabs($('.files .tabs'), b => pickWay(b.dataset.way));
pickWay('easy');

// ── La app ──
const flows = {
  v: { steps: [
    { t: 'Abre GonDog', d: 'Si hay algo nuevo te avisa. Elige <b>Ver</b>.', a: 1 },
    { t: 'Mira qué trae', d: 'La recomendada sale primero. Presiona A en <b>Actualizar</b> o <b>Instalar</b>.', a: 1 },
    { t: 'Confirma', d: 'Se guarda la versión que tenías y tus partidas no se tocan.', a: 1 },
    { t: 'Lista', d: 'Pulsa <b>Preparar</b> para hacer lo que falta.' } ] },
  t: { warn: '¿Ya habías comprimido? Si faltan las texturas y el suelo, GonDog lo dice: suelta solo los archivos 3 y 4 de tu romfs.o2n-image original en la página que te indica la Switch.', steps: [
    { t: 'Entra a Preparar', d: 'Pulsa <b>Preparar todo</b>. Hace solo lo que te falte.', a: 1 },
    { t: 'Confirma', d: 'Guarda antes en tu PC una copia de <b>romfs.o2n-image</b>: comprimir no se deshace desde la app.', a: 1 },
    { t: 'Déjala trabajar', d: 'Los shaders son lo más largo: alrededor de hora y media y ya puedes jugar. Conecta el cargador. Puedes pausar y luego sigue donde quedó.' },
    { t: 'Listo', d: 'Dentro de Zelda, pulsa <b>+</b> y <b>−</b> a la vez y elige <b>Aventura</b>.' } ] },
  r: { warn: 'Hazlo antes de volver a jugar: solo se guardan los registros de las dos últimas partidas.', steps: [
    { t: 'Di qué pasó', d: 'Entra a <b>Reportar</b> y elige lo que más se parezca.', a: 1 },
    { t: 'Di dónde', d: 'Es opcional, pero ayuda mucho.', a: 1 },
    { t: 'Crea el reporte', d: 'Junta los registros y ajustes. No lleva nada personal.', a: 1 },
    { t: 'Bájalo al celular', d: 'Con el mismo Wi-Fi, escanea el QR y envía el archivo.' } ] },
};
const screen = $('#screen'), view = document.createElement('div'); view.className = 'view'; screen.append(view);
let flow = 'v';
const setApp = player($('#asteps'), $('#aplay'), screen, (s, i) => {
  $$('img', view).forEach((m, k) => m.classList.toggle('on', k === i));
  const a = $('#btna'); a.classList.remove('push'); void a.offsetWidth; if (s.a) a.classList.add('push');
}, 4000);
function pickApp(f) {
  flow = f;
  view.replaceChildren(...flows[f].steps.map((s, i) => { const m = new Image(1280, 720); m.src = `img/${f}${i + 1}.webp`; m.alt = 'Pantalla de GonDog: ' + s.t; return m; }));
  const w = $('#awarn'); w.hidden = !flows[f].warn; w.textContent = flows[f].warn || '';
  setApp(flows[f].steps);
}
tabs($('.app .tabs'), b => pickApp(b.dataset.app));
pickApp('v');

// ── El menú del juego: + y − a la vez ──
const sections = [['', ['Calidad', 'Ajustes finos']], ['Imagen', ['Resolución', 'Nitidez', 'Fluidez', 'Tope de Fluidez']], ['Paisaje', ['Objetos', 'Árboles', 'Plantas', 'Plantas lejanas', 'Hojas y pasto', 'Sombra de hojas', 'Niebla']]];
// Cada valor lleva las flechas que tiene en el juego: < si hay uno antes, > si hay uno después.
const looks = {
  Aventura: { Calidad: '<Aventura>', 'Ajustes finos': '<Abiertos', Resolución: '<Según la zona>', Nitidez: '<Media>', Fluidez: 'No>', 'Tope de Fluidez': '30>', Objetos: '<Máxima', Árboles: '<Máxima', Plantas: '<Todas', 'Plantas lejanas': '<Simples>', 'Hojas y pasto': 'Completo>', 'Sombra de hojas': '<Sí', Niebla: '<Poca>' },
  Medio: { Calidad: '<Medio>', 'Ajustes finos': '<Abiertos', Resolución: '<Según la zona>', Nitidez: '<Media>', Fluidez: 'No>', 'Tope de Fluidez': '30>', Objetos: '<Portátil>', Árboles: '<Lejos>', Plantas: '<Medias>', 'Plantas lejanas': '<Automática', 'Hojas y pasto': '<Menos>', 'Sombra de hojas': 'No>', Niebla: '<Poca>' },
};
function qmenu(q) {
  $('#qmenu').hidden = !q; if (!q) return;
  const row = n => { const v = looks[q][n]; return `<div class="${n === 'Calidad' ? 'sel' : n.startsWith('Tope') ? 'off' : ''}"><span>${n}</span><i></i><u class="l${v[0] === '<' ? '' : ' no'}"></u><b>${v.replace(/[<>]/g, '')}</b><u class="${v.endsWith('>') ? '' : 'no'}"></u></div>`; };
  $('#qmenu').innerHTML = '<header><span>Portátil</span><b>Gráficos</b><span></span></header>' + sections.map(([t, r]) => (t ? `<h4>${t}</h4>` : '') + r.map(row).join('')).join('') + '<footer><b>B</b> Cerrar y guardar</footer>';
}
const press = (...ids) => ids.forEach(i => { const e = $(i); e.classList.remove('push'); void e.offsetWidth; e.classList.add('push'); });
let qtimer;
player($('#qsteps'), $('#qplay'), $('#qscreen'), s => {
  clearTimeout(qtimer);
  $$('#qcon .push').forEach(e => e.classList.remove('push'));
  qmenu(s.from); $('#qhint').textContent = s.hint;
  if (s.press) press(...s.press);
  if (s.to !== undefined) still ? qmenu(s.to) : qtimer = setTimeout(() => qmenu(s.to), 1100);
}, 4200)([
  { t: 'Entra a tu partida', d: 'El menú funciona dentro del juego, no en el HOME.', hint: 'Estás jugando' },
  { t: 'Pulsa + y − a la vez', d: 'Los dos <b>juntos</b>: el − está a la izquierda y el + a la derecha.', press: ['#btnminus', '#btnplus'], to: 'Medio', hint: '+ y − juntos' },
  { t: 'Elige la calidad', d: 'Cruceta: arriba y abajo cambia de fila; <b>izquierda y derecha</b> cambia el valor. Se nota al momento.', from: 'Medio', press: ['#qpad i:nth-child(4)'], to: 'Aventura', hint: 'Cruceta a la derecha' },
  { t: 'Cierra con B', d: 'O con + y − otra vez. Queda guardado para la próxima.', from: 'Aventura', press: ['#btnb'], to: '', hint: 'B, y a jugar' },
]);

// ── Enlaces a lo último publicado; si GitHub no responde quedan los escritos en la página ──
fetch('https://api.github.com/repos/sthifen/Oot-GonDog/releases?per_page=20').then(r => r.ok ? r.json() : Promise.reject()).then(rs => {
  rs = rs.filter(r => !r.draft && !r.prerelease).sort((a, b) => b.published_at.localeCompare(a.published_at));
  const has = (r, n) => r.assets.find(a => n === 'nsp' ? a.name.endsWith('.nsp') : a.name === n);
  const old = r => /versi[oó]n vieja|no la uses/i.test(r.body || '');
  const port = rs.find(r => !old(r) && has(r, 'nsp') && has(r, 'game.ini') && has(r, 'settings.ini')), app = rs.find(r => has(r, 'gondog.nro'));
  const size = n => n < 1e6 ? Math.max(1, Math.round(n / 1e3)) + ' KB' : (n / 1e6).toFixed(1).replace('.', ',') + ' MB';
  const put = (r, n) => {
    const a = r && has(r, n); if (!a) return;
    $$(`[data-file="${n}"]`).forEach(x => x.href = a.browser_download_url);
    $$(`[data-size="${n}"]`).forEach(x => x.textContent = size(a.size));
  };
  put(app, 'gondog.nro');
  for (const f of ['GonDog-Windows.exe', 'GonDog-Linux-x86_64.AppImage']) { const r = rs.find(r => has(r, f)); if (r) put(r, f); }
  if (!port) return;
  ['nsp', 'game.ini', 'settings.ini'].forEach(n => put(port, n));
  const name = has(port, 'nsp').name;
  $$('#vername, [data-ver]').forEach(e => e.textContent = port.tag_name.replace(/^prueba/, 'Prueba '));
  if (name !== nsp) { nsp = name; $('[data-name=nsp]').textContent = slot('nsp').textContent = nsp; if (way === 'hand') pickWay('hand'); }
}).catch(() => {});
