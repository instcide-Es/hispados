// Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
// capturas.js BASE SECRETO SALIDA [PLAYWRIGHT] - el Panel Hispa: entra por la
// página (usuario, contraseña y el código TOTP, calculado aquí) y saca las
// capturas de cada apartado: claro y oscuro, escritorio (1280) y móvil (390).
'use strict';
const crypto = require('crypto');
const [, , BASE, SEC, SAL, PW] = process.argv;
const { chromium } = require(PW || '/root/node_modules/playwright-core');

function totp(sec) {
  const A = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';
  let bits = '';
  for (const c of sec) bits += A.indexOf(c).toString(2).padStart(5, '0');
  const k = Buffer.from(bits.match(/.{8}/g).map((b) => parseInt(b, 2)));
  const m = Buffer.alloc(8);
  m.writeBigUInt64BE(BigInt(Math.floor(Date.now() / 30000)));
  const h = crypto.createHmac('sha1', k).update(m).digest();
  const o = h[19] & 15;
  return String((h.readUInt32BE(o) & 0x7fffffff) % 1000000).padStart(6, '0');
}

(async () => {
  const nav = await chromium.launch({ executablePath: process.env.CHROME || '/usr/bin/google-chrome', args: ['--no-sandbox'] });
  const quien = [['escritorio', { width: 1280, height: 900 }, false], ['movil', { width: 390, height: 844 }, true]];
  let usado = '';
  for (const [nombre, tam, movil] of quien) {
    for (const tema of ['claro', 'oscuro']) {
      const ctx = await nav.newContext({ viewport: tam, colorScheme: tema === 'oscuro' ? 'dark' : 'light', isMobile: movil, hasTouch: movil, deviceScaleFactor: movil ? 2 : 1, locale: 'es-ES' });
      const p = await ctx.newPage();
      await p.goto(BASE + '/');
      await p.waitForSelector('#e-u');
      if (nombre === 'escritorio' && tema === 'claro') await p.screenshot({ path: `${SAL}/00-entrar-${nombre}-${tema}.png` });
      await p.fill('#e-u', 'anamaria');
      await p.fill('#e-c', 'Clave-ñ€9x');
      await p.click('button[type=submit]');
      await p.waitForSelector('#c-2');
      if (nombre === 'escritorio' && tema === 'claro') await p.screenshot({ path: `${SAL}/01-segundo-paso-${nombre}-${tema}.png` });
      // (un código que no se haya usado ya: si es el de antes, al siguiente)
      while (totp(SEC) === usado) await new Promise((r) => setTimeout(r, 1000));
      usado = totp(SEC);
      await p.fill('#c-2', usado);
      await p.click('button[type=submit]');
      await p.waitForSelector('#b-salir:not([hidden])');
      const aps = ['inicio', 'servicios', 'cortafuegos', 'registros', 'webs', 'bases', 'archivos', 'tareas', 'copias', 'actualizaciones', 'seguridad', 'importar'];
      let n = 2;
      for (const a of aps) {
        await p.evaluate((x) => { location.hash = x; }, a);
        await p.waitForFunction((x) => document.querySelector(`button[data-ir="${x}"][aria-current="page"]`), a);
        await p.waitForSelector('main h1');
        await p.waitForTimeout(a === 'inicio' ? 3600 : 900);
        await p.screenshot({ path: `${SAL}/${String(n).padStart(2, '0')}-${a}-${nombre}-${tema}.png`, fullPage: nombre === 'escritorio' });
        n++;
      }
      if (movil && tema === 'claro') {
        await p.goto(BASE + '/#inicio');
        await p.waitForSelector('#b-menu:not([hidden])');
        await p.click('#b-menu');
        await p.waitForTimeout(300);
        await p.screenshot({ path: `${SAL}/${String(n).padStart(2, '0')}-menu-${nombre}-${tema}.png` });
      }
      await ctx.close();
    }
  }
  await nav.close();
})().catch((e) => { console.error(e); process.exit(1); });
