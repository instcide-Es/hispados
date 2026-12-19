#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/pruebas/pruebas_puras.py - pruebas del firmador SIN la Pi ni las
# llaves de verdad. Hace unas llaves de prueba y una carpeta de estado propia (por
# variables de entorno HISPA_FIRMA_BASE y FIRMAPQ), e importa pi/hispa_firma.py
# para probar sus funciones puras: la limpieza del terminal (F-1), el no bajar de
# serie/replay (F-2), los permisos de un solo uso y las fechas (F-3), que el
# resumen enseña las líneas enteras (F-4), la lista cerrada de claves del .HPQ
# (F-7) y el reloj (F-6). Corre en el VPS o el E14 (python3-cryptography + FIRMAPQ).
#
#   FIRMAPQ=/ruta/FIRMAPQ python3 -I pruebas_puras.py
# (si no se da FIRMAPQ, se compila de las fuentes de la rama con --fuentes DIR)
import os
import re
import shutil
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))


def monta(base):
    """unas llaves y un estado de prueba en BASE; devuelve (modulo, k, pub)"""
    for sub in ('llaves', 'estado', 'trabajo'):
        os.makedirs(os.path.join(base, sub), exist_ok=True)
    from cryptography.hazmat.primitives.asymmetric import ed25519
    from cryptography.hazmat.primitives import serialization as s
    kk = ed25519.Ed25519PrivateKey.generate()
    open(os.path.join(base, 'llaves', 'familia-ed25519.key'), 'w').write(
        kk.private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex() + '\n')
    fpq = os.environ['FIRMAPQ']
    subprocess.run([fpq, 'clave', os.path.join(base, 'llaves', 'hispa64-catalogo.mldsa65')],
                   check=True, capture_output=True)
    pub = subprocess.run([fpq, 'publica', os.path.join(base, 'llaves', 'hispa64-catalogo.mldsa65')],
                         check=True, capture_output=True, text=True).stdout.strip()
    open(os.path.join(base, 'hispa64-catalogo.mldsa65.pub'), 'w').write(pub)
    os.environ['HISPA_FIRMA_BASE'] = base
    sys.path.insert(0, os.path.join(AQUI, '..', 'pi'))
    import hispa_firma as H
    k = H.privada_ed()
    return H, k, H.publica_ed(k)


OK = []
MAL = []


def comp(nombre, cond):
    (OK if cond else MAL).append(nombre)
    print(('BIEN ' if cond else 'MAL  ') + nombre)


def lanza(nombre, f, *a):
    """espera que f(*a) levante Rechazo"""
    try:
        f(*a)
    except Exception as x:
        comp('%s -> rechazado: %s' % (nombre, str(x)[:80]), x.__class__.__name__ == 'Rechazo')
        return
    comp(nombre + ' -> NO rechazó (mal)', False)


