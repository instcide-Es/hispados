#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# =============================================================================
#  tools/firma-pi/pi/telegram_firma.py - aprobar por TELEGRAM (con un botón) los
#  pedidos de firma que necesitan permiso (pentium/versiones/h64), en vez de por
#  la consola de la Pi (`hispa-firma aprueba`, que sigue existiendo de respaldo).
#
#  La PI manda a Carlos un mensaje con la gama/versión, el resumen YA LIMPIO
#  (limpio() de hispa_firma, F-1) y dos botones: «✅ Sí, firmar» y «✖ No». Carlos
#  toca; la Pi LEE las pulsaciones ella misma por getUpdates (long polling,
#  saliendo HACIA FUERA; no abre ningún puerto) y, si todo cuadra, deja la
#  aprobación (como `hispa-firma aprueba ID --si`): la ronda la firma.
#
#  El BOTÓN es solo el «adelante». El guarda de verdad son las comprobaciones que
#  ya hace la ronda al firmar (serie que no baja, catálogo publicado con firma
#  buena, solo las líneas que toca...): si el pedido no pasa, no se firma aunque
#  Carlos pulse «Sí».
#
#  Seguridad:
#   - lista blanca de chat_id (solo el chat de Carlos; de otro, se ignora y apunta);
#   - el botón lleva el ID del pedido y un trozo de su huella (callback_data):
#     aprueba EXACTAMENTE ese pedido y ese contenido, no un «sí» en blanco;
#   - de un solo uso y caduca pronto (reusa F-3: usados/ID y 48 h);
#   - segundo factor opcional (un código que la Pi enseña en el Panel y Carlos
#     reescribe): se puede encender en la conf; de fábrica, APAGADO;
#   - nada de secretos en los mensajes (ni token, ni rutas, ni el contenido a
#     firmar: solo gama/versión y el resumen limpio);
#   - el token del bot vive SOLO en la Pi (fichero 600 de root), no en el repo.
#
#  Órdenes:
#    telegram_firma.py bucle          (el servicio: long polling + avisos)
#    telegram_firma.py avisa-pendientes (manda los avisos de lo que espera y sale)
#    telegram_firma.py prueba-conf    (dice la conf cargada, sin el token)
#
#  Conf: /etc/hispa-firma-telegram.conf (ver hispa-firma-telegram.conf del repo).
# =============================================================================

import json
import hashlib
import html
import os
import re
import secrets
import ssl
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

# hispa_firma: paths, limpio(), id_viejo(), huella_pedido(), lee_cabecera(), etc.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hispa_firma as H

CONF = os.environ.get('HISPA_TG_CONF', '/etc/hispa-firma-telegram.conf')
API_BASE = os.environ.get('HISPA_TG_API', 'https://api.telegram.org')
OFFSET = os.path.join(H.ESTADO, 'telegram.offset')
VISTOS = os.path.join(H.ESTADO, 'telegram-callbacks')     # callback_query ya atendidos
REGISTRO = os.path.join(H.ESTADO, 'telegram.log')
GAMA = {'pentium': 'Hispa-Pentium', 'versiones': 'Hispa-386/486 (versiones.txt)', 'h64': 'Hispa-64',
        'arm-nucleo': 'Hispa-ARM (núcleo)'}
LIM_MSG = 3500            # (T-1) cuánto cabe en un mensaje de Telegram (con margen del wrap)
MAX_MENSAJES = 6          # (T-1) más que esto: no hay botón, se aprueba en la consola
MAX_LOG = 512 * 1024      # (T-5) tope del telegram.log (cualquiera puede escribir al bot)
VIEJO_LOG = 7 * 86400     # (T-5) poda de telegram-callbacks/ y del log
MAX_INTENTOS_CODIGO = 5   # (T-6) intentos del 2.º factor antes de invalidarlo


