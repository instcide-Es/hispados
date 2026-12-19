#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/pruebas/escudo_publica.py - prueba de publica_seguro() de
# tools/escudo_firmas.py (el firmado diario de Escudo): que NO firma si en la
# carpeta publicada hay un enlace, un archivo con dos nombres, un paquete de
# más o cambiado, falta uno, el catálogo no es el último que firmó el cron, o
# un .HPQ está roto (E-1/E-2/E-3), y que SÍ firma el caso normal. Usa ESCUDO_ULTIMO
# por variable de entorno para no tocar el de verdad, y una COPIA de la carpeta
# publicada (nunca /www). Necesita la clave de firma (la de verdad, en el VPS):
#
#   ESCUDO_FIRMAS=/root/hispados-tareas/repo-escudo/tools/escudo_firmas.py \
#   ESCUDO_CLAVE=/root/.claude/Secretos/hispa-pentium-firma.key \
#   PUBLICADA=/www/hispados/pentium  SAL=/root/.claude/jobs/pentium-actualiza/escudo \
#   python3 -I escudo_publica.py
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile

ESC = ('ESCBASE.HPQ', 'ESCMES.HPQ', 'ESCDIA.HPQ')
OK, MAL = [], []


def comp(n, c):
    (OK if c else MAL).append(n)
    print(('BIEN ' if c else 'MAL  ') + n)


def carga(ruta_mod, ultimo):
    os.environ['ESCUDO_ULTIMO'] = ultimo
    spec = importlib.util.spec_from_file_location('escudo_firmas_prueba', ruta_mod)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def corre(E, pub, sal, clave):
    """llama a publica_seguro; devuelve (rc, salida). rc 0 = firmó."""
    class O:
        pass
    o = O()
    o.publica, o.sal, o.clave = pub, sal, clave
    import io
    import contextlib
    buf = io.StringIO()
    try:
        with contextlib.redirect_stdout(buf):
            E.publica_seguro(o)
        return 0, buf.getvalue()
    except SystemExit as x:
        return x.code or 0, buf.getvalue()


def main():
    mod = os.environ.get('ESCUDO_FIRMAS', '/root/hispados-tareas/repo-escudo/tools/escudo_firmas.py')
    clave = os.environ.get('ESCUDO_CLAVE', '/root/.claude/Secretos/hispa-pentium-firma.key')
    publicada = os.environ.get('PUBLICADA', '/www/hispados/pentium')
    sal0 = os.environ.get('SAL', '/root/.claude/jobs/pentium-actualiza/escudo')
    if not (os.path.exists(clave) and os.path.isdir(publicada) and all(os.path.exists(os.path.join(sal0, e)) for e in ESC)):
        print('SIN CLAVE/CARPETAS (esta prueba va en el VPS): clave=%s publicada=%s sal=%s' % (clave, publicada, sal0))
        return 0
    raiz = tempfile.mkdtemp(prefix='escudo-prueba-')
    sal = os.path.join(raiz, 'sal')
    os.makedirs(sal)
    for e in ESC:
        shutil.copy(os.path.join(sal0, e), os.path.join(sal, e))

    def nuevo_pub(sembrar_ultimo=True, ultimo_distinto=False):
        d = tempfile.mkdtemp(prefix='pub-', dir=raiz)
        for n in os.listdir(publicada):
            if n.upper().endswith('.HPQ') or n in ('CATALOGO.TXT', 'CATALOGO.FIR'):
                shutil.copy(os.path.join(publicada, n), os.path.join(d, n))
        ult = tempfile.mkdtemp(prefix='ult-', dir=raiz)
        if sembrar_ultimo:
            for n in ('CATALOGO.TXT', 'CATALOGO.FIR'):
                shutil.copy(os.path.join(d, n), os.path.join(ult, n))
            if ultimo_distinto:
                with open(os.path.join(ult, 'CATALOGO.TXT'), 'ab') as f:
                    f.write(b'paquete=falso 1 FALSO.HPQ 1 ' + b'0' * 64 + b' x\r\n')
        return d, ult

    try:
        # --- caso normal: firma ---
        pub, ult = nuevo_pub()
        E = carga(mod, ult)
        rc, out = corre(E, pub, sal, clave)
        firmada_ok = False
        if rc == 0:
            r = subprocess.run([sys.executable, '-I', E.HPQ, 'comprueba', pub,
                                os.path.join(os.path.dirname(E.HPQ), '..', 'castel', 'nucleo32', 'clave.cas')],
                               capture_output=True)
            firmada_ok = r.returncode == 0
        comp('normal: firma y el catálogo verifica con clave.cas', rc == 0 and firmada_ok)

        casos = []
        # enlace (E-1): un .HPQ es un symlink
        def mut_enlace(pub):
            os.remove(os.path.join(pub, 'BASE.HPQ'))
            os.symlink('/etc/hostname', os.path.join(pub, 'BASE.HPQ'))
        casos.append(('enlace: un .HPQ es un symlink', mut_enlace, False))
        # dos nombres: nlink > 1
        def mut_hardlink(pub):
            os.link(os.path.join(pub, 'BASE.HPQ'), os.path.join(pub, 'BASE2.HPQ'))
        casos.append(('dos nombres: un .HPQ con dos enlaces duros', mut_hardlink, False))
        # paquete de más: un .HPQ que no está en el catálogo
        def mut_demas(pub):
            shutil.copy(os.path.join(pub, 'BASE.HPQ'), os.path.join(pub, 'EXTRA.HPQ'))
        casos.append(('paquete de más (no está en el catálogo)', mut_demas, False))
        # cambiado: un ajeno con el contenido tocado (su línea ya no cuadra)
        def mut_cambiado(pub):
            with open(os.path.join(pub, 'BASE.HPQ'), 'ab') as f:
                f.write(b'X')
        casos.append(('paquete cambiado (sha/tamaño no cuadra)', mut_cambiado, False))
        # quitado: falta un paquete que el catálogo nombra
        def mut_quitado(pub):
            os.remove(os.path.join(pub, 'BASE.HPQ'))
        casos.append(('falta un paquete que el catálogo nombra', mut_quitado, False))
        # .HPQ roto (E-2): hpq linea falla sin reventar
        def mut_roto(pub):
            open(os.path.join(pub, 'ROTO.HPQ'), 'wb').write(b'esto no es un paquete')
        casos.append(('.HPQ roto (hpq linea falla): sale con 3, sin traza', mut_roto, False))
        # E-3: un archivo de más de 64 MB (sparse, instantáneo)
        def mut_grande(pub):
            with open(os.path.join(pub, 'GRANDE.HPQ'), 'wb') as f:
                f.truncate((64 << 20) + 1)
        casos.append(('archivo de más de 64 MB (tope E-3)', mut_grande, False))

        for nombre, mut, _ in casos:
            pub, ult = nuevo_pub()
            mut(pub)
            E = carga(mod, ult)
            rc, out = corre(E, pub, sal, clave)
            comp('%s -> no firma (rc=%s)' % (nombre, rc), rc == 3)

        # catálogo distinto del último que firmó el cron
        pub, ult = nuevo_pub(ultimo_distinto=True)
        E = carga(mod, ult)
        rc, out = corre(E, pub, sal, clave)
        comp('el catálogo publicado no es el último que firmó el cron -> no firma', rc == 3)

        print('\n==== %d BIEN, %d MAL' % (len(OK), len(MAL)))
        return 1 if MAL else 0
    finally:
        shutil.rmtree(raiz, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main())
