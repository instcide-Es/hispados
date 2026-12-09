# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# nucleo64/programas/wddm/fuzz_pe.py - WDDMD: el aguante del cargador de
# .sys (pe64.c) con archivos estropeados a propósito. Lo lanza prueba_pe.sh
# (sin root).
#
#   python3 -I fuzz_pe.py WDDMD [--semilla S] [--casos N] [--tiempo T] [--caso I] [--guarda DIR]
#
# El PE de partida lo FABRICA este programa (cabeceras, .text, .rdata con
# importaciones de ntoskrnl.exe y HAL.dll, .data con la «galleta», .reloc y
# la configuración de carga): no se usa ni se mira ningún .sys de fuera.
# Cada caso cambia campos concretos a valores que suelen romper cargadores,
# mete octetos al azar o corta el archivo; los casos 1 y 2 son fijos (la
# cabecera más grande que la imagen; miles de importaciones). Todo sale de
# la semilla (--caso I rehace uno). Cada caso va a «wddmd --mira» (no
# ejecuta nada del driver ni pide root) con tope de tiempo: tiene que acabar
# con 0 o 1.
import os, random, struct, subprocess, sys, tempfile, shutil, time

BASE = 0x140000000
TAM = 0x5000

def fabrica():
    f = bytearray(0xE00)
    campos = {}
    def pon(nombre, off, fmt, v):
        struct.pack_into('<' + fmt, f, off, v)
        campos[nombre] = (off, struct.calcsize('<' + fmt))
    f[0:2] = b'MZ'
    pon('e_lfanew', 0x3C, 'I', 0x80)
    pe = 0x80
    f[pe:pe + 4] = b'PE\0\0'
    pon('maquina', pe + 4, 'H', 0x8664)
    pon('nsec', pe + 6, 'H', 4)
    pon('topc', pe + 20, 'H', 240)
    pon('caract', pe + 22, 'H', 0x22)
    op = pe + 24
    pon('magia', op, 'H', 0x20B)
    pon('entrada', op + 16, 'I', 0x1000)
    pon('base', op + 24, 'Q', BASE)
    pon('tam', op + 56, 'I', TAM)
    pon('cab', op + 60, 'I', 0x400)
    pon('ndir', op + 108, 'I', 16)
    dirs = {1: (0x2000, 60), 5: (0x4000, 24), 10: (0x2300, 0x70)}
    for i in range(16):
        r, n = dirs.get(i, (0, 0))
        pon('dir%d_rva' % i, op + 112 + 8 * i, 'I', r)
        pon('dir%d_tam' % i, op + 112 + 8 * i + 4, 'I', n)
    sec = op + 240
    secciones = [(b'.text', 0x1000, 0x200, 0x400, 0x60000020),
                 (b'.rdata', 0x2000, 0x400, 0x600, 0x40000040),
                 (b'.data', 0x3000, 0x200, 0xA00, 0xC0000040),
                 (b'.reloc', 0x4000, 0x200, 0xC00, 0x42000040)]
    for i, (nom, va, n, ro, car) in enumerate(secciones):
        s = sec + 40 * i
        f[s:s + 8] = nom.ljust(8, b'\0')
        pon('s%d_vt' % i, s + 8, 'I', n)
        pon('s%d_va' % i, s + 12, 'I', va)
        pon('s%d_rt' % i, s + 16, 'I', n)
        pon('s%d_ro' % i, s + 20, 'I', ro)
        pon('s%d_car' % i, s + 36, 'I', car)
    def rva(v):
        for (_, va, n, ro, _) in secciones:
            if va <= v < va + n: return ro + v - va
        raise ValueError(hex(v))
    f[rva(0x1000)] = 0xC3
    pon('puntero', rva(0x1100), 'Q', BASE + 0x1000)
    nombres = {}
    o = 0x2100
    for n in (b'ExAllocatePoolWithTag', b'KeSetEvent', b'NoLoTieneNadie', b'KeStallExecutionProcessor'):
        nombres[n] = o
        f[rva(o) + 2:rva(o) + 2 + len(n)] = n
        o += (2 + len(n) + 1 + 1) & ~1
    f[rva(0x2200):rva(0x2200) + 13] = b'ntoskrnl.exe\0'
    f[rva(0x2210):rva(0x2210) + 8] = b'HAL.dll\0'
    ilt1 = [nombres[b'ExAllocatePoolWithTag'], nombres[b'KeSetEvent'], (1 << 63) | 5, nombres[b'NoLoTieneNadie']]
    ilt2 = [nombres[b'KeStallExecutionProcessor']]
    for k, v in enumerate(ilt1):
        pon('ilt1_%d' % k, rva(0x2040 + 8 * k), 'Q', v); struct.pack_into('<Q', f, rva(0x2080 + 8 * k), v)
    for k, v in enumerate(ilt2):
        pon('ilt2_%d' % k, rva(0x20C0 + 8 * k), 'Q', v); struct.pack_into('<Q', f, rva(0x20E0 + 8 * k), v)
    for j, (ilt, nom, iat) in enumerate(((0x2040, 0x2200, 0x2080), (0x20C0, 0x2210, 0x20E0))):
        d = 0x2000 + 20 * j
        pon('imp%d_ilt' % j, rva(d), 'I', ilt)
        pon('imp%d_nom' % j, rva(d + 12), 'I', nom)
        pon('imp%d_iat' % j, rva(d + 16), 'I', iat)
    pon('lc_tam', rva(0x2300), 'I', 0x70)
    pon('lc_galleta', rva(0x2358), 'Q', BASE + 0x3000)
    pon('galleta', rva(0x3000), 'Q', 0x2B992DDFA232)
    pon('r0_pag', rva(0x4000), 'I', 0x1000); pon('r0_tam', rva(0x4004), 'I', 12)
    pon('r0_e0', rva(0x4008), 'H', 0xA000 | 0x100); pon('r0_e1', rva(0x400A), 'H', 0)
    pon('r1_pag', rva(0x400C), 'I', 0x2000); pon('r1_tam', rva(0x4010), 'I', 12)
    pon('r1_e0', rva(0x4014), 'H', 0xA000 | 0x358); pon('r1_e1', rva(0x4016), 'H', 0)
    campos['nombre_imp'] = (rva(nombres[b'KeSetEvent']) + 2, 10)
    campos['nombre_dll'] = (rva(0x2200), 12)
    return f, campos