def registra(t):
    # (T-5) el log no puede crecer sin fin (un ajeno podría escribir mucho al bot):
    # si pasa del tope, se deja la mitad de atrás
    try:
        if os.path.getsize(REGISTRO) > MAX_LOG:
            with open(REGISTRO, 'rb') as f:
                f.seek(-MAX_LOG // 2, 2)
                cola = f.read()
            with open(REGISTRO, 'wb') as f:
                f.write(b'... (recortado)\n' + cola)
    except OSError:
        pass
    with open(REGISTRO, 'a', encoding='utf-8') as f:
        f.write('%s %s\n' % (H.hora(), H.limpio(t)))


def lee_conf():
    c = {'chat_id': '', 'token_fichero': '/etc/hispa-firma-telegram.token',
         'segundo_factor': 'no', 'avisa_auto': 'si', 'espera_polling': '50'}
    if os.path.exists(CONF):
        for l in open(CONF, encoding='utf-8'):
            l = l.strip()
            if l and not l.startswith('#') and '=' in l:
                k, v = l.split('=', 1)
                c[k.strip()] = v.strip()
    if not c['chat_id']:
        raise SystemExit('falta chat_id en %s (el chat de Carlos; lista blanca)' % CONF)
    return c


def token(c):
    t = open(c['token_fichero']).read().strip()
    if not t:
        raise SystemExit('el token (%s) está vacío' % c['token_fichero'])
    return t


# ------------------------------------------------------------------ Telegram API
def api(c, metodo, params=None):
    """llamada a la API de Telegram (urllib; sin dependencias). Devuelve el
    'result' o levanta. En las pruebas se sustituye esta función."""
    datos = urllib.parse.urlencode(params or {}).encode()
    url = '%s/bot%s/%s' % (API_BASE, token(c), metodo)
    ctx = ssl.create_default_context()
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data=datos), timeout=70, context=ctx) as r:
            d = json.load(r)
    except urllib.error.URLError as x:
        raise OSError('Telegram %s: %s' % (metodo, x))
    if not d.get('ok'):
        raise OSError('Telegram %s: %s' % (metodo, d.get('description')))
    return d.get('result')


# ------------------------------------------------------------------ pedidos
def pendientes_con_permiso():
    if not os.path.isdir(H.PENDIENTES):
        return []
    return sorted(n for n in os.listdir(H.PENDIENTES) if H.ID_RE.match(n)
                  and os.path.isfile(os.path.join(H.PENDIENTES, n, 'PEDIDO.TXT')))


def lee_pendiente(ident):
    """(cab, p, huella) de un pendiente, o None si ya no está o no vale"""
    d = os.path.join(H.PENDIENTES, ident)
    try:
        cab = H.lee_cabecera(open(os.path.join(d, 'PEDIDO.TXT'), 'rb').read())
    except (OSError, H.Rechazo):
        return None
    if cab['tipo'] not in H.CON_PERMISO:
        return None
    p = {}
    for n in os.listdir(d):
        if n in H.ARCHIVOS[cab['tipo']]:
            p[n] = open(os.path.join(d, n), 'rb').read()
    return cab, p, H.huella_pedido(p, cab)


def titulo(cab):
    return GAMA.get(cab['tipo'], cab['tipo'])


def resumen_de(ident):
    try:
        return H.limpio(open(os.path.join(H.PENDIENTES, ident, 'RESUMEN.TXT'), encoding='utf-8').read())
    except OSError:
        return '(sin resumen)'


DIAS = ('lunes', 'martes', 'miércoles', 'jueves', 'viernes', 'sábado', 'domingo')


