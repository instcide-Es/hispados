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
import html
import os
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
GAMA = {'pentium': 'Hispa-Pentium', 'versiones': 'Hispa-386/486 (versiones.txt)', 'h64': 'Hispa-64'}


def registra(t):
    with open(REGISTRO, 'a', encoding='utf-8') as f:
        f.write('%s %s\n' % (H.hora(), H.limpio(t)))


def lee_conf():
    c = {'chat_id': '', 'token_fichero': '/etc/hispa-firma-telegram.token',
         'segundo_factor': 'no', 'espera_polling': '50'}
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


# ------------------------------------------------------------------ avisos
def avisa_pendientes(c):
    """manda un mensaje con botones por cada pendiente que aún no se avisó"""
    for ident in pendientes_con_permiso():
        marca = os.path.join(H.PENDIENTES, ident, '.telegram')
        if os.path.exists(marca) or H.id_viejo(ident) or os.path.exists(os.path.join(H.USADOS, ident)):
            continue
        r = lee_pendiente(ident)
        if r is None:
            continue
        cab, _, huella = r
        # limpio() quita el control pero NO escapa HTML: dentro de <pre>/<b> hay que
        # escapar < & > o parse_mode=HTML se rompe (o se cuela una etiqueta)
        texto = ('🖊 <b>Firmar %s</b>\nPedido <code>%s</code>\n\n<pre>%s</pre>\n\n¿Firmo?'
                 % (html.escape(H.limpio(titulo(cab))), ident, html.escape(resumen_de(ident)[:3500])))
        teclado = {'inline_keyboard': [[
            {'text': '✅ Sí, firmar', 'callback_data': 'f:%s:%s' % (ident, huella[:8])},
            {'text': '✖ No', 'callback_data': 'n:%s' % ident}]]}
        try:
            res = api(c, 'sendMessage', {'chat_id': c['chat_id'], 'text': texto, 'parse_mode': 'HTML',
                                         'reply_markup': json.dumps(teclado)})
            with open(marca, 'w') as f:
                f.write(str((res or {}).get('message_id', '')) + '\n')
            registra('%s %s avisado por Telegram' % (ident, cab['tipo']))
        except OSError as x:
            registra('%s no se pudo avisar: %s' % (ident, x))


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


def firma_ya():
    import subprocess
    subprocess.run(['systemctl', 'start', '--no-block', 'hispa-firma.service'],
                   capture_output=True)


def codigo_nuevo(ident):
    """(2.º factor) un código corto que el Panel enseña y Carlos reescribe"""
    cod = '%06d' % secrets.randbelow(1000000)
    H.escribe(os.path.join(H.PENDIENTES, ident, '.codigo'), ('%s %d\n' % (cod, H.ahora())).encode())
    # para el futuro Panel de Hispa-Servidor (un sitio local donde Carlos lo vea)
    H.escribe(os.path.join(H.ESTADO, 'panel-codigo.txt'),
              ('Código para firmar %s: %s (vale 10 min)\n' % (ident, cod)).encode())
    return cod


def comprueba_codigo(ident, texto):
    r = os.path.join(H.PENDIENTES, ident, '.codigo')
    try:
        cod, cuando = open(r).read().split()
    except (OSError, ValueError):
        return False
    return texto.strip() == cod and H.ahora() - int(cuando) < 600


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
    firma_ya()
    return 'firmado', 'Recibido: se firma %s ahora.' % titulo(cab)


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
    if parte[0] == 'n' and len(parte) == 2:
        estado, texto = 'no', 'Vale, NO se firma.'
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
    """(2.º factor) un mensaje de texto con el código; aprueba el pedido que espera código"""
    if not de_carlos(c, m) or c.get('segundo_factor', 'no') != 'si':
        return
    texto = (m.get('text') or '').strip()
    if not texto.isdigit():
        return
    for ident in pendientes_con_permiso():
        if os.path.exists(os.path.join(H.PENDIENTES, ident, '.codigo')) and comprueba_codigo(ident, texto):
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


def bucle(c):
    os.makedirs(H.ESTADO, exist_ok=True)
    registra('arranca el bucle de Telegram (chat %s, segundo factor %s)' % (c['chat_id'], c.get('segundo_factor')))
    while True:
        try:
            avisa_pendientes(c)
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
