/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * El Panel Hispa (docs/64/PANEL.md): la página. Sin bibliotecas; nada de
 * HTML hecho con texto de los datos (todo con textContent); el estado, siempre con icono
 * y texto. */
'use strict';
(function () {
  let csrf = '', usuario = '', apartado = '', reloj = null, anterior = null, fresco = 0;
  const $ = (s) => document.querySelector(s);
  const main = $('#contenido');

  /* ---- hacer elementos ---- */
  function el(tag, a, ...hijos) {
    const e = document.createElement(tag);
    if (a) for (const k of Object.keys(a)) {
      const v = a[k];
      if (v === null || v === undefined || v === false) continue;
      if (k === 'texto') e.textContent = v;
      else if (k === 'clase') e.className = v;
      else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
      else e.setAttribute(k, v === true ? '' : v);
    }
    for (const h of hijos.flat()) if (h !== null && h !== undefined && h !== false) e.append(h instanceof Node ? h : document.createTextNode(String(h)));
    return e;
  }
  const boton = (texto, icono, fn, clase, etiqueta) => el('button', { type: 'button', clase: 'boton ' + (clase || ''), onclick: fn, 'aria-label': etiqueta || null }, icono ? el('span', { 'aria-hidden': 'true', texto: icono }) : null, ' ' + texto);
  function limpia() { main.replaceChildren(); }
  function titulo(t, icono) { main.append(el('h1', null, el('span', { 'aria-hidden': 'true', texto: icono + ' ' }), t)); }

  /* el estado de un servicio: icono + texto + color */
  function estado(e) {
    const m = {
      'en marcha': ['bien', '✔', 'En marcha'], 'parado': ['neutro', '✖', 'Parado'], 'FALLIDO': ['mal', '⚠', 'Fallido'],
      'esperando': ['aviso', '◔', 'Esperando'], 'parando': ['aviso', '◔', 'Parando'], 'hecho': ['bien', '✔', 'Hecho'], 'acabado': ['neutro', '■', 'Acabado'],
    }[e] || ['neutro', '?', e];
    return el('span', { clase: 'estado ' + m[0] }, el('span', { 'aria-hidden': 'true', texto: m[1] }), m[2]);
  }
  const siNo = (b, si, no) => el('span', { clase: 'estado ' + (b ? 'bien' : 'neutro') }, el('span', { 'aria-hidden': 'true', texto: b ? '✔' : '✖' }), b ? (si || 'Sí') : (no || 'No'));

  function aviso(texto, bien) {
    if (!texto) return;
    const c = el('div', { clase: 'aviso-caja ' + (bien ? 'bien' : 'mal') }, el('span', { 'aria-hidden': 'true', texto: bien ? '✔ ' : '✖ ' }), (bien ? '' : 'No se ha podido: ') + texto);
    $('#avisos').append(c);
    setTimeout(() => c.remove(), bien ? 6000 : 12000);
  }

  const octetos = (n) => {
    if (n == null) return '—';
    const u = ['B', 'KB', 'MB', 'GB', 'TB']; let i = 0; let x = Number(n);
    while (x >= 1024 && i < u.length - 1) { x /= 1024; i++; }
    return (i ? x.toFixed(x < 10 ? 1 : 0) : Math.round(x).toString()).replace('.', ',') + ' ' + u[i];
  };
  const duracion = (s) => {
    if (s < 0) return '';
    const d = Math.floor(s / 86400), h = Math.floor(s / 3600) % 24, m = Math.floor(s / 60) % 60;
    return d ? `${d} d ${h} h` : h ? `${h} h ${m} min` : m ? `${m} min` : `${s} s`;
  };
  const fecha = (t) => new Date(t * 1000).toLocaleString('es-ES');

  /* ---- la API ---- */
  async function api(accion, datos, opc) {
    opc = opc || {};
    let cuerpo, tipo = 'application/x-www-form-urlencoded';
    let ruta = '/api/' + accion;
    if (opc.binario) {
      tipo = 'application/octet-stream';
      cuerpo = opc.binario;
      ruta += '?' + new URLSearchParams(datos || {}).toString();
    } else cuerpo = new URLSearchParams(datos || {}).toString();
    let r;
    try {
      r = await fetch(ruta, { method: 'POST', credentials: 'same-origin', headers: { 'Content-Type': tipo, 'X-Hispa-CSRF': csrf }, body: cuerpo });
    } catch (e) {
      return { estado: 'mal', texto: 'El servidor no contesta (¿se ha cortado la red?).', datos: {} };
    }
    if (opc.bajar && r.ok && (r.headers.get('Content-Type') || '').startsWith('application/octet-stream')) return { estado: 'bien', blob: await r.blob() };
    let j;
    try { j = await r.json(); } catch (e) { j = { estado: 'mal', texto: 'Respuesta rara del servidor (' + r.status + ').', datos: {} }; }
    if (j.estado === 'entra' && accion !== 'sesion') { pantallaEntrar(j.texto); return j; }
    if (j.estado === '2fa' && !opc.sinReintento) {
      if (await pide2fa()) return api(accion, datos, Object.assign({}, opc, { sinReintento: true }));
      return { estado: 'mal', texto: 'Cancelado.', datos: {} };
    }
    return j;
  }
  /* una acción que cambia algo: el aviso, y volver a pintar */
  async function haz(accion, datos, luego, opc) {
    const j = await api(accion, datos, opc);
    if (j.estado === 'bien') aviso(j.texto || 'Hecho.', true); else if (j.estado !== 'entra') aviso(j.texto, false);
    if (j.estado === 'bien' && luego) await luego(j);
    return j;
  }

  /* el 2FA reciente */
  function pide2fa() {
    return new Promise((ok) => {
      const d = $('#d-2fa'), c = $('#d-2fa-c'), e = $('#d-2fa-e');
      c.value = ''; e.hidden = true;
      const fin = (v) => { d.close(); $('#f-2fa').onsubmit = null; $('#d-2fa-no').onclick = null; ok(v); };
      $('#d-2fa-no').onclick = () => fin(false);
      $('#f-2fa').onsubmit = async (ev) => {
        ev.preventDefault();
        const j = await api('reconfirma', { codigo: c.value.trim() }, { sinReintento: true });
        if (j.estado === 'bien') { fresco = Date.now(); fin(true); } else { e.textContent = '✖ ' + j.texto; e.hidden = false; c.select(); }
      };
      d.showModal(); c.focus();
    });
  }
  /* preguntar antes (y, si hace falta, escribir algo para confirmar) */
  function pregunta(texto, si, escribir) {
    return new Promise((ok) => {
      const d = $('#d-pregunta');
      $('#d-pregunta-x').textContent = texto;
      $('#d-pregunta-si').textContent = si || 'Sí';
      $('#d-pregunta-campo').hidden = !escribir;
      if (escribir) { $('#d-pregunta-l').textContent = 'Escribe «' + escribir + '» para confirmar'; $('#d-pregunta-c').value = ''; }
      d.onclose = () => ok(d.returnValue === 'si' && (!escribir || $('#d-pregunta-c').value.trim() === escribir) ? (escribir ? $('#d-pregunta-c').value.trim() : true) : false);
      d.returnValue = '';
      d.showModal();
    });
  }

  /* ---- el tema ---- */
  function tema(t) {
    if (t) document.documentElement.dataset.tema = t; else delete document.documentElement.dataset.tema;
    const oscuro = t ? t === 'oscuro' : matchMedia('(prefers-color-scheme: dark)').matches;
    $('#t-tema').textContent = oscuro ? 'Modo claro' : 'Modo oscuro';
  }
  $('#b-tema').addEventListener('click', () => {
    const ahora = document.documentElement.dataset.tema || (matchMedia('(prefers-color-scheme: dark)').matches ? 'oscuro' : 'claro');
    const t = ahora === 'oscuro' ? 'claro' : 'oscuro';
    try { localStorage.setItem('hispa-tema', t); } catch (e) { /* (sin almacenamiento: solo esta vez) */ }
    tema(t);
  });
  try { tema(localStorage.getItem('hispa-tema')); } catch (e) { tema(null); }
  const parametro = new URLSearchParams(location.search).get('tema');
  if (parametro === 'oscuro' || parametro === 'claro') tema(parametro);

  /* ---- el menú ---- */
  const menu = $('#menu'), bMenu = $('#b-menu');
  bMenu.addEventListener('click', () => {
    const abre = menu.classList.contains('cerrado');
    menu.classList.toggle('cerrado', !abre);
    bMenu.setAttribute('aria-expanded', abre ? 'true' : 'false');
  });
  menu.addEventListener('click', (ev) => {
    const b = ev.target.closest('button[data-ir]');
    if (!b) return;
    if (matchMedia('(max-width: 900px)').matches) { menu.classList.add('cerrado'); bMenu.setAttribute('aria-expanded', 'false'); }
    ir(b.dataset.ir);
  });
  $('#b-salir').addEventListener('click', async () => { await api('sal'); csrf = ''; pantallaEntrar('Has salido.'); });

  /* ---- entrar ---- */
  function pantallaEntrar(texto, paso) {
    clearInterval(reloj);
    document.body.classList.add('solo');
    menu.hidden = true; bMenu.hidden = true; $('#b-salir').hidden = true;
    limpia();
    titulo('Entrar en el panel', '◉');
    const err = el('p', { clase: 'error', role: 'alert', hidden: !texto || paso === 'bien' }, texto ? '✖ ' + texto : '');
    const f = el('form', { clase: 'caja', autocomplete: 'on' },
      el('label', { for: 'e-u', texto: 'Usuario' }), el('input', { id: 'e-u', name: 'usuario', autocomplete: 'username', autocapitalize: 'none', required: true }),
      el('label', { for: 'e-c', texto: 'Contraseña' }), el('input', { id: 'e-c', name: 'clave', type: 'password', autocomplete: 'current-password', required: true }),
      el('p', { clase: 'ayuda', texto: 'Una cuenta de administrador de este equipo. Después hará falta el código de tu aplicación (2FA).' }),
      err,
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, el('span', { 'aria-hidden': 'true', texto: '➜' }), ' Entrar')));
    f.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      err.hidden = true;
      f.querySelector('button').disabled = true;
      const j = await api('entra', { usuario: f.usuario.value.trim(), clave: f.clave.value });
      f.querySelector('button').disabled = false;
      if (j.estado !== 'bien') { err.textContent = '✖ ' + j.texto; err.hidden = false; f.clave.select(); return; }
      paso2(j);
    });
    main.append(f);
    f.usuario.focus();
  }

  function paso2(j, antes) {
    // (el «pend» de la respuesta; si no lo trae, el de antes: alta-2fa)
    const d = j.datos, pend = d.pend || antes;
    limpia();
    const err = el('p', { clase: 'error', role: 'alert', hidden: true });
    if (d.paso === 'alta-codigo') {
      titulo('Dar de alta el segundo paso', '◉');
      const f = el('form', { clase: 'caja' }, el('p', { texto: j.texto }),
        el('label', { for: 'a-c', texto: 'Código de alta (de la consola)' }), el('input', { id: 'a-c', name: 'codigo', autocomplete: 'off', required: true, placeholder: 'xxxxx-xxxxx' }),
        err, el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '➜ Seguir'), boton('Volver', '↩', () => pantallaEntrar())));
      f.addEventListener('submit', async (ev) => {
        ev.preventDefault();
        const r = await api('alta-2fa', { pend, codigo: f.codigo.value.trim() });
        if (r.estado !== 'bien') { err.textContent = '✖ ' + r.texto; err.hidden = false; return; }
        paso2(r, pend);
      });
      main.append(f); f.codigo.focus();
      return;
    }
    const alta = d.paso === 'alta';
    titulo(alta ? 'Dar de alta el segundo paso' : 'El segundo paso', '◉');
    const f = el('form', { clase: 'caja' }, el('p', { texto: j.texto }));
    if (alta) {
      if (j.qr) f.append(el('img', { clase: 'qr', alt: 'Código QR para la aplicación del segundo paso (el mismo secreto que sale debajo)', src: 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(j.qr) }));
      f.append(el('p', null, 'O escribe este secreto en la aplicación (tipo «basado en tiempo», 6 cifras, 30 s):'), el('p', { clase: 'secreto', texto: d.secreto.replace(/(.{4})/g, '$1 ').trim() }));
    }
    f.append(el('label', { for: 'c-2', texto: alta ? 'El código que te da ahora la aplicación' : 'Código de 6 cifras (o uno de recuperación)' }),
      el('input', { id: 'c-2', name: 'codigo', inputmode: alta ? 'numeric' : 'text', autocomplete: 'one-time-code', required: true, maxlength: 16 }),
      err, el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, el('span', { 'aria-hidden': 'true', texto: '✔' }), ' Entrar'), boton('Volver', '↩', () => pantallaEntrar())));
    f.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      const r = await api('entra-2fa', { pend, codigo: f.codigo.value.trim() });
      if (r.estado !== 'bien') { err.textContent = '✖ ' + r.texto; err.hidden = false; f.codigo.select(); return; }
      csrf = r.datos.csrf; usuario = r.datos.usuario;
      if (r.datos.codigos) return enseñaCodigos(r.texto, r.datos.codigos, () => arranca());
      if (r.texto && r.texto !== 'Bienvenido.') aviso(r.texto, true);
      arranca();
    });
    main.append(f); f.codigo.focus();
  }

  function enseñaCodigos(texto, codigos, luego) {
    limpia();
    titulo('Los códigos de recuperación', '✱');
    main.append(el('div', { clase: 'caja' }, el('p', { texto }), el('ul', { clase: 'codigos' }, codigos.map((c) => el('li', { texto: c }))),
      el('p', { clase: 'ayuda', texto: 'Apúntalos en papel o guárdalos en un sitio seguro. No se vuelven a enseñar.' }),
      el('div', { clase: 'fila' }, boton('Ya los he guardado', '✔', luego, 'primario'))));
  }

  /* ---- el panel ---- */
  async function arranca() {
    const j = await api('sesion');
    if (j.estado !== 'bien') return pantallaEntrar(j.estado === 'entra' ? '' : j.texto);
    csrf = j.datos.csrf; usuario = j.datos.usuario;
    $('#equipo').textContent = '· ' + j.datos.equipo + ' · ' + j.datos.visible;
    document.body.classList.remove('solo');
    menu.hidden = false; bMenu.hidden = false; $('#b-salir').hidden = false;
    if (matchMedia('(max-width: 900px)').matches) menu.classList.add('cerrado');
    ir(location.hash.slice(1) || 'inicio');
  }

  const APARTADOS = { inicio, servicios, cortafuegos, registros, webs, bases, archivos, tareas, copias, actualizaciones, terminal, seguridad, importar };
  function ir(a) {
    if (!APARTADOS[a]) a = 'inicio';
    clearInterval(reloj); reloj = null; anterior = null;
    if (typeof ws !== 'undefined' && ws && a !== 'terminal') { ws.close(); ws = null; }
    apartado = a;
    history.replaceState(null, '', '#' + a);
    for (const b of menu.querySelectorAll('button[data-ir]')) b.removeAttribute('aria-current');
    menu.querySelector(`button[data-ir="${a}"]`).setAttribute('aria-current', 'page');
    limpia();
    main.focus({ preventScroll: true });
    APARTADOS[a]();
  }

  /* ---- Inicio ---- */
  function inicio() {
    titulo('Inicio', '⌂');
    const fichas = el('div', { clase: 'fichas' }), servs = el('div'), equipo = el('div', { clase: 'caja' });
    main.append(fichas, el('h2', { texto: 'Los servicios' }), servs, el('h2', { texto: 'El equipo' }), equipo);
    equipo.append(el('p', { clase: 'ayuda', texto: 'Apagar o reiniciar: los servicios se paran en orden. Hace falta el código de tu aplicación.' }),
      el('div', { clase: 'fila' },
        boton('Reiniciar el equipo', '↻', async () => { if (await pregunta('Se reinicia el servidor entero. Las webs no se verán durante un rato.', 'Reiniciar')) haz('equipo', { que: 'reiniciar-equipo' }); }, 'peligro'),
        boton('Apagar el equipo', '■', async () => { if (await pregunta('Se apaga el servidor. Para volver a encenderlo hará falta estar delante.', 'Apagar')) haz('equipo', { que: 'apagar' }); }, 'peligro')));
    const pinta = async () => {
      const j = await api('estado');
      if (j.estado !== 'bien' || apartado !== 'inicio') return;
      const d = j.datos, f = [];
      /* la CPU, de dos lecturas */
      let cpu = null;
      if (d.cpu_total != null && anterior && anterior.cpu_total != null && d.cpu_total > anterior.cpu_total)
        cpu = Math.max(0, Math.min(100, 100 * (1 - (d.cpu_ocioso - anterior.cpu_ocioso) / (d.cpu_total - anterior.cpu_total))));
      const barra = (pc, nombre) => {
        const b = el('div', { clase: 'barra' + (pc >= 90 ? ' alta' : ''), role: 'progressbar', 'aria-valuemin': 0, 'aria-valuemax': 100, 'aria-valuenow': Math.round(pc), 'aria-label': nombre }, el('span'));
        b.firstChild.style.width = pc.toFixed(1) + '%';
        return b;
      };
      f.push(el('section', { clase: 'ficha' }, el('h2', { texto: 'Procesador' }),
        el('div', { clase: 'cifra', texto: cpu == null ? (d.cpu_total == null ? '—' : '…') : Math.round(cpu) + ' %' }),
        cpu == null ? null : barra(cpu, 'Uso del procesador'),
        el('p', { clase: 'detalle', texto: `${d.cpus} procesador${d.cpus > 1 ? 'es' : ''}` + (d.carga ? ` · carga ${d.carga.map((x) => x.toFixed(2).replace('.', ',')).join(' / ')}` : '') + (d.cpu_total == null ? ' · el núcleo aún no dice el uso' : '') })));
      const usada = d.mem_total - d.mem_libre, pm = d.mem_total ? 100 * usada / d.mem_total : 0;
      f.push(el('section', { clase: 'ficha' }, el('h2', { texto: 'Memoria' }), el('div', { clase: 'cifra', texto: Math.round(pm) + ' %' }), barra(pm, 'Memoria usada'),
        el('p', { clase: 'detalle', texto: `${octetos(usada)} usados de ${octetos(d.mem_total)}` })));
      for (const k of (d.discos || []).filter((x) => x.total > 0)) {
        const u = k.total - k.libre, p = k.total ? 100 * u / k.total : 0;
        f.push(el('section', { clase: 'ficha' }, el('h2', { texto: 'Disco: ' + k.nombre }), el('div', { clase: 'cifra', texto: Math.round(p) + ' %' }), barra(p, 'Disco ' + k.nombre),
          el('p', { clase: 'detalle', texto: `${octetos(k.libre)} libres de ${octetos(k.total)} (${k.ruta})` })));
      }
      for (const r of d.red || []) {
        let txt = 'Recibido ' + octetos(r.rx) + ' · enviado ' + octetos(r.tx);
        let cif = '…';
        const a = anterior && (anterior.red || []).find((x) => x.nombre === r.nombre);
        if (a && d.hora > anterior.hora) {
          const s = d.hora - anterior.hora;
          cif = '↓ ' + octetos((r.rx - a.rx) / s) + '/s  ↑ ' + octetos((r.tx - a.tx) / s) + '/s';
        }
        f.push(el('section', { clase: 'ficha' }, el('h2', { texto: 'Red: ' + r.nombre }), el('div', { clase: 'cifra', texto: cif }), el('p', { clase: 'detalle', texto: txt })));
      }
      f.push(el('section', { clase: 'ficha' }, el('h2', { texto: 'Encendido' }), el('div', { clase: 'cifra', texto: duracion(d.encendido || 0) }),
        el('p', { clase: 'detalle', texto: `${d.procesos} procesos · ${d.sistema || ''} ${d.version || ''}` })));
      fichas.replaceChildren(...f);
      servs.replaceChildren(d.gestor ? tablaServicios(d.servicios, true) : el('p', { clase: 'error', texto: '✖ El gestor de servicios no contesta.' }));
      if (d.fallidos) servs.prepend(el('p', null, el('span', { clase: 'estado mal' }, el('span', { 'aria-hidden': 'true', texto: '⚠' }), `${d.fallidos} servicio${d.fallidos > 1 ? 's' : ''} FALLIDO${d.fallidos > 1 ? 'S' : ''}`)));
      anterior = d;
    };
    pinta();
    reloj = setInterval(pinta, 3000);
  }

  function tablaServicios(lista, corta) {
    const t = el('table', null, el('thead', null, el('tr', null, el('th', { texto: 'Servicio' }), el('th', { texto: 'Estado' }), corta ? null : el('th', { texto: 'Al encender' }), el('th', { texto: 'Qué es' }), el('th', { texto: 'Acciones' }))));
    const tb = el('tbody');
    for (const s of lista) {
      const mio = s.nombre === 'panel' || s.nombre === 'panel-ayudante';
      const acc = el('div', { clase: 'fila' });
      if (s.estado === 'en marcha' || s.estado === 'esperando') {
        if (!mio) acc.append(boton('Parar', '■', () => servicio(s.nombre, 'para'), 'chico', 'Parar ' + s.nombre));
        if (!mio) acc.append(boton('Reiniciar', '↻', () => servicio(s.nombre, 'reinicia'), 'chico', 'Reiniciar ' + s.nombre));
      } else acc.append(boton('Arrancar', '▶', () => servicio(s.nombre, 'arranca'), 'chico primario', 'Arrancar ' + s.nombre));
      acc.append(boton('Registro', '☰', () => verRegistroServicio(s.nombre), 'chico', 'Ver el registro de ' + s.nombre));
      if (!corta && !mio) acc.append(boton(s.al_encender ? 'No arrancar al encender' : 'Arrancar al encender', s.al_encender ? '✖' : '✔', () => servicio(s.nombre, s.al_encender ? 'desactiva' : 'activa'), 'chico'));
      tb.append(el('tr', null,
        el('td', { 'data-t': 'Servicio' }, el('strong', { texto: s.nombre })),
        el('td', { 'data-t': 'Estado' }, estado(s.estado), s.segundos >= 0 ? el('span', { clase: 'detalle', texto: ' ' + duracion(s.segundos) }) : null,
          s.motivo && s.estado !== 'en marcha' ? el('div', { clase: 'detalle', texto: 'ⓘ ' + s.motivo }) : null),
        corta ? null : el('td', { 'data-t': 'Al encender' }, siNo(s.al_encender)),
        el('td', { 'data-t': 'Qué es', texto: s.descripcion }),
        el('td', { 'data-t': 'Acciones' }, acc)));
    }
    t.append(tb);
    return t;
  }
  async function servicio(n, que) {
    await haz('servicio', { nombre: n, que });
    setTimeout(() => ir(apartado), 1200);
  }
  async function verRegistroServicio(n) {
    clearInterval(reloj);
    limpia();
    titulo('Registro de ' + n, '☰');
    const pre = el('pre', { clase: 'registro', tabindex: 0, 'aria-label': 'Registro de ' + n });
    const carga = async () => { const j = await api('registro-servicio', { nombre: n, lineas: 300 }); pre.textContent = j.estado === 'bien' ? (j.datos.texto || '(vacío)') : '✖ ' + j.texto; pre.scrollTop = pre.scrollHeight; };
    main.append(el('div', { clase: 'fila' }, boton('Volver', '↩', () => ir(apartado)), boton('Otra vez', '↻', carga)), pre);
    carga();
  }

  /* ---- Servicios ---- */
  async function servicios() {
    titulo('Servicios', '⚙');
    const j = await api('servicios');
    if (j.estado !== 'bien') return;
    if (!j.datos.gestor) return main.append(el('p', { clase: 'error', texto: '✖ El gestor de servicios no contesta.' }));
    main.append(el('p', { clase: 'ayuda', texto: 'Los servicios del equipo (SERVICIO). El panel mismo no se para desde aquí: en la consola, ADMIN SERVICIO para panel.' }),
      tablaServicios(j.datos.servicios, false));
  }

  /* ---- Cortafuegos ---- */
  async function cortafuegos() {
    titulo('Cortafuegos', '◈');
    const j = await api('cortafuegos');
    if (j.estado !== 'bien') return main.append(el('p', { clase: 'error', texto: '✖ ' + j.texto }));
    const d = j.datos;
    const desdeTxt = { todos: 'Cualquier sitio', local: 'La red de casa', tunel: 'Solo Tailscale o WireGuard' };
    main.append(el('div', { clase: 'fichas' },
      el('section', { clase: 'ficha' }, el('h2', { texto: 'Cortafuegos' }), siNo(d.activo === 'si', 'Encendido', 'APAGADO')),
      el('section', { clase: 'ficha' }, el('h2', { texto: 'Contestar al ping' }), siNo(d.ping === 'si')),
      el('section', { clase: 'ficha' }, el('h2', { texto: 'IP vetadas ahora' }), el('div', { clase: 'cifra', texto: String((d.vetadas || []).length) }),
        el('p', { clase: 'detalle', texto: `Vetos puestos desde que arrancó: ${d.vetados || 0}` }))));
    const t = el('table', null, el('thead', null, el('tr', null, ['Puerto', 'Protocolo', 'Desde', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    for (const a of d.abiertos) {
      const fijo = a.puerto === d.panel || String(a.puerto) === d.ssh;
      tb.append(el('tr', null, el('td', { 'data-t': 'Puerto' }, el('strong', { texto: String(a.puerto) }), a.puerto === d.panel ? ' (el panel)' : String(a.puerto) === d.ssh && a.proto === 'tcp' ? ' (SSH)' : ''),
        el('td', { 'data-t': 'Protocolo', texto: a.proto }), el('td', { 'data-t': 'Desde', texto: desdeTxt[a.desde] || a.desde }),
        el('td', { 'data-t': 'Acciones' }, fijo ? el('span', { clase: 'detalle', texto: a.puerto === d.panel ? 'Se cambia en Seguridad' : 'Se cambia en la consola' }) :
          boton('Cerrar', '✖', async () => { if (await pregunta(`Cerrar el puerto ${a.puerto}/${a.proto}: lo que escuche ahí dejará de verse desde fuera.`, 'Cerrar')) haz('cierra', { puerto: a.puerto, proto: a.proto }, cortafuegos2); }, 'chico peligro', `Cerrar el puerto ${a.puerto}`))));
    }
    t.append(tb);
    main.append(el('h2', { texto: 'Puertos abiertos' }), t);
    const fa = el('form', { clase: 'caja' }, el('h3', { texto: 'Abrir un puerto' }),
      el('label', { for: 'ab-p', texto: 'Puerto (1 a 65535)' }), el('input', { id: 'ab-p', name: 'puerto', inputmode: 'numeric', required: true }),
      el('label', { for: 'ab-t', texto: 'Protocolo' }), el('select', { id: 'ab-t', name: 'proto' }, el('option', { value: 'tcp', texto: 'TCP (webs, SSH, casi todo)' }), el('option', { value: 'udp', texto: 'UDP' })),
      el('label', { for: 'ab-d', texto: 'Desde dónde' }), el('select', { id: 'ab-d', name: 'desde' }, el('option', { value: 'tunel', texto: 'Solo Tailscale o WireGuard (lo más seguro)' }), el('option', { value: 'local', texto: 'La red de casa' }), el('option', { value: 'todos', texto: 'Cualquier sitio (Internet)' })),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✔ Abrir')));
    fa.addEventListener('submit', (ev) => { ev.preventDefault(); haz('abre', { puerto: fa.puerto.value.trim(), proto: fa.proto.value, desde: fa.desde.value }, cortafuegos2); });
    main.append(fa);
    const tv = el('table', null, el('thead', null, el('tr', null, ['IP', 'Queda', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tvb = el('tbody');
    for (const v of d.vetadas) tvb.append(el('tr', null, el('td', { 'data-t': 'IP' }, el('strong', { texto: v.ip })), el('td', { 'data-t': 'Queda', texto: duracion(v.quedan) }),
      el('td', { 'data-t': 'Acciones' }, boton('Perdonar', '↺', () => haz('perdona', { ip: v.ip }, cortafuegos2), 'chico', 'Perdonar ' + v.ip))));
    if (!d.vetadas.length) tvb.append(el('tr', null, el('td', { colspan: 3, texto: 'Ninguna.' })));
    tv.append(tvb);
    main.append(el('h2', { texto: 'IP vetadas (por intentos fallidos o a mano)' }), tv);
    const fv = el('form', { clase: 'caja' }, el('h3', { texto: 'Vetar una IP' }),
      el('label', { for: 'v-i', texto: 'IP (IPv4 o IPv6)' }), el('input', { id: 'v-i', name: 'ip', required: true, autocomplete: 'off' }),
      el('label', { for: 'v-m', texto: 'Durante' }), el('select', { id: 'v-m', name: 'segundos' }, [['3600', '1 hora'], ['86400', '1 día'], ['604800', '7 días'], ['600', '10 minutos']].map(([v, t]) => el('option', { value: v, texto: t }))),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton peligro', type: 'submit' }, '⊘ Vetar')));
    fv.addEventListener('submit', (ev) => { ev.preventDefault(); haz('veta', { ip: fv.ip.value.trim(), segundos: fv.segundos.value }, cortafuegos2); });
    main.append(fv);
    if (d.galletas) main.append(el('p', { clase: 'ayuda', texto: 'SYN cookies (enviadas, buenas, malas): ' + d.galletas }));
  }
  const cortafuegos2 = () => ir('cortafuegos');

  /* ---- Registros ---- */
  async function registros() {
    titulo('Registros', '☰');
    const j = await api('registros');
    if (j.estado !== 'bien') return;
    const lista = j.datos.registros.sort((a, b) => a.nombre.localeCompare(b.nombre));
    const sel = el('select', { id: 'r-s' }, lista.map((r) => el('option', { value: r.nombre, texto: `${r.nombre} (${octetos(r.octetos)}, ${fecha(r.cambiado)})` })));
    const filtro = el('input', { id: 'r-f', type: 'search', placeholder: 'por ejemplo: error, sshd, 203.0.113.7' });
    const pre = el('pre', { clase: 'registro', tabindex: 0, 'aria-label': 'El registro' });
    let texto = '';
    const pinta = () => {
      const f = filtro.value.trim().toLowerCase();
      pre.textContent = (f ? texto.split('\n').filter((l) => l.toLowerCase().includes(f)).join('\n') : texto) || '(nada)';
      pre.scrollTop = pre.scrollHeight;
    };
    const carga = async () => { const r = await api('registro', { nombre: sel.value, lineas: 1000 }); texto = r.estado === 'bien' ? r.datos.texto : '✖ ' + r.texto; pinta(); };
    sel.addEventListener('change', carga);
    filtro.addEventListener('input', pinta);
    main.append(el('div', { clase: 'caja' }, el('label', { for: 'r-s', texto: 'Registro' }), sel, el('label', { for: 'r-f', texto: 'Buscar (solo las líneas con esto)' }), filtro,
      el('div', { clase: 'fila' }, boton('Otra vez', '↻', carga))), pre);
    if (lista.length) { const s = lista.find((r) => r.nombre === 'panel-ayudante.log'); if (s) sel.value = s.nombre; carga(); }
  }

  /* ---- Webs ---- */
  async function webs() {
    titulo('Webs', '◎');
    const j = await api('webs');
    if (j.estado !== 'bien') return;
    const d = j.datos;
    if (!d.nginx) main.append(el('p', { clase: 'estado aviso' }, el('span', { 'aria-hidden': 'true', texto: '⚠' }), 'nginx no está instalado: las webs quedan preparadas para cuando lo esté (Actualizaciones → paquete «nginx»).'));
    const fc = el('form', { clase: 'caja' }, el('h2', { texto: 'Crear una web' }),
      el('label', { for: 'w-d', texto: 'Dominio (sin www)' }), el('input', { id: 'w-d', name: 'dominio', placeholder: 'ejemplo.es', autocapitalize: 'none', required: true }),
      el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'www', checked: true }), 'También con www delante'),
      el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'php' }), 'Con PHP' + (d.php ? '' : ' (PHP aún no está instalado)')),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✚ Crear la web')));
    fc.addEventListener('submit', (ev) => { ev.preventDefault(); haz('web-crea', { dominio: fc.dominio.value.trim().toLowerCase(), www: fc.www.checked ? 'si' : 'no', php: fc.php.checked ? 'si' : 'no' }, () => ir('webs')); });
    if (!d.webs.length) main.append(el('p', { texto: 'Aún no hay ninguna web.' }));
    for (const w of d.webs) {
      const f = el('form', { clase: 'caja' },
        el('h2', null, el('span', { 'aria-hidden': 'true', texto: '◎ ' }), w.dominio),
        el('div', { clase: 'fila' }, 'PHP: ', siNo(w.php), ' · www: ', siNo(w.www), ' · Certificado: ', siNo(w.cert, 'Sí (https)', 'No'), w.redir ? ' · Redirige a ' + w.redir : ''),
        el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'php', checked: !!w.php }), 'Con PHP'),
        el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'www', checked: !!w.www }), 'También con www'),
        el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'https', checked: !!w.https, disabled: !w.cert }), 'Llevar todo a https' + (w.cert ? '' : ' (hace falta el certificado)')),
        el('label', { for: 'r-' + w.dominio, texto: 'Redirigir toda la web a (vacío: no)' }), el('input', { id: 'r-' + w.dominio, name: 'redir', value: w.redir, placeholder: 'https://otra.es/' }),
        el('div', { clase: 'fila' },
          el('button', { clase: 'boton primario', type: 'submit' }, '✔ Guardar'),
          boton('Pedir certificado', '◉', () => tarea('web-ssl', { dominio: w.dominio }), '', 'Pedir el certificado de ' + w.dominio),
          boton('Archivos', '▧', () => { rutaArch = w.dominio + '/publico'; ir('archivos'); }, '', 'Archivos de ' + w.dominio),
          boton('Borrar', '✖', async () => { const c = await pregunta(`La web ${w.dominio} se quita (sus archivos van a la papelera de las webs).`, 'Borrar', w.dominio); if (c) haz('web-borra', { dominio: w.dominio, confirma: c }, () => ir('webs')); }, 'peligro', 'Borrar ' + w.dominio)));
      f.addEventListener('submit', (ev) => { ev.preventDefault(); haz('web-cambia', { dominio: w.dominio, php: f.php.checked ? 'si' : 'no', www: f.www.checked ? 'si' : 'no', https: f.https.checked ? 'si' : 'no', redir: f.redir.value.trim() }, () => ir('webs')); });
      main.append(f);
    }
    main.append(fc);
  }

  /* una tarea larga: lo que va diciendo */
  async function tarea(accion, datos) {
    const j = await haz(accion, datos);
    if (j.estado !== 'bien' || !j.datos.tarea) return;
    const num = j.datos.tarea;
    clearInterval(reloj);
    limpia();
    titulo('Tarea ' + num, '◔');
    const est = el('p'), pre = el('pre', { clase: 'registro', tabindex: 0 });
    main.append(el('div', { clase: 'fila' }, boton('Volver', '↩', () => ir(apartado))), est, pre);
    const mira = async () => {
      const r = await api('tarea-mira', { num });
      if (r.estado !== 'bien' || !r.datos.tareas.length) return;
      const t = r.datos.tareas[0];
      est.replaceChildren(el('strong', { texto: t.titulo + ': ' }), t.en_marcha ? el('span', { clase: 'estado aviso' }, '◔ En marcha') : t.codigo === 0 ? el('span', { clase: 'estado bien' }, '✔ Acabada bien') : el('span', { clase: 'estado mal' }, `⚠ Ha fallado (código ${t.codigo})`));
      pre.textContent = t.texto; pre.scrollTop = pre.scrollHeight;
      if (!t.en_marcha) clearInterval(reloj);
    };
    mira();
    reloj = setInterval(mira, 2000);
  }

  /* ---- Bases de datos ---- */
  async function bases() {
    titulo('Bases de datos', '▤');
    const j = await api('bases');
    if (j.estado !== 'bien') return main.append(el('p', { clase: 'error', texto: '✖ ' + j.texto }));
    const d = j.datos;
    if (!d.mariadb) return main.append(el('p', { clase: 'estado aviso' }, '⚠ ' + j.texto));
    const t = el('table', null, el('thead', null, el('tr', null, ['Base', 'Tamaño', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    for (const b of d.bases) tb.append(el('tr', null, el('td', { 'data-t': 'Base' }, el('strong', { texto: b.nombre })), el('td', { 'data-t': 'Tamaño', texto: octetos(b.octetos) }),
      el('td', { 'data-t': 'Acciones' }, el('div', { clase: 'fila' }, boton('Hacer copia', '❐', () => tarea('base-copia', { nombre: b.nombre }), 'chico', 'Copia de ' + b.nombre),
        boton('Borrar', '✖', async () => { const c = await pregunta(`La base ${b.nombre} se borra con todo lo que tiene. No se puede deshacer.`, 'Borrar', b.nombre); if (c) haz('base-borra', { nombre: b.nombre, confirma: c }, () => ir('bases')); }, 'chico peligro', 'Borrar ' + b.nombre)))));
    if (!d.bases.length) tb.append(el('tr', null, el('td', { colspan: 3, texto: 'Ninguna.' })));
    t.append(tb);
    const salida = el('div');
    const f = el('form', { clase: 'caja' }, el('h2', { texto: 'Crear una base de datos' }),
      el('label', { for: 'b-n', texto: 'Nombre (letras minúsculas, cifras y _)' }), el('input', { id: 'b-n', name: 'nombre', required: true, autocapitalize: 'none' }),
      el('label', { for: 'b-u', texto: 'Usuario (vacío: el mismo nombre)' }), el('input', { id: 'b-u', name: 'usuario', autocapitalize: 'none' }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✚ Crear')), salida);
    f.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      const r = await haz('base-crea', { nombre: f.nombre.value.trim(), usuario: f.usuario.value.trim() });
      if (r.estado === 'bien') salida.replaceChildren(el('div', { clase: 'caja' }, el('p', null, el('strong', { texto: 'Apunta esto (no se vuelve a enseñar):' })),
        el('p', { texto: `Servidor: ${r.datos.servidor} · Base: ${r.datos.base} · Usuario: ${r.datos.usuario}` }), el('p', null, 'Contraseña: ', el('span', { clase: 'secreto', texto: r.datos.clave }))));
    });
    main.append(t, f);
    if (d.copias && d.copias.length) main.append(el('h2', { texto: 'Copias hechas (en /casa/.servicios/mariadb/copias)' }),
      el('ul', null, d.copias.sort().reverse().map((c) => el('li', null, c, ' ', boton('Restaurar', '↺', async () => { if (await pregunta(`Se restaura ${c}: lo que tenga ahora esa base se sustituye por lo de la copia.`, 'Restaurar')) tarea('base-restaura', { copia: c }); }, 'chico peligro', 'Restaurar ' + c)))));
  }

  /* ---- Archivos ---- */
  let rutaArch = '';
  async function archivos() {
    titulo('Archivos', '▧');
    const j = await api('archivos', { ruta: rutaArch });
    if (j.estado !== 'bien') { rutaArch = ''; return main.append(el('p', { clase: 'error', texto: '✖ ' + j.texto })); }
    const partes = rutaArch ? rutaArch.split('/') : [];
    const migas = el('nav', { clase: 'ruta', 'aria-label': 'Dónde estás' }, boton('webs', '⌂', () => { rutaArch = ''; ir('archivos'); }, 'chico'));
    partes.forEach((p, i) => migas.append(' / ', boton(p, '', () => { rutaArch = partes.slice(0, i + 1).join('/'); ir('archivos'); }, 'chico')));
    main.append(migas);
    const lista = j.datos.archivos.sort((a, b) => (a.tipo === 'carpeta') === (b.tipo === 'carpeta') ? a.nombre.localeCompare(b.nombre) : a.tipo === 'carpeta' ? -1 : 1);
    const t = el('table', null, el('thead', null, el('tr', null, ['Nombre', 'Tamaño', 'Cambiado', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    if (partes.length) tb.append(el('tr', null, el('td', { colspan: 4 }, boton('Subir un nivel', '↑', () => { rutaArch = partes.slice(0, -1).join('/'); ir('archivos'); }, 'chico'))));
    for (const a of lista) {
      const ru = (rutaArch ? rutaArch + '/' : '') + a.nombre;
      const acc = el('div', { clase: 'fila' });
      if (a.tipo === 'carpeta') acc.append(boton('Abrir', '▧', () => { rutaArch = ru; ir('archivos'); }, 'chico', 'Abrir ' + a.nombre));
      if (a.tipo === 'archivo') {
        acc.append(boton('Editar', '✎', () => editor(ru), 'chico', 'Editar ' + a.nombre));
        acc.append(boton('Bajar', '⇩', () => bajar(ru, a.nombre), 'chico', 'Bajar ' + a.nombre));
      }
      if (partes.length) {
        acc.append(boton('Renombrar', '✎', async () => { const n = prompt('Nombre nuevo para ' + a.nombre, a.nombre); if (n && n !== a.nombre) haz('archivo-renombra', { ruta: ru, nombre: n }, () => ir('archivos')); }, 'chico', 'Renombrar ' + a.nombre));
        acc.append(boton('Borrar', '✖', async () => { if (await pregunta(`Borrar «${a.nombre}»` + (a.tipo === 'carpeta' ? ' (una carpeta con cosas va a la papelera de las webs)' : '') + '.', 'Borrar')) haz('archivo-borra', { ruta: ru }, () => ir('archivos')); }, 'chico peligro', 'Borrar ' + a.nombre));
      }
      tb.append(el('tr', null, el('td', { 'data-t': 'Nombre' }, el('span', { 'aria-hidden': 'true', texto: a.tipo === 'carpeta' ? '▧ ' : '▢ ' }), el('strong', { texto: a.nombre }), a.tipo === 'carpeta' ? ' (carpeta)' : a.tipo === 'enlace' ? ' (enlace)' : ''),
        el('td', { 'data-t': 'Tamaño', texto: a.tipo === 'carpeta' ? '—' : octetos(a.octetos) }), el('td', { 'data-t': 'Cambiado', texto: fecha(a.cambiado) }), el('td', { 'data-t': 'Acciones' }, acc)));
    }
    t.append(tb);
    main.append(t);
    if (partes.length) {
      const sube = el('input', { type: 'file', id: 'a-f', multiple: true });
      const fs = el('form', { clase: 'caja' }, el('h2', { texto: 'Subir archivos aquí' }), el('label', { for: 'a-f', texto: 'Archivos (32 MB cada uno como mucho)' }), sube,
        el('label', { clase: 'opcion' }, el('input', { type: 'checkbox', name: 'sobre' }), 'Si ya hay uno con el mismo nombre, sustituirlo'),
        el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '⇧ Subir')));
      fs.addEventListener('submit', async (ev) => {
        ev.preventDefault();
        for (const f of sube.files) await haz('archivo-sube', { ruta: rutaArch, nombre: f.name, sobre: fs.sobre.checked ? 'si' : 'no' }, null, { binario: await f.arrayBuffer() });
        ir('archivos');
      });
      const fn = el('form', { clase: 'caja' }, el('h2', { texto: 'Nueva carpeta o archivo' }), el('label', { for: 'a-n', texto: 'Nombre' }), el('input', { id: 'a-n', name: 'nombre', required: true }),
        el('div', { clase: 'fila' }, el('button', { clase: 'boton', type: 'submit', value: 'carpeta' }, '▧ Crear carpeta'), el('button', { clase: 'boton', type: 'submit', value: 'archivo' }, '▢ Crear archivo vacío')));
      fn.addEventListener('submit', (ev) => {
        ev.preventDefault();
        const que = ev.submitter ? ev.submitter.value : 'carpeta';
        if (que === 'carpeta') haz('carpeta-crea', { ruta: rutaArch, nombre: fn.nombre.value.trim() }, () => ir('archivos'));
        else haz('archivo-escribe', { ruta: rutaArch + '/' + fn.nombre.value.trim(), texto: '' }, () => ir('archivos'));
      });
      main.append(fs, fn);
    }
  }
  async function bajar(ruta, nombre) {
    const r = await api('archivo-baja', { ruta }, { bajar: true });
    if (!r.blob) return aviso(r.texto, false);
    const u = URL.createObjectURL(r.blob), a = el('a', { href: u, download: nombre });
    document.body.append(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(u), 10000);
  }
  async function editor(ruta) {
    clearInterval(reloj);
    const j = await api('archivo-lee', { ruta });
    if (j.estado !== 'bien') return aviso(j.texto, false);
    limpia();
    titulo('Editar ' + ruta, '✎');
    const ta = el('textarea', { id: 'ed', spellcheck: 'false', 'aria-label': 'El texto de ' + ruta });
    ta.value = j.datos.texto;
    main.append(el('div', { clase: 'fila' }, boton('Guardar', '✔', () => haz('archivo-escribe', { ruta, texto: ta.value }), 'primario'), boton('Volver', '↩', () => ir('archivos'))), ta);
    ta.focus();
  }

  /* ---- Tareas programadas ---- */
  async function tareas() {
    titulo('Tareas programadas', '◷');
    const j = await api('tareas');
    if (j.estado !== 'bien') return;
    main.append(el('p', { clase: 'ayuda', texto: 'Las hace el servicio «cron», cada minuto: minuto hora día mes día-de-la-semana, el usuario y la orden (sin intérprete de órdenes).' }));
    const t = el('table', null, el('thead', null, el('tr', null, ['Tarea', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    for (const x of j.datos.tareas) tb.append(el('tr', null, el('td', { 'data-t': 'Tarea' }, el('code', { texto: x.linea }), x.valida ? '' : el('span', { clase: 'estado mal' }, ' ⚠ No vale')),
      el('td', { 'data-t': 'Acciones' }, boton('Quitar', '✖', () => haz('tarea-quita', { num: x.num, linea: x.linea }, () => ir('tareas')), 'chico peligro', 'Quitar la tarea'))));
    if (!j.datos.tareas.length) tb.append(el('tr', null, el('td', { colspan: 2, texto: 'Ninguna.' })));
    t.append(tb);
    const ej = [['30 3 * * *', 'Cada día a las 3:30'], ['*/15 * * * *', 'Cada cuarto de hora'], ['0 * * * *', 'Cada hora en punto'], ['0 4 * * 1', 'Los lunes a las 4:00'], ['0 5 1 * *', 'El día 1 de cada mes a las 5:00']];
    const f = el('form', { clase: 'caja' }, el('h2', { texto: 'Nueva tarea' }),
      el('label', { for: 't-c', texto: 'Cuándo' }), el('input', { id: 't-c', name: 'cuando', required: true, value: '30 3 * * *' }),
      el('div', { clase: 'fila' }, ej.map(([v, txt]) => boton(txt, '', () => { f.cuando.value = v; }, 'chico'))),
      el('label', { for: 't-u', texto: 'Usuario' }), el('select', { id: 't-u', name: 'usuario' }, ['web', 'datos', 'root', 'nadie'].map((u) => el('option', { value: u, texto: u === 'root' ? 'root (todo: con cuidado)' : u }))),
      el('label', { for: 't-o', texto: 'Orden' }), el('input', { id: 't-o', name: 'orden', required: true, placeholder: 'PANEL --copia diaria' }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✚ Añadir')));
    f.addEventListener('submit', (ev) => { ev.preventDefault(); haz('tarea-pon', { cuando: f.cuando.value.trim(), usuario: f.usuario.value, orden: f.orden.value.trim() }, () => ir('tareas')); });
    main.append(t, f);
  }

  /* ---- Copias ---- */
  async function copias() {
    titulo('Copias programadas', '❐');
    const j = await api('copias');
    if (j.estado !== 'bien') return;
    const d = j.datos;
    const t = el('table', null, el('thead', null, el('tr', null, ['Copia', 'Qué', 'Cuándo', 'Se guardan', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    for (const c of d.copias) tb.append(el('tr', null, el('td', { 'data-t': 'Copia' }, el('strong', { texto: c.nombre })), el('td', { 'data-t': 'Qué', texto: c.que + (c.destino ? ' → ' + c.destino : '') }), el('td', { 'data-t': 'Cuándo' }, el('code', { texto: c.cuando })),
      el('td', { 'data-t': 'Se guardan', texto: String(c.guardar) }), el('td', { 'data-t': 'Acciones' }, el('div', { clase: 'fila' }, boton('Hacer ahora', '▶', () => tarea('copia-ya', { nombre: c.nombre }), 'chico', 'Hacer ahora la copia ' + c.nombre),
        boton('Quitar', '✖', () => haz('copia-quita', { nombre: c.nombre }, () => ir('copias')), 'chico peligro', 'Quitar la copia ' + c.nombre)))));
    if (!d.copias.length) tb.append(el('tr', null, el('td', { colspan: 5, texto: 'Ninguna.' })));
    t.append(tb);
    const llave = el('pre', { clase: 'secreto', texto: '…' });
    const f = el('form', { clase: 'caja' }, el('h2', { texto: 'Nueva copia programada' }),
      el('label', { for: 'c-n', texto: 'Nombre' }), el('input', { id: 'c-n', name: 'nombre', required: true, placeholder: 'web-diaria' }),
      el('label', { for: 'c-q', texto: 'Qué (web:DOMINIO o base:NOMBRE)' }), el('input', { id: 'c-q', name: 'que', required: true, placeholder: 'web:ejemplo.es' }),
      el('label', { for: 'c-c', texto: 'Cuándo (como en las tareas programadas)' }), el('input', { id: 'c-c', name: 'cuando', required: true, value: '15 3 * * *' }),
      el('label', { for: 'c-g', texto: 'Cuántas se guardan' }), el('input', { id: 'c-g', name: 'guardar', inputmode: 'numeric', value: '7' }),
      el('label', { for: 'c-d', texto: 'Mandarla también a otro servidor por SFTP (vacío: no)' }), el('input', { id: 'c-d', name: 'destino', placeholder: 'sftp:copias@otro.ejemplo.es:22:/copias', autocapitalize: 'none' }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✚ Programar')));
    f.addEventListener('submit', (ev) => { ev.preventDefault(); haz('copia-pon', { nombre: f.nombre.value.trim(), que: f.que.value.trim(), cuando: f.cuando.value.trim(), guardar: f.guardar.value.trim(), destino: f.destino.value.trim() }, () => ir('copias')); });
    main.append(t, f, el('h2', { texto: 'Copias hechas (en ' + d.carpeta + ')' }),
      d.hechas.length ? el('ul', null, d.hechas.sort((a, b) => b.nombre.localeCompare(a.nombre)).map((h) => el('li', { texto: `${h.nombre} · ${octetos(h.octetos)} · ${fecha(h.cambiado)}` }))) : el('p', { texto: 'Aún ninguna.' }),
      el('h2', { texto: 'A otro servidor (SFTP)' }), el('p', { clase: 'ayuda', texto: 'El panel entra en el otro servidor con su propia llave: pon esta línea en el .ssh/authorized_keys del usuario de allí.' }),
      llave, el('div', { clase: 'fila' }, boton('Ver la llave del panel', '✱', async () => { const r = await api('copia-llave'); llave.textContent = r.estado === 'bien' ? r.datos.llave : '✖ ' + r.texto; })));
  }

  /* ---- Actualizaciones ---- */
  async function actualizaciones() {
    titulo('Actualizaciones', '↻');
    main.append(el('p', { clase: 'cargando', texto: 'Mirando el catálogo firmado…' }));
    const j = await api('actualizaciones');
    limpia();
    titulo('Actualizaciones', '↻');
    if (j.estado !== 'bien') return main.append(el('p', { clase: 'error', texto: '✖ ' + j.texto }));
    main.append(el('h2', { texto: 'El sistema' }), el('pre', { texto: j.datos.estado }), el('h2', { texto: 'El catálogo (firmado)' }), el('pre', { texto: j.datos.lista }),
      el('div', { clase: 'fila' }, boton('Actualizar ahora', '↻', async () => { if (await pregunta('Se baja e instala lo nuevo (el sistema, en la otra copia: vale al reiniciar).', 'Actualizar')) tarea('actualiza', {}); }, 'primario')));
  }

  /* ---- Terminal (WebSocket: la consola de Hispa como tu cuenta) ---- */
  let ws = null;
  function terminal() {
    titulo('Terminal', '▮');
    const est = el('p', { clase: 'estado neutro', role: 'status' }, '✖ Sin conectar');
    const pre = el('pre', { clase: 'registro', tabindex: 0, 'aria-label': 'Lo que dice la terminal', 'aria-live': 'off' });
    const lin = el('input', { id: 't-l', autocomplete: 'off', autocapitalize: 'none', spellcheck: 'false', placeholder: 'una orden y Intro', disabled: true });
    const dec = new TextDecoder();
    const pon = (t) => {
      pre.textContent = (pre.textContent + t.replace(/\x1b\[[0-9;?]*[A-Za-z]/g, '').replace(/\r/g, '')).slice(-200000);
      pre.scrollTop = pre.scrollHeight;
    };
    const cierra = () => { if (ws) { ws.close(); ws = null; } };
    const abre = async () => {
      cierra();
      const j = await api('sesion');
      if (j.estado !== 'bien') return;
      if (!j.datos.fresco && !(await pide2fa())) return;
      // (el CSRF va en Sec-WebSocket-Protocol, no en la dirección: no queda en los registros)
      ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/api/terminal', ['hispa-terminal', 'csrf-' + csrf]);
      ws.binaryType = 'arraybuffer';
      ws.onopen = () => { est.className = 'estado bien'; est.textContent = '✔ Conectada'; lin.disabled = false; lin.focus(); };
      ws.onmessage = (e) => pon(dec.decode(e.data, { stream: true }));
      ws.onclose = () => { est.className = 'estado neutro'; est.textContent = '✖ Cerrada'; lin.disabled = true; };
      ws.onerror = () => aviso('No se ha podido abrir la terminal (¿el código de tu aplicación?).', false);
    };
    lin.addEventListener('keydown', (e) => {
      if (!ws || ws.readyState !== 1) return;
      if (e.key === 'Enter') { ws.send(lin.value + '\n'); lin.value = ''; e.preventDefault(); }
    });
    main.append(el('p', { clase: 'ayuda', texto: 'La consola de Hispa (ORDENES) como tu cuenta, no como root: lo de administrador, con ADMIN delante. Pide el código de tu aplicación (2FA). Se cierra sola tras media hora sin usarla.' }),
      el('div', { clase: 'fila' }, est, boton('Conectar', '▶', abre, 'primario'), boton('Ctrl+C', '■', () => ws && ws.readyState === 1 && ws.send('\x03')), boton('Cerrar', '✖', cierra)),
      pre, el('label', { for: 't-l', texto: 'Orden' }), lin);
  }

  /* ---- Seguridad ---- */
  async function seguridad() {
    titulo('Seguridad', '◉');
    const [s, d] = await Promise.all([api('sesiones'), api('dosf')]);
    if (s.estado !== 'bien' || d.estado !== 'bien') return;
    const t = el('table', null, el('thead', null, el('tr', null, ['Cuenta', 'Desde', 'Navegador', 'Última vez', 'Acciones'].map((x) => el('th', { texto: x })))));
    const tb = el('tbody');
    for (const x of s.datos.sesiones) tb.append(el('tr', null, el('td', { 'data-t': 'Cuenta' }, el('strong', { texto: x.usuario }), x.esta ? ' (esta)' : ''), el('td', { 'data-t': 'Desde', texto: x.ip }),
      el('td', { 'data-t': 'Navegador', texto: x.navegador }), el('td', { 'data-t': 'Última vez', texto: fecha(x.usada) }),
      el('td', { 'data-t': 'Acciones' }, x.esta ? '' : boton('Cerrar', '✖', () => haz('cierra-sesion', { id: x.id }, () => ir('seguridad')), 'chico', 'Cerrar la sesión de ' + x.ip))));
    t.append(tb);
    main.append(el('h2', { texto: 'Sesiones abiertas' }), t, el('div', { clase: 'fila' }, boton('Cerrar todas las demás de mi cuenta', '✖', () => haz('cierra-sesion', { id: 'todas' }, () => ir('seguridad')))));
    const dd = d.datos;
    main.append(el('h2', { texto: 'Desde dónde se entra al panel' }));
    const internet = dd.desde === 'todos';
    // (07/12/2026) tres: solo Tailscale, la red de casa (también una máquina
    // virtual con reenvío de puertos) o Internet; antes una casilla, y con
    // «la red de casa» guardar otra cosa (los minutos) lo pasaba a Tailscale
    const ahora = internet ? el('span', { clase: 'estado mal' }, '⚠ DESDE INTERNET')
      : dd.desde === 'local' ? el('span', { clase: 'estado bien' }, '✔ Solo desde la red de casa (y en el propio equipo)')
        : el('span', { clase: 'estado bien' }, '✔ Solo por Tailscale (y en el propio equipo)');
    const opc = (v, t) => el('option', { value: v, texto: t, selected: dd.desde === v });
    const fd = el('form', { clase: 'caja' },
      el('p', null, 'El panel está en el puerto ', el('strong', { texto: String(dd.puerto) }), ' (con nginx y TLS delante). Ahora se ve: ', ahora),
      el('label', { for: 's-de', texto: 'Desde dónde se abre el panel' }),
      el('select', { id: 's-de', name: 'desde' }, opc('tunel', 'Solo por Tailscale o WireGuard (lo recomendado)'), opc('local', 'Solo desde la red de casa (no desde Internet)'), opc('todos', 'Desde cualquier sitio (Internet)')),
      el('p', { clase: 'ayuda', texto: '⚠ Abierto a Internet, cualquiera puede intentar entrar (con la contraseña y el 2FA de por medio, y los vetos). Lo recomendado: solo por Tailscale. Cambiarlo pide el código de tu aplicación.' }),
      el('label', { for: 's-m', texto: 'La sesión caduca tras estos minutos sin usarla' }), el('input', { id: 's-m', name: 'min', inputmode: 'numeric', value: String(dd.sesion_min) }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✔ Guardar'),
        boton('Poner nginx delante (TLS)', '◉', async () => { const r = await haz('panel-nginx', {}); if (r.estado === 'bien') ir('seguridad'); }, '')));
    fd.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      const quiere = fd.desde.value;
      if (quiere === 'todos' && !internet && !(await pregunta('El panel se verá desde todo Internet: cualquiera podrá intentar entrar. ¿Seguro? (Lo recomendado es dejarlo solo por Tailscale.)', 'Abrir a Internet'))) return;
      haz('ajustes', { desde: quiere, sesion_min: fd.min.value.trim() }, () => ir('seguridad'));
    });
    main.append(fd);
    main.append(el('h2', { texto: 'El certificado del panel' }), el('div', { clase: 'caja' },
      dd.huella ? el('p', null, 'Huella SHA-256 (la que enseña el navegador la primera vez; en la consola: ADMIN PANEL huella):', el('br'), el('code', { clase: 'secreto', texto: dd.huella }))
        : el('p', { texto: 'Aún no hay: pulsa «Poner nginx delante».' })));
    const fdom = el('form', { clase: 'caja' }, el('h3', { texto: 'Un dominio para el panel (opcional)' }),
      el('p', { clase: 'ayuda', texto: 'Con un dominio que apunte a este servidor, el panel puede estar en panel.DOMINIO con un certificado de Let\'s Encrypt (hace falta el puerto 80 abierto).' }),
      el('label', { for: 's-d', texto: 'Dominio' }), el('input', { id: 's-d', name: 'dominio', placeholder: 'ejemplo.es', autocapitalize: 'none' }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton', type: 'submit' }, '◉ Pedir el certificado de panel.DOMINIO')));
    fdom.addEventListener('submit', (ev) => { ev.preventDefault(); tarea('panel-dominio', { dominio: fdom.dominio.value.trim().toLowerCase() }); });
    main.append(fdom);
    main.append(el('h2', { texto: 'El segundo paso (2FA)' }), el('div', { clase: 'caja' },
      el('p', null, siNo(true, 'Activo'), ` · Te quedan ${dd.codigos} códigos de recuperación.`),
      el('p', { clase: 'ayuda', texto: 'Si has perdido el móvil: entra con un código de recuperación y, en la consola, ADMIN PANEL 2fa TU-CUENTA para dar de alta el nuevo.' }),
      el('div', { clase: 'fila' }, boton('Códigos de recuperación nuevos', '✱', async () => { const r = await haz('codigos', {}); if (r.estado === 'bien') enseñaCodigos(r.texto, r.datos.codigos, () => ir('seguridad')); }))));
    const fc = el('form', { clase: 'caja' }, el('h2', { texto: 'Cambiar mi contraseña' }),
      el('label', { for: 'k-a', texto: 'La de ahora' }), el('input', { id: 'k-a', name: 'actual', type: 'password', autocomplete: 'current-password', required: true }),
      el('label', { for: 'k-n', texto: 'La nueva (8 letras o más)' }), el('input', { id: 'k-n', name: 'nueva', type: 'password', autocomplete: 'new-password', required: true, minlength: 8 }),
      el('label', { for: 'k-o', texto: 'La nueva, otra vez' }), el('input', { id: 'k-o', name: 'otra', type: 'password', autocomplete: 'new-password', required: true, minlength: 8 }),
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '✔ Cambiar')));
    fc.addEventListener('submit', (ev) => { ev.preventDefault(); haz('clave', { actual: fc.actual.value, nueva: fc.nueva.value, otra: fc.otra.value }, () => fc.reset()); });
    main.append(fc);
  }

  /* ---- Importar de aaPanel ---- */
  function importar() {
    titulo('Importar de aaPanel', '⇩');
    const sal = el('div');
    const fi = el('input', { type: 'file', id: 'i-f', accept: '.db' });
    const f = el('form', { clase: 'caja' },
      el('p', { texto: 'Trae la lista de webs y de bases de datos de un aaPanel, y crea aquí lo mismo (vacío: los archivos y los datos se pasan aparte). El aaPanel de origen no se toca.' }),
      el('p', { clase: 'ayuda', texto: 'En el servidor de aaPanel, el archivo es /www/server/panel/data/default.db (bájalo con SFTP).' }),
      el('label', { for: 'i-f', texto: 'El archivo default.db' }), fi,
      el('div', { clase: 'fila' }, el('button', { clase: 'boton primario', type: 'submit' }, '➜ Mirar qué hay')), sal);
    let datos = null;
    f.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      if (!fi.files[0]) return;
      datos = await fi.files[0].arrayBuffer();
      const r = await api('importa', { aplica: 'no' }, { binario: datos });
      if (r.estado !== 'bien') return aviso(r.texto, false);
      pintaImporta(sal, r, async () => {
        const x = await haz('importa', { aplica: 'si' }, null, { binario: datos });
        if (x.estado === 'bien') pintaImporta(sal, x, null);
      });
    });
    main.append(f);
  }
  function pintaImporta(sal, r, aplica) {
    const d = r.datos;
    sal.replaceChildren(el('p', { texto: r.texto }), el('h3', { texto: 'Webs' }),
      el('ul', null, d.webs.map((w) => el('li', null, el('strong', { texto: w.nombre }), w.dominio ? (w.www ? ' (con www)' : '') : ' — ' + w.no, w.hecho ? ' → ' + w.hecho : ''))),
      el('h3', { texto: 'Bases de datos' }),
      el('ul', null, d.bases.map((b) => el('li', null, el('strong', { texto: b.nombre }), ' (usuario ' + (b.usuario || b.nombre) + ')', b.no ? ' — ' + b.no : '', b.hecho ? ' → ' + b.hecho : '', b.clave ? el('span', { clase: 'secreto', texto: ' contraseña: ' + b.clave }) : ''))),
      aplica ? el('div', { clase: 'fila' }, boton('Importar', '⇩', aplica, 'primario')) : '');
  }

  /* (el apartado, también por la dirección: #webs) */
  window.addEventListener('hashchange', () => { const a = location.hash.slice(1); if (csrf && APARTADOS[a] && a !== apartado) ir(a); });
  arranca();
})();