def plazo_humano(ident):
    """«Tienes hasta el martes 22/12 a las 18:30 (23 h 58 min)…»: cuánto hay para
    contestar, dicho en el propio aviso (un pedido caducó porque nadie lo vio)"""
    t = H.plazo_de(ident)
    if t is None:
        return 'Si no contestas a tiempo, caduca y NO se firma nada.'
    queda = max(0, t - H.ahora())
    l = time.localtime(t)
    return ('Tienes hasta el %s %s a las %s para contestar (%d h %02d min). '
            'Si no, caduca, NO se firma nada y te lo digo.'
            % (DIAS[l.tm_wday], time.strftime('%d/%m', l), time.strftime('%H:%M', l), queda // 3600, queda % 3600 // 60))


def detalle(cab, p, huella, resumen):
    """(titular, renglón de la huella en HTML) del mensaje con los botones. Levanta
    ValueError si lo que hay en pendientes/ no es lo que dice el resumen."""
    if cab['tipo'] == 'arm-nucleo':
        # Hispa-ARM: el resumen es, tal cual, lo que dijo «pedido» (arm_paquete.py)
        # al revisar el mensaje. Este servicio no ve las llaves y no lo recalcula,
        # pero SÍ mira que el archivo que se va a firmar es el que se revisó: su
        # SHA-256 es el del resumen, y la huella del pedido (a la que se ata el
        # permiso) es la que se apuntó entonces.
        lin = resumen.split('\n')
        m = hashlib.sha256(p.get('NUCLEO.MENSAJE', b'')).hexdigest()
        if (len(lin) < 5 or not lin[1].startswith('SHA-256 del mensaje (') or not lin[1].endswith(': ' + m)
                or ('huella del pedido: ' + huella) not in lin):
            raise ValueError('el mensaje guardado no es el que se revisó')
        k = re.fullmatch(r'SHA-256 de kernel8\.img \(\d+ octetos\): ([0-9a-f]{64})', lin[2])
        if not k:
            raise ValueError('el resumen no se entiende')
        return (lin[0] + '\n' + lin[4],
                'SHA-256 de kernel8.img: <code>%s</code>\nSHA-256 del mensaje: <code>%s</code>\n'
                'Compara el de kernel8.img con el de la auditoría (construcción reproducible) antes de decir Sí.'
                % (k.group(1), m))
    return (cabecera_humana(cab, p),
            'Huella del catálogo (sin la serie): <code>%s</code>\nCompárala con la de la auditoría.'
            % huella_catalogo(cab, p)[:12])


def huella_catalogo(cab, p):
    """(T-2a) huella corta del CATÁLOGO NUEVO SIN la serie (ni caduca/firmado): lo que
    el auditor puede recomputar en su PC con los paquetes de la versión auditada, para
    que quien firma compare 8-12 cifras por otro canal. No es la huella del botón (esa cubre
    también el ANTES); esta es solo del contenido a firmar, reproducible fuera."""
    if cab['tipo'] == 'versiones':
        d, quitar = p.get('NUEVO.TXT', b''), (b'firmado=', b'firma=')
    else:
        d, quitar = p.get('CATALOGO.TXT', b''), (b'serie=', b'caduca=')
    cuerpo = b'\n'.join(l.rstrip(b'\r') for l in re.split(rb'\r?\n', d)
                        if l and not any(l.startswith(q) for q in quitar))
    return hashlib.sha256(cuerpo).hexdigest()


def _paquetes(cab, p, cual):
    """{nombre: (version, identidad)} de ANTES o NUEVO. La IDENTIDAD es la línea
    ENTERA del paquete (en versiones.txt, TODAS las líneas de la sección): así se
    ve «misma versión, otro contenido» (misma versión pero sha256/tamaño distintos),
    que es justo la huella de un ataque o un error. (T-7)"""
    m = {}
    if cab['tipo'] == 'versiones':
        d = p.get('ANTES.TXT' if cual == 'antes' else 'NUEVO.TXT', b'')
        secc, buf = None, []

        def guarda(secc, buf):
            # versiones.txt: cada sección se llama por el NÚMERO de versión [0.9.37] (y
            # puede haber dos con el mismo nombre, una por gama). Para no saltar la alarma
            # en cada actualización normal, se IDENTIFICA la sección por su edicion= (único
            # y estable por gama: «Hispa-386…», «Hispa-486…») y la «versión» que se compara
            # es el nombre de la sección. Así: versión distinta → cambio normal; MISMA
            # versión y otro contenido (sha256/octetos) → ⚠. Sin edicion=, por el nombre.
            edi = next((x[len('edicion='):] for x in buf if x.startswith('edicion=')), None)
            m[edi or secc] = (secc, '\n'.join(buf))

        for l in re.split(rb'\r?\n', d):
            l = l.rstrip(b'\r')
            if l.startswith(b'[') and l.endswith(b']'):
                if secc is not None:
                    guarda(secc, buf)
                secc, buf = l[1:-1].decode('latin-1'), []
            elif secc is not None and l and not l.startswith((b'firmado=', b'firma=')):
                buf.append(l.decode('latin-1'))
        if secc is not None:
            guarda(secc, buf)
        return m
    d = p.get('ANTES.TXT' if cual == 'antes' else 'CATALOGO.TXT', b'')
    txt = d.decode('cp437' if cab['tipo'] == 'pentium' else 'utf-8', 'replace')
    for l in txt.split('\n'):
        l = l.rstrip('\r')
        if l.startswith('paquete='):
            pz = l.split(' ')
            if len(pz) >= 2:
                m[pz[0][len('paquete='):]] = (pz[1], l)
        elif l.startswith('sistema=') and cab['tipo'] == 'h64':
            pz = l.split(' ')
            m['(sistema)'] = (pz[0][len('sistema='):], l)
    return m


def cabecera_humana(cab, p):
    """(T-2c/T-7) en lenguaje humano: «BASE 0.8.30 → 0.8.31 …», y DESTACA aparte
    «misma versión, otro contenido»; «(N cambian, P MISMA VERSIÓN/OTRO CONTENIDO,
    M nuevos, K quitados)». Cuando se recorta la lista, SIEMPRE dice «y N más»."""
    a, n = _paquetes(cab, p, 'antes'), _paquetes(cab, p, 'nuevo')
    cambian, raros, nuevos, quitados = [], [], [], []
    for k in n:
        if k not in a:
            nuevos.append(k)
        elif a[k] == n[k]:
            continue
        elif a[k][0] != n[k][0]:                 # cambia la versión
            cambian.append('%s %s → %s' % (k.upper(), a[k][0], n[k][0]))
        else:                                    # MISMA versión, otro contenido (peligroso)
            raros.append('⚠ %s %s: MISMA VERSIÓN, OTRO CONTENIDO' % (k.upper(), n[k][0]))
    quitados = ['%s (quitado)' % k.upper() for k in a if k not in n]
    todas = raros + cambian + nuevos_lineas(n, nuevos) + quitados   # los raros, primero (destacan)
    lineas, tope = todas[:30], len(todas)
    if tope > len(lineas):
        lineas.append('(… y %d más; mira el diff)' % (tope - len(lineas)))
    cuenta = ('%d cambian, %d MISMA VERSIÓN/OTRO CONTENIDO, %d nuevos, %d quitados'
              % (len(cambian), len(raros), len(nuevos), len(quitados)))
    return ('\n'.join(lineas) if lineas else 'sin cambios de paquetes') + '\n(%s)' % cuenta


def nuevos_lineas(n, nuevos):
    return ['%s %s (nuevo)' % (k.upper(), n[k][0]) for k in nuevos]


def trozos(texto, lim=LIM_MSG):
    """(T-1) parte un texto en trozos de <= lim, cortando por líneas (nunca a mitad,
    nunca en silencio); una línea larguísima se parte igualmente para que quepa"""
    out, cur = [], ''
    for linea in texto.split('\n'):
        while len(linea) > lim:
            if cur:
                out.append(cur); cur = ''
            out.append(linea[:lim]); linea = linea[lim:]
        if len(cur) + len(linea) + 1 > lim:
            out.append(cur); cur = ''
        cur = (cur + '\n' + linea) if cur else linea
    if cur:
        out.append(cur)
    return out or ['']


# ------------------------------------------------------------------ avisos
def avisa_pendientes(c, forzar=False):
    """(T-1/T-2) manda el aviso de cada pendiente aún no avisado: la cabecera humana,
    la huella del catálogo nuevo, y el resumen ENTERO (en varios mensajes si hace falta;
    NUNCA se corta en silencio). Los botones van en el último mensaje. Si el resumen no
    cabe ni en MAX_MENSAJES, NO se ofrece botón: se aprueba en la consola. Con forzar
    (Carlos pide /pendientes) se reenvía aunque ya se hubiera avisado."""
    for ident in pendientes_con_permiso():
        # (T-8) la marca vive en estado/ (NO en pendientes/, que el servicio no puede
        # escribir): si no, la marca no se guarda y se reenvía el aviso cada ~50 s
        marca = os.path.join(H.ESTADO, 'tg-avisado-' + ident)
        if H.id_viejo(ident) or os.path.exists(os.path.join(H.USADOS, ident)):
            continue
        if os.path.exists(marca) and not forzar:
            continue
        r = lee_pendiente(ident)
        if r is None:
            continue
        cab, p, huella = r
        resumen = resumen_de(ident)
        # (menor c) los trozos del resumen van en TEXTO PLANO (ya está limpio): sin
        # parse_mode no hay que escapar, y así el escape no puede agrandarlos de 4096
        piezas = trozos(resumen, LIM_MSG)
        cabe = len(piezas) <= MAX_MENSAJES
        try:
            try:
                titular, renglon = detalle(cab, p, huella, resumen)
            except ValueError as x:
                # no se ofrece botón para firmar algo que no es lo que se revisó
                res = api(c, 'sendMessage', {'chat_id': c['chat_id'],
                                             'text': '⚠ Pedido %s de %s: %s. NO pongo botón; di que No o déjalo caducar '
                                                     '(sudo hispa-firma rechaza %s) y que se pida otra vez.'
                                                     % (ident, titulo(cab), x, ident)})
                H.escribe(marca, (str((res or {}).get('message_id', '')) + '\n').encode())
                registra('%s %s NO se ofrece: %s' % (ident, cab['tipo'], x))
                continue
            if cabe:
                for i, pz in enumerate(piezas):
                    api(c, 'sendMessage', {'chat_id': c['chat_id'],
                                           'text': '🖊 Firmar %s — pedido %s (resumen %d/%d)\n%s'
                                           % (titulo(cab), ident, i + 1, len(piezas), pz)})
                texto = ('🖊 <b>Firmar %s</b>  (pedido <code>%s</code>)\n\n<b>%s</b>\n\n'
                         '%s\n\nResumen: %d líneas en %d mensaje(s) arriba.\n\n⏳ %s\n¿Firmo?'
                         % (html.escape(titulo(cab)), ident, html.escape(titular),
                            renglon, resumen.count('\n') + 1, len(piezas), html.escape(plazo_humano(ident))))
                teclado = {'inline_keyboard': [[
                    {'text': '✅ Sí, firmar', 'callback_data': 'f:%s:%s' % (ident, huella[:8])},
                    {'text': '✖ No', 'callback_data': 'n:%s' % ident}]]}
                res = api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': texto, 'parse_mode': 'HTML',
                                             'reply_markup': json.dumps(teclado)})
            else:
                res = api(c, 'sendMessage', {'chat_id': c['chat_id'], 'parse_mode': 'HTML',
                                             'text': ('🖊 <b>Firmar %s</b> (pedido <code>%s</code>)\n\n<b>%s</b>\n\n'
                                                      '%s\n\n'
                                                      'El resumen son %d líneas: DEMASIADO largo para enseñarlo entero por Telegram, '
                                                      'así que NO pongo botón (no quiero que firmes algo que no has visto del todo). '
                                                      'Apruébalo en la consola de la Pi:\n<code>sudo hispa-firma aprueba %s --si</code>\n\n⏳ %s'
                                                      % (html.escape(titulo(cab)), ident, html.escape(titular),
                                                         renglon, resumen.count('\n') + 1, ident,
                                                         html.escape(plazo_humano(ident))))})
                registra('%s %s resumen demasiado largo (%d líneas): aviso SIN botón, a la consola' % (ident, cab['tipo'], resumen.count('\n') + 1))
            H.escribe(marca, (str((res or {}).get('message_id', '')) + '\n').encode())
            if cabe:
                registra('%s %s avisado por Telegram (%d mensajes)' % (ident, cab['tipo'], len(piezas) + 1))
        except OSError as x:
            registra('%s no se pudo avisar: %s' % (ident, x))