def cabecera_grande():
    f, c = fabrica()
    f = f + bytearray((8 << 20) - len(f))
    struct.pack_into('<I', f, c['tam'][0], 0x1000)
    struct.pack_into('<I', f, c['cab'][0], 8 << 20)
    return f

def importaciones_sin_fin(ndesc=4000, ilt_n=8 << 20):
    NOMBRE, DESC, ILT, IAT, tam = 0x1000, 0x2000, 0x100000, 0x1000000, 0x2000000
    nsec = 2 + ilt_n // 4096 + 1
    cab = 0x80 + 24 + 240 + 40 * nsec
    H = (cab + 0xFFF) & ~0xFFF
    desc = b''.join(struct.pack('<IIIII', ILT, 0, 0, NOMBRE + 2, IAT) for _ in range(ndesc)) + bytes(20)
    desc += bytes((-len(desc)) % 4096)
    secs = [(NOMBRE, 4096, H, 4096), (DESC, len(desc), H + 4096, len(desc))]
    secs += [(ILT + k * 4096, 4096, H + 4096 + len(desc), 4096) for k in range(ilt_n // 4096)]
    secs.append((IAT, ilt_n + 8, 0, 0))
    f = bytearray(H)
    f[0:2] = b'MZ'; struct.pack_into('<I', f, 0x3C, 0x80)
    f[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HH', f, 0x84, 0x8664, len(secs)); struct.pack_into('<H', f, 0x94, 240)
    op = 0x98
    struct.pack_into('<H', f, op, 0x20B); struct.pack_into('<Q', f, op + 24, BASE)
    struct.pack_into('<II', f, op + 56, tam, H); struct.pack_into('<I', f, op + 108, 16)
    struct.pack_into('<II', f, op + 112 + 8, DESC, len(desc))
    struct.pack_into('<II', f, op + 112 + 40, 0x1800, 8)
    for i, (va, vt, ro, rt) in enumerate(secs):
        struct.pack_into('<8sIIII', f, op + 240 + 40 * i, b'.s', vt, va, rt, ro)
    f += b'\0\0A\0' + bytes(4092) + desc + struct.pack('<Q', NOMBRE) * 512
    struct.pack_into('<II', f, H + 0x800, 0x1000, 8)
    return f

def interesantes(n, tam_arch):
    tope = (1 << (8 * n)) - 1
    v = [0, 1, 2, 7, 8, 0x7F, 0x80, 0xFF, 0x100, 0xFFF, 0x1000, 0x1001, TAM - 1, TAM, TAM + 1, TAM - 8, TAM - 7,
         tam_arch - 1, tam_arch, tam_arch + 1, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000,
         0xFFFFFFF0, 0xFFFFFFF8, 0xFFFFFFFF, 0x20000000, 0x20000001, 1 << 63, (1 << 64) - 1, BASE, BASE + TAM]
    return [x & tope for x in v]

def caso(semilla, i):
    if i == 0: return 'sin tocar', bytes(fabrica()[0])
    if i == 1: return 'cabecera mayor que la imagen', bytes(cabecera_grande())
    if i == 2: return 'importaciones sin fin', bytes(importaciones_sin_fin())
    r = random.Random(semilla * 1000003 + i)
    f, c = fabrica()
    nombres = sorted(c)
    que = []
    for _ in range(r.choice((1, 1, 1, 2, 2, 3))):
        clase = r.random()
        if clase < 0.75:
            nom = r.choice(nombres); off, n = c[nom]
            if nom in ('nombre_imp', 'nombre_dll'):
                v = r.choice((b'\n', b'\r', b'\x1b[2J', b'\nwddm: LISTO 1 1\n', b'\xff' * n))
                f[off:off + min(n, len(v))] = v[:n]; que.append('%s=%r' % (nom, v[:n]))
                continue
            old = int.from_bytes(f[off:off + n], 'little')
            v = r.choice(interesantes(n, len(f)) + [old + 1, old - 1, old ^ (1 << r.randrange(8 * n)), r.getrandbits(8 * n)])
            v &= (1 << (8 * n)) - 1
            f[off:off + n] = v.to_bytes(n, 'little'); que.append('%s=%#x' % (nom, v))
        elif clase < 0.9:
            for _ in range(r.randint(1, 8)):
                p = r.randrange(len(f)); f[p] = r.randrange(256)
            que.append('octetos')
        else:
            n = r.randint(0x1F0, len(f) - 1); f = f[:n]; que.append('cortado a %#x' % n)
    return ', '.join(que), bytes(f)

def main(a):
    if not a: print('uso: fuzz_pe.py WDDMD [--semilla S] [--casos N] [--tiempo T] [--caso I] [--guarda DIR]'); return 2
    wddmd = a[0]; semilla, casos, tope, solo, guarda = 1, 600, 10.0, None, None
    k = 1
    while k < len(a):
        o = a[k]; v = a[k + 1] if k + 1 < len(a) else None
        if o == '--semilla': semilla = int(v)
        elif o == '--casos': casos = int(v)
        elif o == '--tiempo': tope = float(v)
        elif o == '--caso': solo = int(v)
        elif o == '--guarda': guarda = v
        else: print('fuzz_pe: no sé qué es', o); return 2
        k += 2
    d = tempfile.mkdtemp(prefix='fuzz_pe.')
    mal, cuenta = 0, {}
    lista = [solo] if solo is not None else range(casos + 3)
    t0 = time.time()
    try:
        for i in lista:
            nom, datos = caso(semilla, i)
            ruta = os.path.join(d, 'caso%04d.sys' % i)
            with open(ruta, 'wb') as fa: fa.write(datos)
            try:
                p = subprocess.run([wddmd, '--mira', ruta], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=tope)
                rc, sal = p.returncode, p.stdout
            except subprocess.TimeoutExpired as e:
                rc, sal = 'tope de %gs' % tope, e.stdout or b''
            texto = sal.decode('utf-8', 'replace')
            lineas = texto.splitlines()
            ult = lineas[-1][6:] if lineas else ''
            if rc not in (0, 1):
                mal += 1
                print('  MAL:  caso %d (%s): acaba con %s; %s' % (i, nom[:80], rc, ult[:100]))
                if guarda:
                    os.makedirs(guarda, exist_ok=True); shutil.copy(ruta, os.path.join(guarda, 'caso%04d.sys' % i))
            else:
                clave = ult.split(': ', 1)[-1] if rc == 1 else 'carga'
                cuenta[clave] = cuenta.get(clave, 0) + 1
                if i == 0 and (rc != 0 or 'pide 5 funciones' not in texto or 'faltan 2' not in texto):
                    mal += 1; print('  MAL:  el PE de partida no carga como debe: %s' % ult)
            os.unlink(ruta)
    finally:
        shutil.rmtree(d, ignore_errors=True)
    n = len(lista)
    print('  cómo acaban: ' + '; '.join('%s %d' % (k, v) for k, v in sorted(cuenta.items(), key=lambda x: -x[1])))
    print('fuzz_pe: semilla %d, %d casos en %.0f s: %d bien, %d mal' % (semilla, n, time.time() - t0, n - mal, mal))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
