#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""suite_rapida_informe.py - las cuentas de la suite rápida (suite_rapida.sh).

  plan PARTE...      el plan: «parte plazo pesada» por línea, las largas primero
                     (por lo que tardaron la otra vez, suite_rapida_tiempos.txt)
  repetir            las partes que hay que repetir (fallaron o no acabaron),
                     sin las que fallan solo por el entorno del PC
  informe            el informe de texto, la línea SUITE y el código de salida

Los resultados de cada parte (res/PARTE.INTENTO.rc: «código segundos inicio
fin»; res/PARTE.INTENTO.log: lo que escribió pruebas.sh). Estados:

  BIEN        acabó con «== N bien, 0 mal ==» y código 0
  MAL         alguna línea FAIL (o acabó sin su resumen, o con otro código)
  ENTORNO     todas sus líneas FAIL son de las que suite_rapida_entorno.txt
              dice que no se pueden en el PC («NO SE PUDO (entorno)»)
  PLAZO       no acabó en su plazo (timeout: código 124 o 137)
  SIN         no llegó a correr (o no hay su resultado)
  FRÁGIL      falló (o no acabó) a la primera y salió BIEN a la segunda
"""
import os
import re
import sys

RESUMEN = re.compile(r'^== (\d+) bien, (\d+) mal ==$')
FALLO = re.compile(r'^  FAIL (.*)$')
SALTO = re.compile(r'(se salta|se saltan|\bSALTA\b)')


def lee_tiempos(ruta):
    t = {}
    if ruta and os.path.exists(ruta):
        for l in open(ruta, encoding='utf-8'):
            l = l.split('#')[0].split()
            if len(l) >= 2 and l[1].isdigit():
                t[l[0]] = int(l[1])
    return t


def lee_entorno(ruta):
    """«parte<TAB>expresión<TAB>motivo»: las líneas FAIL que no son del código"""
    e = []
    if ruta and os.path.exists(ruta):
        for l in open(ruta, encoding='utf-8'):
            if not l.strip() or l.startswith('#'):
                continue
            c = l.rstrip('\n').split('\t')
            if len(c) >= 3:
                e.append((c[0], re.compile(c[1]), c[2]))
    return e


def lee_plan(ruta):
    plan = []
    for l in open(ruta, encoding='utf-8'):
        c = l.split()
        if len(c) >= 3:
            plan.append((c[0], int(c[1]), c[2] == '1'))
    return plan


def mira(res, parte, intento, entorno):
    """el estado de un intento: (estado, segundos, bien, mal, fallos, motivos)"""
    rc_f = os.path.join(res, '%s.%d.rc' % (parte, intento))
    log_f = os.path.join(res, '%s.%d.log' % (parte, intento))
    if not os.path.exists(rc_f):
        return None
    c = open(rc_f).read().split()
    rc, seg = int(c[0]), int(c[1]) if len(c) > 1 else 0
    resumen, fallos, saltos = None, [], []
    if os.path.exists(log_f):
        for l in open(log_f, encoding='utf-8', errors='replace'):
            l = l.rstrip('\n')
            m = RESUMEN.match(l)
            if m:
                resumen = (int(m.group(1)), int(m.group(2)))
            m = FALLO.match(l)
            if m:
                fallos.append(m.group(1))
            elif SALTO.search(l) and not l.startswith('  OK') and l.strip() not in saltos:
                saltos.append(l.strip())
    bien, mal = resumen if resumen else (0, len(fallos))
    motivos = []
    if rc in (124, 137):
        estado = 'PLAZO'
    elif resumen and mal == 0 and rc == 0 and not fallos:
        estado = 'BIEN'
    elif fallos:
        estado = 'ENTORNO'
        for f in fallos:
            m = [mot for p, ex, mot in entorno if p in (parte, '*') and ex.search(f)]
            if not m:
                estado = 'MAL'
                break
            if m[0] not in motivos:
                motivos.append(m[0])
        if estado == 'ENTORNO' and not resumen:
            estado = 'MAL'          # cortada a medias: no se sabe qué más habría fallado
    else:
        estado = 'MAL'
        fallos = ['(acabó sin su resumen «== N bien, M mal ==», con el código %d: mire el registro)' % rc
                  if not resumen else '(acabó con el código %d sin ninguna línea FAIL)' % rc]
    return dict(estado=estado, seg=seg, bien=bien, mal=mal, fallos=fallos, motivos=motivos, rc=rc, log=log_f, saltos=saltos)


def orden_plan(partes, tiempos, alfabetico):
    if alfabetico:
        return sorted(partes)
    # las que no se conocen, primero (pueden ser largas); luego de más a menos
    return sorted(partes, key=lambda p: (p in tiempos, -tiempos.get(p, 0), p))


def linea_nucleo(verdad, con_memoria, hechos):
    """(SR-6) lo que se dice del núcleo probado: su suma, para compararla con la de la imagen que se publica"""
    if not con_memoria:
        return 'Núcleo: sin la memoria de NASM (cada parte lo ensambló ella).'
    if not verdad:
        return ('Núcleo: SIN COMPROBAR: no ha acabado su ensamblado de verdad (la memoria de NASM se cogió %d veces '
                'sin comprobar): no se fíe del veredicto.' % hechos)
    if verdad[0] == 'IGUAL':
        return ('Núcleo probado (SEMILLA.BIN): sha256 %s. Ensamblado de verdad en esta corrida: la memoria de NASM coincide '
                '(cogida «hecha» %d veces).' % (verdad[1], hechos))
    if verdad[0] == 'DISTINTA':
        return ('Núcleo: LA MEMORIA DE NASM NO COINCIDE: de verdad sale sha256 %s y la memoria tenía %s (clave %s). '
                'Las partes han probado un núcleo que no es el del commit; la entrada se ha tirado. Repita la corrida.'
                % (verdad[1], verdad[2], verdad[3][:16]))
    return ('Núcleo (SEMILLA.BIN): sha256 %s, ensamblado de verdad; la memoria no lo tenía (las partes lo ensamblaron '
            'ellas).' % verdad[1])


def opcion(args, nombre, defecto=None):
    if nombre in args:
        i = args.index(nombre)
        v = args[i + 1]
        del args[i:i + 2]
        return v
    return defecto


def bandera(args, nombre):
    if nombre in args:
        args.remove(nombre)
        return True
    return False


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 2
    orden = args.pop(0)
    if orden == 'plan':
        tiempos = lee_tiempos(opcion(args, '--tiempos'))
        pesadas = set((opcion(args, '--pesadas') or '').split())
        pmax = int(opcion(args, '--plazo-max', '7200'))
        pmin = int(opcion(args, '--plazo-min', '1200'))
        alfa = bandera(args, '--alfabetico')
        vistas = []
        for p in args:
            if p not in vistas:
                vistas.append(p)
        for p in orden_plan(vistas, tiempos, alfa):
            # el triple de la otra vez, entre PLAZO_MIN y PLAZO_MAX; pero nunca
            # menos del doble de la otra vez (la 16 tarda más que PLAZO_MAX)
            t = tiempos.get(p)
            plazo = pmax if t is None else max(pmin, min(3 * t, max(pmax, 2 * t)))
            print(p, plazo, 1 if p in pesadas else 0)
        return 0
    res = opcion(args, '--res')
    entorno = lee_entorno(opcion(args, '--entorno'))
    plan = lee_plan(opcion(args, '--plan'))
    if orden == 'repetir':
        solo = opcion(args, '--parte')
        for p, _, _ in plan:
            if solo and p != solo:
                continue
            r = mira(res, p, 1, entorno)
            if r is None or r['estado'] in ('MAL', 'PLAZO'):
                print(p)
        return 0
    if orden != 'informe':
        print(__doc__)
        return 2
    ruta_t = opcion(args, '--tiempos')
    commit = opcion(args, '--commit', '?')
    carriles = opcion(args, '--carriles', '?')
    minutos = int(opcion(args, '--minutos', '0'))
    minutos1 = opcion(args, '--minutos1')    # (ya no la da el lanzador; se deja por las corridas de antes)
    salida = opcion(args, '--salida')
    fallidas = opcion(args, '--fallidas')
    carpeta_pc = opcion(args, '--carpeta-pc')
    sin_guardar = bandera(args, '--sin-guardar-tiempos')
    quitadas = opcion(args, '--quitadas')
    con_memoria = bandera(args, '--memoria')    # (SR-6) la corrida usó la memoria de NASM
    prueba = opcion(args, '--prueba')    # (CORRIDA DE PRUEBA) qué la hace de prueba (SUITE_RAPIDA_PRUEBA, otro núcleo…)

    filas = []
    for p, plazo, pesada in plan:
        r1 = mira(res, p, 1, entorno)
        r2 = mira(res, p, 2, entorno)
        if r1 is None:
            final = 'SIN'
        elif r1['estado'] in ('BIEN', 'ENTORNO') or r2 is None:
            final = r1['estado']
        elif r2['estado'] == 'BIEN':
            final = 'FRÁGIL'
        else:
            final = r2['estado']
        filas.append((p, plazo, pesada, r1, r2, final))
    cuenta = {}
    for f in filas:
        cuenta[f[5]] = cuenta.get(f[5], 0) + 1
    total = len(filas)
    bien = cuenta.get('BIEN', 0) + cuenta.get('FRÁGIL', 0)
    mal = cuenta.get('MAL', 0)
    acabadas = bien + mal
    if mal:
        veredicto, codigo = 'ROJO', 1
    elif cuenta.get('PLAZO', 0) or cuenta.get('SIN', 0):
        veredicto, codigo = 'INCOMPLETA', 2
    else:
        veredicto, codigo = 'VERDE', 0
    # (SR-6) el núcleo, ensamblado una vez de verdad y comparado con la memoria
    # de NASM (res/nasm.verdad: «IGUAL suma clave», «DISTINTA suma_verdad
    # suma_memoria clave» o «SIN-ENTRADA suma clave»)
    verdad = None
    f_v = os.path.join(res, 'nasm.verdad')
    if os.path.exists(f_v):
        verdad = open(f_v, encoding='utf-8', errors='replace').read().split()
    memoria_mal = memoria_sin = False
    if con_memoria:
        if verdad and verdad[0] == 'DISTINTA':
            memoria_mal = True
            veredicto, codigo = 'ROJO', 1
        elif not verdad or verdad[0] not in ('IGUAL', 'SIN-ENTRADA'):
            memoria_sin = True
            if codigo == 0:
                veredicto, codigo = 'INCOMPLETA', 2
    extra = ''
    if memoria_mal:
        extra += ' · la memoria de NASM no coincide'
    if memoria_sin:
        extra += ' · sin comprobar la memoria de NASM'
    if cuenta.get('FRÁGIL'):
        extra += ' · %d frágiles' % cuenta['FRÁGIL']
    if cuenta.get('ENTORNO'):
        extra += ' · %d no se pudo (entorno)' % cuenta['ENTORNO']
    if cuenta.get('PLAZO'):
        extra += ' · %d sin acabar (plazo)' % cuenta['PLAZO']
    if cuenta.get('SIN'):
        extra += ' · %d sin correr' % cuenta['SIN']
    if quitadas:
        extra += ' · sin: %s' % quitadas
    if prueba:
        # (que un VERDE así no se confunda con uno de verdad: no es el PC de verdad o no es el núcleo de verdad)
        extra += ' · CORRIDA DE PRUEBA'

    linea = 'SUITE: Hispa-Pentium %s · %s carriles · %d min · %d/%d partes · %d bien, %d mal%s · %s' % (
        commit, carriles, minutos, acabadas, total, bien, mal, extra, veredicto)

    o = []
    o.append('Suite rápida de Hispa-Pentium: commit %s, %s carriles, %d min en total%s.' % (
        commit, carriles, minutos, (' (la primera tanda, %s min)' % minutos1) if minutos1 else ''))
    if prueba:
        o.append('CORRIDA DE PRUEBA (%s): no vale como veredicto del sistema.' % prueba)
    o.append('')
    nombres = {'MAL': 'MAL (falla también a la segunda, o no se repitió)', 'PLAZO': 'NO ACABÓ (plazo)',
               'ENTORNO': 'NO SE PUDO (entorno)', 'FRÁGIL': 'FRÁGILES (fallaron a la primera y pasaron a la segunda)',
               'SIN': 'SIN CORRER'}
    for est in ('MAL', 'PLAZO', 'ENTORNO', 'FRÁGIL', 'SIN'):
        sel = [f for f in filas if f[5] == est]
        if not sel:
            continue
        o.append('== %s: %d' % (nombres[est], len(sel)))
        for p, plazo, pesada, r1, r2, final in sel:
            r = r2 if (r2 is not None and est in ('MAL', 'PLAZO')) else r1
            if r is None:
                o.append('  %s' % p)
                continue
            if est == 'PLAZO':
                o.append('  %s: no acabó en %d s (código %d)' % (p, plazo, r['rc']))
            elif est == 'ENTORNO':
                o.append('  %s: %s' % (p, '; '.join(r['motivos'])))
            else:
                o.append('  %s: %d FAIL (%d bien)' % (p, len(r['fallos']), r['bien']))
            for f in r['fallos'][:12]:
                o.append('      FAIL ' + f)
            if len(r['fallos']) > 12:
                o.append('      … y %d más (res/%s)' % (len(r['fallos']) - 12, os.path.basename(r['log'])))
        o.append('')
    saltan = [(f[0], f[3]['saltos']) for f in filas if f[3] and f[3]['saltos']]
    if saltan:
        o.append('== Lo que se saltan las partes por dentro (lo dicen ellas; ni bien ni mal)')
        for p, ls in saltan:
            for l in ls[:6]:
                o.append('  %s: %s' % (p, l[:200]))
        o.append('')
    o.append('== Tiempo de cada parte (de más a menos; la 1.ª tanda, y la 2.ª si se repitió)')
    o.append('  %-14s %-8s %7s %7s %7s  %s' % ('parte', 'estado', '1.ª s', '2.ª s', 'plazo', 'bien/mal'))
    for p, plazo, pesada, r1, r2, final in sorted(filas, key=lambda f: -(f[3]['seg'] if f[3] else 0)):
        o.append('  %-14s %-8s %7s %7s %7d  %s%s' % (
            p, final, r1['seg'] if r1 else '-', r2['seg'] if r2 else '-', plazo,
            ('%d/%d' % (r1['bien'], r1['mal'])) if r1 else '-', ' (pesada)' if pesada else ''))
    o.append('')
    # dónde se va el tiempo dentro de las más lentas (por sus apartados «== … ==»)
    lentas = sorted([f for f in filas if f[3]], key=lambda f: -f[3]['seg'])[:10]
    if any(os.path.exists(os.path.join(res, '%s.1.tlog' % f[0])) for f in lentas):
        o.append('== Dónde se va el tiempo en las 10 más lentas (sus apartados «== … ==» más largos, en segundos)')
        for f in lentas:
            tl = os.path.join(res, '%s.1.tlog' % f[0])
            if not os.path.exists(tl):
                continue
            marcas, ultimo = [(0, '(antes del primer apartado: preparar, compilar, la parte de los errores)')], 0
            for l in open(tl, encoding='utf-8', errors='replace'):
                seg, _, txt = l.rstrip('\n').partition(' ')
                if not seg.isdigit():
                    continue
                ultimo = int(seg)
                if txt.startswith('== ') and not RESUMEN.match(txt):
                    marcas.append((int(seg), txt.strip('= ').strip()))
            tramos = [(marcas[i + 1][0] if i + 1 < len(marcas) else ultimo) - m[0] for i, m in enumerate(marcas)]
            mejores = sorted(zip(tramos, [m[1] for m in marcas]), reverse=True)[:4]
            o.append('  %s (%d s): %s' % (f[0], f[3]['seg'], '; '.join('%d s %s' % (t, n[:70]) for t, n in mejores)))
        o.append('')
    traza = os.path.join(res, 'nasm.traza')
    c = {}
    if os.path.exists(traza):
        for l in open(traza, encoding='utf-8', errors='replace'):
            k = l.split(' ', 1)[0]
            c[k] = c.get(k, 0) + 1
        o.append('Memoria de NASM: %d ensamblados de verdad (nuevos), %d cogidos hechos, %d directos (pequeños, con %%include o con NASMENV)%s.' % (
            c.get('nuevo', 0), c.get('hecho', 0), c.get('directo', 0),
            (', %d tiradas por estropeadas (su suma no cuadraba)' % c['estropeada']) if c.get('estropeada') else ''))
    o.append(linea_nucleo(verdad, con_memoria, c.get('hecho', 0)))
    # (SR-7) lo que tardó el NASM de verdad: el núcleo y lo demás
    if os.path.exists(traza):
        kn = verdad[-1] if verdad and len(verdad) >= 3 else ''
        nuc = []; resto = []
        for l in open(traza, encoding='utf-8', errors='replace'):
            x = l.split()
            if len(x) >= 5 and x[0] == 'tarda' and x[-1].isdigit():
                (nuc if x[-2] == kn else resto).append(int(x[-1]))
        if nuc or resto:
            o.append('NASM de verdad en las partes: el núcleo %s; lo demás, %d ensamblados que suman %.1f s (el mayor, %.1f s).' % (
                ('%.1f s' % (max(nuc) / 1000)) if nuc else 'no (cogido hecho)', len(resto), sum(resto) / 1000,
                (max(resto) / 1000) if resto else 0))
    pico = os.path.join(res, 'pico')
    if os.path.exists(pico):
        o.append('Lo más lleno que estuvo /mnt/castelpc (todo el tmpfs, también lo de otros): %s MB.' % open(pico).read().strip())
    if carpeta_pc:
        o.append('La carpeta del PC se ha conservado (--conserva): %s (bórrela a mano).' % carpeta_pc)
    o.append('')
    o.append(linea)
    texto = '\n'.join(o) + '\n'
    if salida:
        open(salida, 'w', encoding='utf-8').write(texto)
    if fallidas:
        open(fallidas, 'w', encoding='utf-8').write(''.join(f[0] + '\n' for f in filas if f[5] in ('MAL', 'PLAZO', 'SIN')))
    # los tiempos, para ordenar la próxima vez (los de la 1.ª tanda: con la máquina como siempre)
    if ruta_t and not sin_guardar:
        t = lee_tiempos(ruta_t)
        for p, plazo, pesada, r1, r2, final in filas:
            if r1 is not None and r1['seg'] > 0:
                t[p] = r1['seg']
        cab = ('# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\n'
               '# suite_rapida_tiempos.txt - lo que tardó cada parte de castel/pruebas.sh en la última\n'
               '# suite rápida (castel/suite_rapida.sh la pone al día sola): «parte segundos».\n'
               '# Sirve para ordenar (las largas primero) y para el plazo de cada parte (el triple).\n'
               '# Última: commit %s, %s carriles.\n' % (commit, carriles))
        open(ruta_t, 'w', encoding='utf-8').write(cab + ''.join('%s %d\n' % (p, s) for p, s in sorted(t.items(), key=lambda x: -x[1])))
    # en la pantalla: lo que falla (corto) y la línea
    for est in ('MAL', 'PLAZO', 'ENTORNO', 'FRÁGIL', 'SIN'):
        sel = [f[0] for f in filas if f[5] == est]
        if sel:
            print('%s: %s' % (nombres[est], ' '.join(sel)))
    print(linea_nucleo(verdad, con_memoria, c.get('hecho', 0)))
    if salida:
        print('Informe: %s' % salida)
    print(linea)
    return codigo


if __name__ == '__main__':
    sys.exit(main())