def avisa_caducados(c):
    """El segundo mensaje: cuando un pedido que esperaba permiso CADUCA sin
    respuesta, la ronda deja estado/tg-caducado-ID (tipo y motivo) y aquí se le
    dice a quien firma: «ha caducado, no se ha firmado nada». Caducado = no firmado;
    nadie lo reintenta solo. Se quitan los botones del aviso viejo."""
    try:
        nombres = sorted(n for n in os.listdir(H.ESTADO) if n.startswith('tg-caducado-'))
    except OSError:
        return
    for n in nombres:
        ident = n[len('tg-caducado-'):]
        if not H.ID_RE.match(ident):
            continue
        r, marca = os.path.join(H.ESTADO, n), os.path.join(H.ESTADO, 'tg-avisado-' + ident)
        try:
            lin = open(r, encoding='utf-8', errors='replace').read(600).split('\n')
        except OSError:
            continue
        tipo, motivo = H.limpio(lin[0])[:40], _una_linea(H.limpio(lin[1] if len(lin) > 1 else ''))
        try:
            api(c, 'sendMessage', {'chat_id': c['chat_id'],
                                   'text': '⌛ El pedido %s (%s) ha CADUCADO sin respuesta: NO se ha firmado nada.\n'
                                           'Motivo: %s.\nSi hace falta, hay que pedirlo otra vez (nadie lo reintenta solo).'
                                           % (ident, GAMA.get(tipo, tipo), motivo or 'se acabó el plazo')})
        except OSError as x:
            registra('%s caducado: no se pudo decir (se reintenta): %s' % (ident, x))
            continue
        try:        # fuera los botones del aviso (si se llegó a avisar y se sabe cuál era)
            mid = open(marca).read().strip()
            if mid.isdigit():
                api(c, 'editMessageReplyMarkup', {'chat_id': c['chat_id'], 'message_id': int(mid),
                                                  'reply_markup': '{"inline_keyboard":[]}'})
        except OSError:
            pass
        for x in (r, marca):
            try:
                os.unlink(x)
            except OSError:
                pass
        registra('%s %s caducado sin respuesta: dicho por Telegram' % (ident, tipo))