def main():
    base = tempfile.mkdtemp(prefix='hf-puras-')
    try:
        H, k, pub = monta(base)
        fpq = os.environ['FIRMAPQ']

        def firma_ed(txt):
            return b'ed25519 ' + k.sign(txt).hex().encode() + b'\r\n'

        # ---- F-1 limpio ----
        comp('F-1 limpio quita ESC/bidi/0x80-0x9f',
             H.limpio('a\x1b[2Jb‮c\x9fd\x07e') == 'a?[2Jb?c?d?e')
        comp('F-1 limpio deja español y tabulador', H.limpio('Año\tℓ') == 'Año\t?')
        comp('F-1 tiene_control detecta ESC', H.tiene_control('x\x1by') and not H.tiene_control('hola añejo'))

        # ---- F-6 reloj_contra ----
        lanza('F-6 serie muy por delante del reloj', H.reloj_contra, H.ahora() + 3 * 86400)
        H.reloj_contra(H.ahora())      # (no debe levantar)
        comp('F-6 serie normal no levanta', True)

        # ---- F-3 id_viejo ----
        import time
        hoy = time.strftime('%Y%m%d-%H%M%S')
        viejo = time.strftime('%Y%m%d-%H%M%S', time.localtime(time.time() - 60 * 3600))
        comp('F-3 id de hace 60 h es viejo', H.id_viejo(viejo + '-aaaaaa'))
        comp('F-3 id de ahora no es viejo', not H.id_viejo(hoy + '-aaaaaa'))
        comp('F-3 id con fecha del futuro es viejo', H.id_viejo('29991231-000000-aaaaaa'))

        # ---- F-7 lee_hpq con clave desconocida ----
        base_hpq = (b'HPQ 1\r\nnombre=escdia\r\nversion=28200\r\n'
                    b'descripcion=x\r\nnecesita=\r\nchoca=\r\n'
                    b'archivo=\\HISPA\\ESCUDO\\FIRMAS\\DIA.ESC 3 ' + H.sha(b'abc').encode() + b'\r\nfin\r\nabc')
        H.lee_hpq(base_hpq, 'ok')      # no levanta
        comp('F-7 .HPQ normal se lee', True)
        malo = base_hpq.replace(b'necesita=\r\n', b'necesita=\r\nmalicia=1\r\n')
        lanza('F-7 .HPQ con clave desconocida (malicia=)', H.lee_hpq, malo, 'malo')

        # ---- catálogo de Pentium de juguete para F-2/F-4 ----
        def cat_pentium(serie, extra=b''):
            filas = [b'HPQ-CATALOGO 1', b'serie=%d' % serie,
                     b'paquete=base 0.8.30 BASE.HPQ 100 ' + b'a' * 64 + b' El sistema base',
                     b'tipo=base sistema']
            if extra:
                filas.append(extra)
            return b'\r\n'.join(filas) + b'\r\n'

        ser0 = H.ahora()
        antes = cat_pentium(ser0)
        p = {'ANTES.TXT': antes, 'ANTES.FIR': firma_ed(antes),
             'CATALOGO.TXT': cat_pentium(ser0, b'grupo=oficina pluma Toda la Oficina|Pluma')}
        info, sale = H.firma_pentium(p, k, pub, {'tipo': 'pentium'})
        comp('F-2 pentium: firma y verifica',
             info['estado'] == 'firmado' and H.comprueba_ed(pub, H.fir_ed(sale['CATALOGO.FIR'], 'x'), sale['CATALOGO.TXT']))
        comp('F-2 pentium: visto-pentium quedó en la serie NUEVA (no en la de antes)',
             H.lee_num('visto-pentium') == int(info['serie']) and int(info['serie']) > ser0)
        # replay del ANTES viejo: ahora tiene que rechazarlo
        lanza('F-2 pentium: reenvío del catálogo publicado viejo', H.firma_pentium,
              {'ANTES.TXT': antes, 'ANTES.FIR': firma_ed(antes),
               'CATALOGO.TXT': cat_pentium(ser0 + 1)}, k, pub, {'tipo': 'pentium'})

        # ---- F-4 resumen_pentium: línea entera y limpia ----
        larga = b'grupo=oficina ' + b','.join(b'p%02d' % i for i in range(40)) + b' ' + b'X' * 300
        sucia = b'tipo=base sistema\x1b[2J'   # (con ESC: el resumen no debe dejarlo salir)
        p2 = {'ANTES.TXT': antes, 'ANTES.FIR': firma_ed(antes),
              'CATALOGO.TXT': cat_pentium(ser0, larga)}
        # (reseteo el visto para poder volver a leer ANTES en el resumen)
        H.pon_num('visto-pentium', 0)
        res = H.resumen_pentium(p2, pub)
        comp('F-4 resumen enseña la línea grupo= ENTERA (no cortada a 150)', (b'X' * 300).decode() in res)
        comp('F-1 resumen sin caracteres de control', not H.tiene_control(res))

        # ---- F-2 versiones ----
        def ver(firmado, cpu=b'386'):
            cuerpo = (b'firmado=%d\r\n[0.9.37]\r\ncpu=%s\r\nedicion=Hispa-386\r\n' % (firmado, cpu))
            f = k.sign(H.ETIQUETA_V + cuerpo)
            return cuerpo + b'firma=ed25519 ' + f.hex().encode() + b'\r\n'
        v0 = ver(ser0)
        pv = {'ANTES.TXT': v0, 'NUEVO.TXT': b'[0.9.37]\r\ncpu=486\r\nedicion=Hispa-486\r\n'}
        infv, salev = H.firma_versiones_nuevo(pv, k, pub, {'tipo': 'versiones'})
        comp('F-2 versiones: firma y sube visto a firmado nuevo',
             infv['estado'] == 'firmado' and H.lee_num('visto-versiones') == int(infv['serie']))
        lanza('F-2 versiones: reenvío del publicado viejo', H.firma_versiones_nuevo,
              {'ANTES.TXT': v0, 'NUEVO.TXT': b'[0.9.37]\r\ncpu=386\r\n'}, k, pub, {'tipo': 'versiones'})

        # ---- F-2 Hispa-64: refirma de uno más viejo que el último publicado ----
        def cat_h64(serie):
            filas = ['HISPA64-CATALOGO 1', 'serie=%d' % serie,
                     'sistema=0.17.0 SISTEMA-0.17.0.H64 1000 ' + 'a' * 64]
            return (''.join(x + '\r\n' for x in filas)).encode('utf-8')

        def fir_h64(txt):
            with tempfile.TemporaryDirectory() as d:
                c = os.path.join(d, 'c')
                open(c, 'wb').write(txt)
                fq = subprocess.run([fpq, 'firma', os.path.join(base, 'llaves', 'hispa64-catalogo.mldsa65'), c],
                                    check=True, capture_output=True, text=True).stdout.strip()
            return b'ed25519 ' + k.sign(txt).hex().encode() + b'\r\n' + b'mldsa65 ' + fq.encode() + b'\r\n'

        c18 = cat_h64(ser0 + 1000)           # (una "0.18", serie alta)
        p18 = {'CATALOGO.TXT': c18}
        H.pon_num('visto-h64', 0)
        H.pon_num('serie-h64', 0)
        inf18, sale18 = H.firma_h64(p18, k, pub, {'tipo': 'h64'})
        comp('F-2 h64: publica una serie alta', inf18['estado'] == 'firmado' and H.lee_num('serie-h64') == ser0 + 1000)
        # ahora una refirma de una "0.17" vieja (serie menor): downgrade -> rechazo
        c17 = cat_h64(ser0 + 10)
        lanza('F-2 h64-refirma: catálogo más viejo que el último publicado', H.firma_h64_refirma,
              {'ANTES.TXT': c17, 'ANTES.FIR': fir_h64(c17)}, k, pub, {'tipo': 'h64-refirma'})
        # una refirma del publicado (serie alta) sí vale
        inf18r, sale18r = H.firma_h64_refirma({'ANTES.TXT': c18, 'ANTES.FIR': fir_h64(c18)}, k, pub, {'tipo': 'h64-refirma'})
        comp('F-2 h64-refirma del publicado (serie alta) sí firma', inf18r['estado'] == 'firmado')

        # ---- F-9: firma OK + el envío falla -> la 2.ª vuelta REENVÍA, no rechaza ----
        ser9 = H.ahora() + 5
        H.pon_num('visto-pentium', 0); H.pon_num('serie-pentium', 0)
        a9 = cat_pentium(ser9)
        cab9 = {'tipo': 'pentium'}
        p9 = {'ANTES.TXT': a9, 'ANTES.FIR': firma_ed(a9), 'CATALOGO.TXT': cat_pentium(ser9, b'grupo=g a Una')}
        import time as _t
        id9 = _t.strftime('%Y%m%d-%H%M%S') + '-ab12cd'
        info_a, arch_a = H.procesa(id9, cab9, p9, k, pub)      # firma y guarda en firmados/ID
        comp('F-9 procesa firma y lo guarda (firmados/ID/META.json)',
             info_a['estado'] == 'firmado' and os.path.exists(os.path.join(H.FIRMADOS, id9, 'META.json')))
        lanza('F-9 una re-firma directa ahora rechazaría (serie ya subida)', H.firma_pentium, p9, k, pub, cab9)
        info_b, arch_b = H.firma_o_recupera(id9, cab9, p9, k, pub)
        comp('F-9 firma_o_recupera REENVÍA lo firmado (no re-firma, no rechaza)',
             info_b['estado'] == 'firmado' and arch_b.get('CATALOGO.FIR') == arch_a['CATALOGO.FIR']
             and arch_b.get('CATALOGO.TXT') == arch_a['CATALOGO.TXT'])

        # ---- F-4b: en versiones.txt el ORDEN importa (secciones intercambiadas) ----
        def ver_multi(lineas, firmado):
            cuerpo = ('firmado=%d\r\n' % firmado).encode() + b''.join(l + b'\r\n' for l in lineas)
            f = k.sign(H.ETIQUETA_V + cuerpo)
            return cuerpo + b'firma=ed25519 ' + f.hex().encode() + b'\r\n'
        L386 = [b'[386]', b'cpu=386', b'paquete=http://x/a.paq']
        L486 = [b'[486]', b'cpu=486', b'paquete=http://x/b.paq']
        base_m = ver_multi(L386 + L486, H.ahora())
        nuevo_m = b''.join(l + b'\r\n' for l in (L486 + L386))   # mismas líneas, orden cambiado
        H.pon_num('visto-versiones', 0)
        res = H.resumen_versiones({'ANTES.TXT': base_m, 'NUEVO.TXT': nuevo_m}, pub)
        comp('F-4b resumen DETECTA el reorden de secciones (no dice «solo firmado=»)',
             'ninguna línea cambia' not in res and ('- ' in res or '+ ' in res))

        # ---- menor 1: las tildes del catálogo de Pentium (cp437) no salen «?» ----
        H.pon_num('visto-pentium', 0)
        linea = b'grupo=g a ' + 'Año'.encode('cp437')
        res = H.resumen_pentium({'ANTES.TXT': a9, 'ANTES.FIR': firma_ed(a9),
                                 'CATALOGO.TXT': cat_pentium(ser9, linea)}, pub)
        comp('menor-1 las tildes cp437 del catálogo Pentium salen bien (no «?»)', 'Año' in res)

        # ---- menor 2: reloj_ok devuelve si|no|nose ----
        comp('menor-2 reloj_ok devuelve si|no|nose', H.reloj_ok() in ('si', 'no', 'nose'))

        print('\n==== %d BIEN, %d MAL' % (len(OK), len(MAL)))
        return 1 if MAL else 0
    finally:
        shutil.rmtree(base, ignore_errors=True)


if __name__ == '__main__':
    if 'FIRMAPQ' not in os.environ:
        sys.exit('da FIRMAPQ=/ruta/al/FIRMAPQ (compilado de castel/nucleo64/firma/firmapq.c + mldsa65.c)')
    sys.exit(main())
