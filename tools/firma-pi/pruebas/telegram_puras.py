#!/usr/bin/python3 -I
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/pruebas/telegram_puras.py - prueba la aprobación por Telegram SIN
# red ni molestar a Carlos: monta un estado de prueba (HISPA_FIRMA_BASE), simula
# la API de Telegram (sustituye telegram_firma.api por un grabador) y comprueba:
#  - avisa_pendientes manda el mensaje con los botones (callback_data f:ID:huella,
#    n:ID; <= 64 octetos) y el texto va LIMPIO (sin control/bidi);
#  - una pulsación buena del chat de Carlos deja la aprobación (aprobados/ID);
#  - de OTRO chat se ignora y se apunta;
#  - un ID caducado (más de 48 h), uno ya usado y un botón con huella que no cuadra
#    NO aprueban;
#  - el segundo factor: «Sí» pide código y el mensaje con el código aprueba.
# No manda ningún mensaje real (api está sustituida). Corre en el VPS o el E14.
import os
import sys
import tempfile
import time
import shutil

AQUI = os.path.dirname(os.path.abspath(__file__))
OK, MAL = [], []


def comp(n, c):
    (OK if c else MAL).append(n)
    print(('BIEN ' if c else 'MAL  ') + n)


def nuevo_id(cuando=None):
    import random
    t = time.strftime('%Y%m%d-%H%M%S', time.localtime(cuando or time.time()))
    return t + '-' + ''.join(random.choice('abcdefghijklmnopqrstuvwxyz0123456789') for _ in range(6))