# ------------------------------------------------------------------ aprobar
def escribe_aprobado(ident, p, cab, quien):
    """deja la aprobación como `hispa-firma aprueba ID --si` (la ronda la firma)"""
    import grp
    ruta = os.path.join(H.APROBADOS, ident)
    fd = os.open(ruta, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o640)
    with os.fdopen(fd, 'w') as f:
        f.write('%s %s %s\n' % (H.huella_pedido(p, cab), quien, H.hora()))
    try:
        os.chown(ruta, 0, grp.getgrnam('hispafirma').gr_gid)
    except (OSError, KeyError):
        pass


def _una_linea(s, tope=200):
    """colapsa saltos de línea y espacios a una sola línea y recorta a `tope`, que el
    motivo va en un mensaje a Carlos (no un vuelco de stderr de varias líneas). (T-9)"""
    return ' '.join((s or '').split())[:tope]


def firma_ya():
    """Lanza la ronda de firma (no bloquea). Devuelve (True, '') si el arranque se
    encoló bien, o (False, motivo) si systemctl no pudo (p. ej. la unidad no existe):
    así quien aprueba dice la verdad y no «se firma» cuando no se firma. (T-9)"""
    import subprocess
    try:
        r = subprocess.run(['systemctl', 'start', '--no-block', 'hispa-firma.service'],
                           capture_output=True, text=True)
    except OSError as e:
        return False, _una_linea(str(e))
    if r.returncode != 0:
        return False, _una_linea(r.stderr or r.stdout or ('systemctl rc=%d' % r.returncode))
    return True, ''


