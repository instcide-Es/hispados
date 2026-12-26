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
# No manda ningún mensaje real (api está sustituida). Corre en un PC con Linux.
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
    for d in ('estado', 'estado/pendientes', 'estado/hechos', 'estado/firmados', 'aprobados', 'estado/usados', 'llaves'):
        os.makedirs(os.path.join(base, d), exist_ok=True)

    # --- grabador de la API (nada de red) ---
    enviados = []

    def fake_api(c, metodo, params=None):
        enviados.append((metodo, params or {}))
        return {'message_id': 777}
    T.api = fake_api
    T.firma_ya = lambda: (True, '')  # no lanzar systemctl en la prueba
    c = T.lee_conf()

    H64 = b'a' * 64

    def crea_pendiente(ident, resumen=b'linea normal\r\n'):
        d = os.path.join(H.PENDIENTES, ident)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, 'PEDIDO.TXT'), 'wb').write(b'HISPA-FIRMA-PEDIDO 1\ntipo=pentium\nhecho=1\n')
        open(os.path.join(d, 'ANTES.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\nserie=1\r\npaquete=base 0.8.30 BASE.HPQ 100 ' + H64 + b' El sistema base\r\n')
        open(os.path.join(d, 'ANTES.FIR'), 'wb').write(b'ed25519 ' + b'0' * 128 + b'\r\n')
        open(os.path.join(d, 'CATALOGO.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\npaquete=base 0.8.31 BASE.HPQ 100 ' + H64 + b' El sistema base\r\n')
        open(os.path.join(d, 'RESUMEN.TXT'), 'wb').write(resumen)
        return d

    import json as J

    def cb(data, chat='424242', cid='q1'):
        return {'id': cid, 'from': {'id': int(chat)} if chat.isdigit() else {'id': chat},
                'message': {'message_id': 777, 'chat': {'id': int(chat)}, 'text': 'x'}, 'data': data}

    # ---- avisa_pendientes (T-1/T-2): varios mensajes, botón en el ÚLTIMO, huella, cabecera ----
    ident = nuevo_id()
    crea_pendiente(ident, b'Catalogo nuevo\r\n  + paquete=base 0.8.31\x1b[2J\r\n')  # con ESC
    enviados.clear()
    T.avisa_pendientes(c)
    envio = [e for e in enviados if e[0] == 'sendMessage']
    con_botones = [e for e in envio if 'reply_markup' in e[1]]
    comp('avisa_pendientes manda al menos un mensaje', len(envio) >= 1)
    comp('exactamente UN mensaje lleva botones (el último)', len(con_botones) == 1)
    tec = J.loads(con_botones[0][1]['reply_markup'])['inline_keyboard'][0] if con_botones else []
    datos = [b['callback_data'] for b in tec]
    r = T.lee_pendiente(ident); huella = r[2]
    comp('botón «Sí» lleva f:ID:huella8', datos and datos[0] == 'f:%s:%s' % (ident, huella[:8]))
    comp('botón «No» lleva n:ID', len(datos) == 2 and datos[1] == 'n:%s' % ident)
    comp('callback_data <= 64 octetos', all(len(d.encode()) <= 64 for d in datos))
    comp('ningún mensaje lleva caracteres de control', all(not H.tiene_control(e[1]['text']) for e in envio))
    hcat = T.huella_catalogo(r[0], r[1])[:12]
    comp('T-2 el mensaje de botones enseña la HUELLA del catálogo', hcat in con_botones[0][1]['text'])
    comp('T-2 cabecera humana (BASE 0.8.30 → 0.8.31)', 'BASE 0.8.30' in con_botones[0][1]['text'])
    comp('el aviso dice el PLAZO para contestar (hasta cuándo, cuánto queda y que si no, caduca)',
         'Tienes hasta el ' in con_botones[0][1]['text'] and ' h ' in con_botones[0][1]['text']
         and 'caduca' in con_botones[0][1]['text'])
    # el segundo mensaje: la ronda deja estado/tg-caducado-ID y el servicio lo dice UNA vez
    idc = nuevo_id()
    H.escribe(os.path.join(H.ESTADO, 'tg-caducado-' + idc), 'pentium\nnadie lo ha aprobado en 24 horas\n'.encode(), 0o644)
    H.escribe(os.path.join(H.ESTADO, 'tg-avisado-' + idc), b'555\n')
    antes_cad = len(enviados)
    T.avisa_caducados(c)
    dichos = [e for e in enviados[antes_cad:]]
    comp('caducado sin respuesta: segundo mensaje «ha CADUCADO… NO se ha firmado nada» y fuera los botones del aviso',
         any(e[0] == 'sendMessage' and idc in e[1]['text'] and 'CADUCADO sin respuesta' in e[1]['text']
             and 'NO se ha firmado nada' in e[1]['text'] and 'Hispa-Pentium' in e[1]['text'] for e in dichos)
         and any(e[0] == 'editMessageReplyMarkup' and e[1]['message_id'] == 555 for e in dichos))
    antes_cad = len(enviados)
    T.avisa_caducados(c)
    comp('caducado: se dice una sola vez', len(enviados) == antes_cad
         and not os.path.exists(os.path.join(H.ESTADO, 'tg-caducado-' + idc)))
    comp('T-8 la marca de avisado va en estado/ (no en pendientes/)',
         os.path.exists(os.path.join(H.ESTADO, 'tg-avisado-' + ident)) and not os.path.exists(os.path.join(H.PENDIENTES, ident, '.telegram')))
    enviados.clear(); T.avisa_pendientes(c)
    comp('no re-avisa lo ya avisado', not [e for e in enviados if e[0] == 'sendMessage'])

    # ---- T-1: resumen que NO cabe en un mensaje -> ENTERO en varios (no se corta) ----
    idl = nuevo_id()
    largo = '\r\n'.join('linea %04d con texto de relleno para ocupar sitio' % i for i in range(200))
    crea_pendiente(idl, (largo + '\r\nMARCA_FINAL_UNICA\r\n').encode())
    enviados.clear(); T.avisa_pendientes(c)
    textos = ''.join(e[1]['text'] for e in enviados if e[0] == 'sendMessage')
    comp('T-1 resumen largo: NO se corta (llega hasta la última línea)', 'MARCA_FINAL_UNICA' in textos)
    comp('T-1 resumen largo: sigue habiendo botón (cabe en <= MAX_MENSAJES)',
         any('reply_markup' in e[1] for e in enviados if e[0] == 'sendMessage'))

    # ---- T-1: resumen GIGANTE (> MAX_MENSAJES) -> NO botón, a la consola ----
    idg = nuevo_id()
    gigante = '\r\n'.join('relleno %05d ' % i + 'x' * 60 for i in range(600))
    crea_pendiente(idg, gigante.encode())
    enviados.clear(); T.avisa_pendientes(c)
    comp('T-1 resumen gigante: NINGÚN botón', not any('reply_markup' in e[1] for e in enviados if e[0] == 'sendMessage'))
    comp('T-1 resumen gigante: dice que se apruebe en la consola',
         any('consola' in e[1].get('text', '') for e in enviados if e[0] == 'sendMessage'))

    # ---- pulsación buena del chat de Carlos ----
    est = T.maneja_callback(c, cb('f:%s:%s' % (ident, huella[:8])))
    comp('pulsación buena -> firmado y deja aprobados/ID',
         est == 'firmado' and os.path.exists(os.path.join(H.APROBADOS, ident)))

    # ---- T-9: si firma_ya NO arranca, el mensaje NO miente ----
    idf = nuevo_id(); crea_pendiente(idf); hf = T.lee_pendiente(idf)[2]
    T.firma_ya = lambda: (False, 'Unit hispa-firma.service not found.')
    estado_f, texto_f = T.intenta_aprobar(c, idf, hf[:8], 'prueba')
    comp('T-9 aprobado aunque la firma no arranque (queda en aprobados/)',
         os.path.exists(os.path.join(H.APROBADOS, idf)))
    comp('T-9 el mensaje dice que NO arrancó (no miente con «se firma»)',
         'no ha arrancado' in texto_f.lower() and 'se firma ' not in texto_f)
    comp('T-9 _una_linea: colapsa a una línea y recorta a 200',
         '\n' not in T._una_linea('error\nen\nvarias\nlíneas') and len(T._una_linea('z' * 500)) == 200)
    T.firma_ya = lambda: (True, '')

    # ---- T-4/T-8: «No» rechaza DE VERDAD (orden en estado/ + dispara la ronda) ----
    idn = nuevo_id(); crea_pendiente(idn)
    disparos = []; T.firma_ya = lambda: (disparos.append(1) or (True, ''))
    est = T.maneja_callback(c, cb('n:%s' % idn, cid='qn'))
    comp('T-4 «No» deja la orden de rechazo en estado/ y lanza la ronda',
         est == 'no' and os.path.exists(os.path.join(H.ESTADO, 'tg-rechaza-' + idn)) and disparos)
    T.firma_ya = lambda: (True, '')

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

    # ---- segundo factor (T-6) ----
    open(conf, 'w').write('chat_id=424242\ntoken_fichero=%s\nsegundo_factor=si\n' % tok)
    c2 = T.lee_conf()

    def msg(texto):
        T.maneja_mensaje(c2, {'from': {'id': 424242}, 'chat': {'id': 424242}, 'text': texto})

    ident5 = nuevo_id(); crea_pendiente(ident5); h5 = T.lee_pendiente(ident5)[2]
    est = T.maneja_callback(c2, cb('f:%s:%s' % (ident5, h5[:8]), cid='q6'))
    comp('2.º factor: «Sí» pide código (aún no firma)',
         est == 'codigo' and not os.path.exists(os.path.join(H.APROBADOS, ident5)))
    comp('2.º factor: el código NO está en PENDIENTES (no legible por hispafirma)',
         not os.path.exists(os.path.join(H.PENDIENTES, ident5, '.codigo')) and T.hay_codigo(ident5))
    cod = open(T.codigo_path(ident5)).read().split()[0]
    msg(cod)
    comp('2.º factor: el código correcto firma', os.path.exists(os.path.join(H.APROBADOS, ident5)))

    # T-6: tras 5 intentos malos el código se invalida (ni el bueno vale)
    ident7 = nuevo_id(); crea_pendiente(ident7); h7 = T.lee_pendiente(ident7)[2]
    T.maneja_callback(c2, cb('f:%s:%s' % (ident7, h7[:8]), cid='q7'))
    cod7 = open(T.codigo_path(ident7)).read().split()[0]
    malo = '%06d' % ((int(cod7) + 1) % 1000000)
    for _ in range(5):
        msg(malo)
    comp('T-6 tras 5 intentos malos el código se invalida', not T.hay_codigo(ident7))
    msg(cod7)
    comp('T-6 tras invalidar, ni el código bueno firma', not os.path.exists(os.path.join(H.APROBADOS, ident7)))

    # ---- T-7: MISMA versión, OTRO contenido -> se destaca (no «sin cambios») ----
    id8 = nuevo_id()
    d8 = os.path.join(H.PENDIENTES, id8); os.makedirs(d8)
    open(os.path.join(d8, 'PEDIDO.TXT'), 'wb').write(b'HISPA-FIRMA-PEDIDO 1\ntipo=pentium\nhecho=1\n')
    open(os.path.join(d8, 'ANTES.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\nserie=1\r\npaquete=base 0.8.31 BASE.HPQ 100 ' + b'a' * 64 + b' El sistema base\r\n')
    open(os.path.join(d8, 'ANTES.FIR'), 'wb').write(b'ed25519 ' + b'0' * 128 + b'\r\n')
    # misma versión 0.8.31, pero OTRA suma (b*64) y OTRO tamaño (200)
    open(os.path.join(d8, 'CATALOGO.TXT'), 'wb').write(b'HPQ-CATALOGO 1\r\npaquete=base 0.8.31 BASE.HPQ 200 ' + b'b' * 64 + b' El sistema base\r\n')
    open(os.path.join(d8, 'RESUMEN.TXT'), 'wb').write(b'cambia la suma\r\n')
    r8 = T.lee_pendiente(id8)
    cabh = T.cabecera_humana(r8[0], r8[1])
    comp('T-7 misma versión/otro contenido: se DESTACA (no «sin cambios»)',
         'MISMA VERSIÓN, OTRO CONTENIDO' in cabh and 'MISMA VERSIÓN/OTRO CONTENIDO' in cabh and 'sin cambios' not in cabh)

    # ---- T-7 versiones.txt: actualización normal NO salta la alarma; misma versión sí ----
    cabv = {'tipo': 'versiones'}
    v_antes = b'firmado=1\r\n[0.9.37]\r\nedicion=Hispa-386\r\npaquete=http://x/a-0.9.37.paq\r\nsha256=aaa\r\noctetos=100\r\n'
    v_sube = b'[0.9.38]\r\nedicion=Hispa-386\r\npaquete=http://x/a-0.9.38.paq\r\nsha256=bbb\r\noctetos=120\r\n'
    cabsube = T.cabecera_humana(cabv, {'ANTES.TXT': v_antes, 'NUEVO.TXT': v_sube})
    comp('T-7 versiones: actualización normal (0.9.37→0.9.38) NO salta ⚠',
         'MISMA VERSIÓN, OTRO CONTENIDO' not in cabsube and '0.9.37' in cabsube and '0.9.38' in cabsube)
    v_raro = b'[0.9.37]\r\nedicion=Hispa-386\r\npaquete=http://x/a-0.9.37.paq\r\nsha256=ZZZ\r\noctetos=999\r\n'
    cabraro = T.cabecera_humana(cabv, {'ANTES.TXT': v_antes, 'NUEVO.TXT': v_raro})
    comp('T-7 versiones: MISMA versión (0.9.37) y otra suma/tamaño -> ⚠',
         'MISMA VERSIÓN, OTRO CONTENIDO' in cabraro)

    # ---- T-8: el código NO escribe en pendientes/ (solo lee); escribe en estado/ ----
    id9 = nuevo_id(); crea_pendiente(id9)
    antes_ls = set(os.listdir(os.path.join(H.PENDIENTES, id9)))
    enviados.clear(); T.avisa_pendientes(c)                 # avisa
    T.maneja_callback(c, cb('n:%s' % id9, cid='q8'))        # «No»
    despues_ls = set(os.listdir(os.path.join(H.PENDIENTES, id9)))
    comp('T-8 avisar y «No» NO tocan pendientes/ID (ni .telegram ni RECHAZADO)', antes_ls == despues_ls)

    # ---- T-2b: Carlos pide la ventana con /pendientes ----
    idp = nuevo_id(); crea_pendiente(idp)
    # ya avisado (marca puesta en estado/) pero /pendientes lo reenvía igual
    open(os.path.join(H.ESTADO, 'tg-avisado-' + idp), 'w').close()
    enviados.clear()
    T.maneja_mensaje(c, {'from': {'id': 424242}, 'chat': {'id': 424242}, 'text': '/pendientes'})
    comp('T-2b /pendientes reenvía la ventana con botón',
         any('reply_markup' in e[1] for e in enviados if e[0] == 'sendMessage'))
    # de otro chat, /pendientes no hace nada
    enviados.clear()
    T.maneja_mensaje(c, {'from': {'id': 999}, 'chat': {'id': 999}, 'text': '/pendientes'})
    comp('T-2b /pendientes de otro chat no manda nada', not enviados)

    # ---- T-8 (integración): la RONDA rechaza de verdad al ver la orden tg-rechaza ----
    from cryptography.hazmat.primitives.asymmetric import ed25519
    from cryptography.hazmat.primitives import serialization as s
    open(os.path.join(H.BASE, 'llaves', 'familia-ed25519.key'), 'w').write(
        ed25519.Ed25519PrivateKey.generate().private_bytes(s.Encoding.Raw, s.PrivateFormat.Raw, s.NoEncryption()).hex())
    idr = nuevo_id(); crea_pendiente(idr)
    open(os.path.join(H.ESTADO, 'tg-rechaza-' + idr), 'w').close()
    vistas = []
    H.responde = lambda vps, ident, info, arch: vistas.append((ident, info.get('estado'), info.get('motivo', '')))
    H.huella_pq = lambda: '0000'        # no hace falta FIRMAPQ para rechazar
    H.reloj_ok = lambda: 'si'
    H.lee_conf = lambda: {'servidor': 'x', 'puerto': '22', 'usuario': 'u', 'llave_ssh': '',
                          'known_hosts': '', 'publica_ed': '', 'huella_pq': ''}

    class Vps:
        def __init__(self, c): pass
        def lista(self, d): return {idr: ('d', 0)} if d == 'pedidos' else {}
        def sftp(self, o, cwd=None): return []
    H.VPS = Vps
    H.ronda()
    comp('T-8 la ronda RECHAZA por la orden de Telegram y descarta el pedido',
         any(i == idr and e == 'rechazado' and 'Telegram' in m for i, e, m in vistas)
         and not os.path.isdir(os.path.join(H.PENDIENTES, idr)))

    print('\n==== %d BIEN, %d MAL' % (len(OK), len(MAL)))
    shutil.rmtree(base, ignore_errors=True)
    return 1 if MAL else 0


if __name__ == '__main__':
    sys.exit(main())