def main():
    base = tempfile.mkdtemp(prefix='tg-puras-')
    os.environ['HISPA_FIRMA_BASE'] = base
    conf = os.path.join(base, 'tg.conf')
    tok = os.path.join(base, 'tok'); open(tok, 'w').write('123:FALSO')
    open(conf, 'w').write('chat_id=424242\ntoken_fichero=%s\nsegundo_factor=no\n' % tok)
    os.environ['HISPA_TG_CONF'] = conf
    sys.path.insert(0, os.path.join(AQUI, '..', 'pi'))
    import telegram_firma as T
    H = T.H
    for d in ('estado', 'estado/pendientes', 'aprobados', 'estado/usados'):
        os.makedirs(os.path.join(base, d), exist_ok=True)

    # --- grabador de la API (nada de red) ---
    enviados = []

    def fake_api(c, metodo, params=None):
        enviados.append((metodo, params or {}))
        return {'message_id': 777}
    T.api = fake_api
    T.firma_ya = lambda: None       # no lanzar systemctl en la prueba
    c = T.lee_conf()

    def crea_pendiente(ident, resumen=b'linea normal\r\n'):
        d = os.path.join(H.PENDIENTES, ident)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, 'PEDIDO.TXT'), 'wb').write(b'HISPA-FIRMA-PEDIDO 1\ntipo=pentium\nhecho=1\n')
        open(os.path.join(d, 'ANTES.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\nserie=1\r\n')
        open(os.path.join(d, 'ANTES.FIR'), 'wb').write(b'ed25519 ' + b'0' * 128 + b'\r\n')
        open(os.path.join(d, 'CATALOGO.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\n')
        open(os.path.join(d, 'RESUMEN.TXT'), 'wb').write(resumen)
        return d

    # ---- avisa_pendientes: mensaje con botones, texto limpio ----
    ident = nuevo_id()
    crea_pendiente(ident, b'Catalogo nuevo\r\n  PONE paquete=base 0.8.31\x1b[2J\r\n')  # con ESC
    enviados.clear()
    T.avisa_pendientes(c)
    envio = [e for e in enviados if e[0] == 'sendMessage']
    comp('avisa_pendientes manda un sendMessage', len(envio) == 1)
    import json as J
    tec = J.loads(envio[0][1]['reply_markup'])['inline_keyboard'][0] if envio else []
    datos = [b['callback_data'] for b in tec]
    r = T.lee_pendiente(ident); huella = r[2]
    comp('botón «Sí» lleva f:ID:huella8', datos and datos[0] == 'f:%s:%s' % (ident, huella[:8]))
    comp('botón «No» lleva n:ID', len(datos) == 2 and datos[1] == 'n:%s' % ident)
    comp('callback_data <= 64 octetos', all(len(d.encode()) <= 64 for d in datos))
    comp('el texto del aviso va LIMPIO (sin control)', envio and not H.tiene_control(envio[0][1]['text']))
    comp('se marca .telegram (no vuelve a avisar)', os.path.exists(os.path.join(H.PENDIENTES, ident, '.telegram')))
    enviados.clear(); T.avisa_pendientes(c)
    comp('no re-avisa lo ya avisado', not [e for e in enviados if e[0] == 'sendMessage'])

    # ---- pulsación buena del chat de Carlos ----
    def cb(data, chat='424242', cid='q1'):
        return {'id': cid, 'from': {'id': int(chat)} if chat.isdigit() else {'id': chat},
                'message': {'message_id': 777, 'chat': {'id': int(chat)}, 'text': 'x'}, 'data': data}
    est = T.maneja_callback(c, cb('f:%s:%s' % (ident, huella[:8])))
    comp('pulsación buena -> firmado y deja aprobados/ID',
         est == 'firmado' and os.path.exists(os.path.join(H.APROBADOS, ident)))

    # ---- de OTRO chat: ignorado y apuntado ----
    ident2 = nuevo_id(); crea_pendiente(ident2); h2 = T.lee_pendiente(ident2)[2]
    est = T.maneja_callback(c, cb('f:%s:%s' % (ident2, h2[:8]), chat='999999', cid='q2'))
    reg = open(os.path.join(H.ESTADO, 'telegram.log')).read() if os.path.exists(os.path.join(H.ESTADO, 'telegram.log')) else ''
    comp('pulsación de otro chat NO aprueba y se apunta',
         not os.path.exists(os.path.join(H.APROBADOS, ident2)) and 'lista blanca' in reg)

    # ---- ID caducado (más de 48 h) ----
    viejo = nuevo_id(time.time() - 60 * 3600); crea_pendiente(viejo); hv = T.lee_pendiente(viejo)[2]
    est = T.maneja_callback(c, cb('f:%s:%s' % (viejo, hv[:8]), cid='q3'))
    comp('ID caducado -> no firma', est == 'caducado' and not os.path.exists(os.path.join(H.APROBADOS, viejo)))

    # ---- ya usado ----
    ident3 = nuevo_id(); crea_pendiente(ident3); h3 = T.lee_pendiente(ident3)[2]
    open(os.path.join(H.USADOS, ident3), 'w').close()
    est = T.maneja_callback(c, cb('f:%s:%s' % (ident3, h3[:8]), cid='q4'))
    comp('permiso ya usado -> no firma otra vez', est == 'usado' and not os.path.exists(os.path.join(H.APROBADOS, ident3)))

    # ---- huella del botón que no cuadra (el pedido cambió) ----
    ident4 = nuevo_id(); crea_pendiente(ident4)
    est = T.maneja_callback(c, cb('f:%s:%s' % (ident4, 'deadbeef'), cid='q5'))
    comp('huella del botón no cuadra -> no firma', est == 'cambiado' and not os.path.exists(os.path.join(H.APROBADOS, ident4)))

    # ---- un update repetido no se procesa dos veces (ya_visto) ----
    comp('ya_visto: la 1.ª vez no, la 2.ª sí', (not T.ya_visto('rep')) and T.ya_visto('rep'))

    # ---- segundo factor ----
    open(conf, 'w').write('chat_id=424242\ntoken_fichero=%s\nsegundo_factor=si\n' % tok)
    c2 = T.lee_conf()
    ident5 = nuevo_id(); crea_pendiente(ident5); h5 = T.lee_pendiente(ident5)[2]
    est = T.maneja_callback(c2, cb('f:%s:%s' % (ident5, h5[:8]), cid='q6'))
    comp('2.º factor: «Sí» pide código (aún no firma)',
         est == 'codigo' and not os.path.exists(os.path.join(H.APROBADOS, ident5)))
    cod = open(os.path.join(H.PENDIENTES, ident5, '.codigo')).read().split()[0]
    T.maneja_mensaje(c2, {'from': {'id': 424242}, 'chat': {'id': 424242}, 'text': cod})
    comp('2.º factor: el código correcto firma', os.path.exists(os.path.join(H.APROBADOS, ident5)))
    ident6 = nuevo_id(); crea_pendiente(ident6); h6 = T.lee_pendiente(ident6)[2]
    T.maneja_callback(c2, cb('f:%s:%s' % (ident6, h6[:8]), cid='q7'))
    T.maneja_mensaje(c2, {'from': {'id': 424242}, 'chat': {'id': 424242}, 'text': '000000'})
    comp('2.º factor: un código que no vale no firma', not os.path.exists(os.path.join(H.APROBADOS, ident6)))

    print('\n==== %d BIEN, %d MAL' % (len(OK), len(MAL)))
    shutil.rmtree(base, ignore_errors=True)
    return 1 if MAL else 0


if __name__ == '__main__':
    sys.exit(main())