def rechaza_telegram(ident):
    """(T-4/T-8) «No»: deja la orden de rechazo en estado/ (el servicio NO puede
    escribir en pendientes/) y lanza la ronda, que la recoge y descarta el pedido DE
    VERDAD. Así el «NO se firma» es verdad sin tener que escribir en pendientes/."""
    if not os.path.isdir(os.path.join(H.PENDIENTES, ident)):
        return False
    try:
        H.escribe(os.path.join(H.ESTADO, 'tg-rechaza-' + ident), b'telegram\n')
    except OSError:
        return False
    firma_ya()
    return True


# (T-6) el código del 2.º factor NO vive donde lo lea hispafirma: va a un fichero de
# root (0600) en estado/ (hispafirma posee la carpeta pero no puede leer el contenido),
# con un contador de intentos; tras MAX_INTENTOS_CODIGO fallos, se invalida.
def codigo_path(ident):
    return os.path.join(H.ESTADO, '.tg-codigo-' + ident)


def codigo_nuevo(ident):
    """(2.º factor) un código corto que el Panel enseña y Carlos reescribe"""
    cod = '%06d' % secrets.randbelow(1000000)
    H.escribe(codigo_path(ident), ('%s %d 0\n' % (cod, H.ahora())).encode())   # cod cuando intentos
    # (menor d) para el futuro Panel de Hispa-Servidor: va 0600 de root (H.escribe),
    # así hispafirma NO lo lee; el Panel lo leerá como root cuando exista
    H.escribe(os.path.join(H.ESTADO, 'panel-codigo.txt'),
              ('Código para firmar %s: %s (vale 10 min)\n' % (ident, cod)).encode())
    return cod


def hay_codigo(ident):
    return os.path.exists(codigo_path(ident))


def comprueba_codigo(ident, texto):
    """True si el código es el bueno y no ha caducado; cuenta los intentos y, pasados
    MAX_INTENTOS_CODIGO, invalida el código (hay que volver a pulsar «Sí»)."""
    r = codigo_path(ident)
    try:
        cod, cuando, intentos = open(r).read().split()
        cuando, intentos = int(cuando), int(intentos)
    except (OSError, ValueError):
        return False
    if H.ahora() - cuando >= 600 or intentos >= MAX_INTENTOS_CODIGO:
        try:
            os.unlink(r)
        except OSError:
            pass
        return False
    if texto.strip() == cod:
        try:
            os.unlink(r)
        except OSError:
            pass
        return True
    if intentos + 1 >= MAX_INTENTOS_CODIGO:      # gastados los intentos: se invalida
        try:
            os.unlink(r)
        except OSError:
            pass
    else:
        H.escribe(r, ('%s %d %d\n' % (cod, cuando, intentos + 1)).encode())
    return False


def intenta_aprobar(c, ident, huella8, quien, con_codigo=True):
    """valida y, si todo cuadra, deja la aprobación. Devuelve (estado, texto)."""
    if H.id_viejo(ident):
        return 'caducado', 'Ese pedido ha caducado (más de 48 h). Pídelo otra vez.'
    if os.path.exists(os.path.join(H.USADOS, ident)):
        return 'usado', 'Ese pedido ya se firmó (o se gastó): no se firma dos veces.'
    r = lee_pendiente(ident)
    if r is None:
        return 'no-esta', 'Ese pedido ya no está esperando.'
    cab, p, huella = r
    if huella8 and huella[:8] != huella8:
        registra('%s huella del botón no cuadra (%s != %s): NO se aprueba' % (ident, huella8, huella[:8]))
        return 'cambiado', 'El pedido ha cambiado desde el aviso: NO se firma. Pídelo otra vez.'
    if con_codigo and c.get('segundo_factor', 'no') == 'si':
        cod = codigo_nuevo(ident)
        registra('%s segundo factor: código pedido' % ident)
        return 'codigo', 'Escribe aquí el código que ves en el Panel para firmar %s.' % titulo(cab)
    escribe_aprobado(ident, p, cab, quien)
    registra('%s %s APROBADO por %s' % (ident, cab['tipo'], quien))
    ok, err = firma_ya()
    if ok:
        return 'firmado', 'Recibido: se firma %s ahora.' % titulo(cab)
    registra('%s firma_ya NO arrancó: %s' % (ident, err))
    return 'firmado', ('Aprobado, pero la firma de %s NO ha arrancado ahora (%s). '
                       'Queda aprobada y se firmará en la próxima ronda del timer; '
                       'si no, avísame.' % (titulo(cab), err or 'error al arrancar'))


# ------------------------------------------------------------------ callbacks
def ya_visto(uid):
    try:
        os.makedirs(VISTOS, mode=0o700, exist_ok=True)
        open(os.path.join(VISTOS, str(uid)), 'x').close()
        return False
    except FileExistsError:
        return True
    except OSError:
        return False


def de_carlos(c, obj):
    """True solo si QUIEN actúa (from.id) es el de la lista blanca (el chat de
    Carlos). Se mira el que pulsa/escribe, no dónde está el mensaje."""
    frm = (obj or {}).get('from', {}).get('id')
    if str(frm) == str(c['chat_id']):
        return True
    chat = (((obj or {}).get('message') or {}).get('chat') or {}).get('id')
    registra('IGNORADO: pulsación/mensaje de quien no es la lista blanca (from=%s, chat=%s)' % (frm, chat))
    return False


def maneja_callback(c, cb):
    if not de_carlos(c, cb):
        try:
            api(c, 'answerCallbackQuery', {'callback_query_id': cb.get('id', ''), 'text': 'No autorizado'})
        except OSError:
            pass
        return
    data = cb.get('data', '')
    msg = cb.get('message', {})
    parte = data.split(':')
    estado, texto = 'ignorado', 'No entiendo esa pulsación.'
    if parte[0] == 'n' and len(parte) == 2 and H.ID_RE.match(parte[1]):
        if rechaza_telegram(parte[1]):      # (T-4) «No» rechaza DE VERDAD
            estado, texto = 'no', 'Hecho: NO se firma (rechazado).'
        else:
            estado, texto = 'no', 'Ya no estaba esperando: no hay nada que rechazar.'
    elif parte[0] == 'f' and len(parte) == 3 and H.ID_RE.match(parte[1]):
        estado, texto = intenta_aprobar(c, parte[1], parte[2], 'telegram:%s' % c['chat_id'])
    try:
        api(c, 'answerCallbackQuery', {'callback_query_id': cb.get('id', ''), 'text': texto[:180]})
        if msg.get('message_id') and estado != 'codigo':
            # estado terminal: texto PLANO (sin parse_mode, para no reinterpretar el
            # mensaje anterior como HTML) y se quitan los botones
            api(c, 'editMessageText', {'chat_id': c['chat_id'], 'message_id': msg['message_id'],
                                       'text': (H.limpio(msg.get('text', ''))[:3500] + '\n\n— ' + texto),
                                       'reply_markup': '{"inline_keyboard":[]}'})
        elif estado == 'codigo':
            api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': texto})
    except OSError as x:
        registra('no se pudo contestar la pulsación: %s' % x)
    return estado


def maneja_mensaje(c, m):
    """un mensaje de texto de Carlos: «/pendientes» (opción b: él pide la ventana) o,
    con 2.º factor, el código que aprueba el pedido que lo espera."""
    if not de_carlos(c, m):
        return
    texto = (m.get('text') or '').strip()
    if texto.lower() in ('/pendientes', 'pendientes'):      # (T-2b) Carlos pide la ventana
        pend = pendientes_con_permiso()
        if pend:
            avisa_pendientes(c, forzar=True)
        else:
            try:
                api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': 'No hay nada esperando firma.'})
            except OSError:
                pass
        return
    if c.get('segundo_factor', 'no') != 'si' or not texto.isdigit():
        return
    for ident in pendientes_con_permiso():
        if hay_codigo(ident) and comprueba_codigo(ident, texto):
            r = lee_pendiente(ident)
            if r is None:
                continue
            cab, p, _ = r
            escribe_aprobado(ident, p, cab, 'telegram:%s+codigo' % c['chat_id'])
            registra('%s %s APROBADO por Telegram (con código)' % (ident, cab['tipo']))
            firma_ya()
            try:
                api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': 'Código correcto: se firma %s ahora.' % titulo(cab)})
            except OSError:
                pass
            return
    try:
        api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': 'Ese código no vale (o ha caducado).'})
    except OSError:
        pass


# ------------------------------------------------------------------ bucle
def lee_offset():
    try:
        return int(open(OFFSET).read().strip())
    except (OSError, ValueError):
        return 0


def pon_offset(n):
    H.escribe(OFFSET, b'%d\n' % n)


def una_vuelta(c, updates):
    """procesa una tanda de updates (lista); devuelve el offset nuevo"""
    off = lee_offset()
    for u in updates:
        off = max(off, u.get('update_id', 0) + 1)
        if 'callback_query' in u:
            cb = u['callback_query']
            if not ya_visto('cb-%s' % cb.get('id', '')):
                maneja_callback(c, cb)
        elif 'message' in u:
            maneja_mensaje(c, u['message'])
    pon_offset(off)
    return off


def poda():
    """(T-5) tira lo viejo: telegram-callbacks/ y códigos 2FA de más de 7 días (y los
    códigos caducados). El telegram.log se recorta solo en registra()."""
    ahora = time.time()
    try:
        for n in os.listdir(VISTOS):
            r = os.path.join(VISTOS, n)
            if ahora - os.path.getmtime(r) > VIEJO_LOG:
                os.unlink(r)
    except OSError:
        pass
    try:
        for n in os.listdir(H.ESTADO):
            if n.startswith('.tg-codigo-'):
                r = os.path.join(H.ESTADO, n)
                if ahora - os.path.getmtime(r) > 3600:
                    os.unlink(r)
    except OSError:
        pass


def bucle(c):
    os.makedirs(H.ESTADO, exist_ok=True)
    registra('arranca el bucle de Telegram (chat %s, segundo factor %s)' % (c['chat_id'], c.get('segundo_factor')))
    while True:
        try:
            poda()
            if c.get('avisa_auto', 'si') == 'si':      # (T-2b) con «no», Carlos pide /pendientes
                avisa_pendientes(c)
            avisa_caducados(c)
            ups = api(c, 'getUpdates', {'offset': lee_offset(), 'timeout': int(c.get('espera_polling', 50)),
                                        'allowed_updates': json.dumps(['callback_query', 'message'])})
            una_vuelta(c, ups or [])
        except OSError as x:
            registra('fallo de red/Telegram, reintento en 15 s: %s' % x)
            time.sleep(15)
        except Exception as x:          # nada tumba el bucle
            registra('fallo inesperado, reintento en 30 s: %s' % str(x)[:200])
            time.sleep(30)


def main(a):
    if len(a) < 2:
        print(open(__file__, encoding='utf-8').read().split('import json')[0])
        return 2
    c = lee_conf()
    if a[1] == 'bucle':
        bucle(c)
    elif a[1] == 'avisa-pendientes':
        avisa_pendientes(c)
    elif a[1] == 'prueba-conf':
        print('chat_id=%s segundo_factor=%s token_fichero=%s (existe: %s)'
              % (c['chat_id'], c.get('segundo_factor'), c['token_fichero'], os.path.exists(c['token_fichero'])))
    else:
        print('no sé «%s»' % a[1])
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
