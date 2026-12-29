#!/usr/bin/env python3
# pruebas_vigia.py - pruebas de hispa_vigia.py (sin red de verdad: un socket
# UDP en 127.0.0.1 y una orden falsa que apunta lo que recibe).
#   python3 -I tools/pruebas_vigia.py
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import ast
import os
import socket
import stat
import sys
import tempfile
import threading

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hispa_vigia as hv  # noqa: E402

BIEN = 0
MAL = 0


def mira(ok, q):
    global BIEN, MAL
    if ok:
        BIEN += 1
        print("  bien: " + q)
    else:
        MAL += 1
        print("  MAL:  " + q)


def aviso(placa="1A2B", suceso=1, estado="respaldo", motivo="la versión nueva no se confirmó", extra=""):
    return ("HISPA-ARM AVISO 1\nplaca: %s\nsuceso: %d\nestado: %s\nversion: Hispa-ARM 0.0.9, serie 9 (ranura A)\nmotivo: %s\n%s"
            % (placa, suceso, estado, motivo, extra)).encode()


def main():
    print("== El vigía (hispa_vigia.py) ==")
    with tempfile.TemporaryDirectory(prefix="hispa-vigia-") as tmp:
        apunte = os.path.join(tmp, "recibido.txt")
        orden = os.path.join(tmp, "manda")
        with open(orden, "w") as f:
            f.write("#!%s\nimport sys\nopen(%r, 'a', encoding='utf-8').write(repr(sys.argv[1:]) + '\\n')\n" % (sys.executable, apunte))
        os.chmod(orden, stat.S_IRWXU)
        reloj = [1000000.0]
        regs = []
        v = hv.Vigia([orden, "--asunto", "Hispa ARM; rm -rf /"], ["192.168.1.0/24", "127.0.0.0/8"],
                     os.path.join(tmp, "estado", "e.json"), 24, reloj=lambda: reloj[0], registro=regs.append)

        def recibidos():
            if not os.path.exists(apunte):
                return []
            return [ast.literal_eval(l) for l in open(apunte, encoding="utf-8").read().splitlines()]

        r = v.recibe(aviso(), "192.168.1.30")
        mira(r == b"HISPA-ARM ACUSE 1A2B 1\n", "un aviso bueno: acuse «HISPA-ARM ACUSE 1A2B 1»")
        rec = recibidos()
        mira(len(rec) == 1 and rec[0][:2] == ["--asunto", "Hispa ARM; rm -rf /"] and "AVISO del arranque con dos copias" in rec[0][2] and "Motivo: la versión nueva no se confirmó" in rec[0][2] and "COPIA DE RESPALDO" not in rec[0][2],
             "la orden recibe sus argumentos tal cual (sin shell) y el texto como último argumento: «AVISO del arranque con dos copias» y el motivo que manda la placa (no dice «COPIA DE RESPALDO» por su cuenta)")
        for i in range(20):
            v.recibe(aviso(), "192.168.1.30")
        mira(len(recibidos()) == 1, "la placa repite el mismo suceso 20 veces: un solo aviso (pero acuse a cada uno)")
        reloj[0] += 3600 * 5
        v.recibe(aviso(estado="sigue"), "192.168.1.30")
        mira(len(recibidos()) == 1, "5 horas después «sigue»: no se recuerda todavía")
        reloj[0] += 3600 * 20
        v.recibe(aviso(estado="sigue"), "192.168.1.30")
        rec = recibidos()
        mira(len(rec) == 2 and "recordatorio" in rec[1][2] and "SIGUE con el AVISO del arranque con dos copias" in rec[1][2],
             "pasadas 24 h y sigue con el aviso: UN recordatorio")
        v.recibe(aviso(estado="sigue"), "192.168.1.30")
        mira(len(recibidos()) == 2, "y no otro hasta el día siguiente")
        v.recibe(aviso(suceso=2, motivo="la copia estable está estropeada"), "192.168.1.30")
        mira(len(recibidos()) == 3, "un suceso nuevo: aviso nuevo")
        v.recibe(aviso(suceso=1, motivo="el estado de la tarjeta se había perdido"), "192.168.1.30")
        mira(len(recibidos()) == 4, "el mismo número de suceso con otro motivo (estado perdido, la cuenta vuelve a 1): aviso nuevo")
        # el estado sobrevive a reiniciar el vigía
        v2 = hv.Vigia([orden], ["192.168.1.0/24"], os.path.join(tmp, "estado", "e.json"), 24, reloj=lambda: reloj[0],
                      registro=regs.append)
        v2.recibe(aviso(suceso=1, motivo="el estado de la tarjeta se había perdido"), "192.168.1.30")
        mira(len(recibidos()) == 4, "reiniciado el vigía, no repite lo ya avisado (estado en disco)")

        # lo hostil
        n0 = len(recibidos())
        malos = [
            (aviso(), "8.8.8.8", "de fuera de la red permitida"),
            (b"x" * 2000, "192.168.1.30", "2000 octetos"),
            (aviso(extra="relleno: " + "a" * 1100), "192.168.1.30", "más de 1024 octetos"),
            (b"\xff\xfe" + aviso(), "192.168.1.30", "no es UTF-8"),
            (aviso(placa="../../etc/passwd"[:4]), "192.168.1.30", "placa que no es hexadecimal"),
            (aviso(placa="$(id"), "192.168.1.30", "placa con «$(»"),
            (aviso().replace(b"suceso: 1", b"suceso: -1"), "192.168.1.30", "suceso negativo"),
            (aviso().replace(b"suceso: 1", b"suceso: 99999999999"), "192.168.1.30", "suceso enorme"),
            (aviso(estado="borra"), "192.168.1.30", "estado que no existe"),
            (aviso(extra="orden: /bin/sh\n"), "192.168.1.30", "un campo de más"),
            (aviso().replace(b"motivo:", b"motivo2:"), "192.168.1.30", "falta un campo"),
            (aviso().replace(b"HISPA-ARM AVISO 1", b"HISPA-ARM AVISO 2"), "192.168.1.30", "otra versión del aviso"),
            (aviso(extra="placa: 1A2B\n"), "192.168.1.30", "un campo repetido"),
            (b"", "192.168.1.30", "vacío"),
            (aviso(), "no-es-ip", "dirección rara"),
        ]
        for d, ip, q in malos:
            mira(v.recibe(d, ip) is None, "no se acepta (ni se acusa): " + q)
        mira(len(recibidos()) == n0, "nada de lo hostil llega a la orden")
        r = v.recibe(aviso(suceso=7, motivo="línea con \x1b[31mESC\x1b[0m y \u202eal revés \u0007"), "192.168.1.30")
        rec = recibidos()
        mira(r is not None and "\x1b" not in rec[-1][2] and "\u202e" not in rec[-1][2] and "\x07" not in rec[-1][2],
             "los controles (ESC, BEL, cambio de dirección) se quitan del texto")
        mira(all(";" not in x or x == "Hispa ARM; rm -rf /" for x in rec[-1][:2]),
             "lo recibido no se mete en los argumentos de la orden, solo en el texto")

        # la orden que falla: no revienta y se reintenta (no a cada datagrama)
        mala = hv.Vigia([os.path.join(tmp, "no-existe")], ["127.0.0.0/8"], os.path.join(tmp, "e2.json"), 24,
                        reloj=lambda: reloj[0], registro=regs.append)
        mira(mala.recibe(aviso(), "127.0.0.1") is not None and any("NO SE PUDO" in x for x in regs),
             "si la orden no existe o falla: acusa igual y lo apunta en el registro")
        n = len(regs)
        mala.recibe(aviso(), "127.0.0.1")
        mira(len(regs) == n, "y no la reintenta a cada datagrama")

        # V-1: avisos falsos a chorro (cada uno con otra «placa»): la orden
        # no se dispara más de «avisos_hora» veces en una hora
        apunte_n = len(recibidos())
        regs_t = []
        vt = hv.Vigia([orden], ["192.168.1.0/24"], os.path.join(tmp, "e5.json"), 24, reloj=lambda: reloj[0],
                      registro=regs_t.append)
        for i in range(500):
            vt.recibe(aviso(placa="%04X" % i), "192.168.1.%d" % (i % 250 + 1))
        mira(len(recibidos()) - apunte_n == 10 and vt.descartados == 490,
             "V-1: 500 avisos falsos de placas distintas en un momento: la orden se lanza 10 veces (%d) y se cuentan 490 sin atender (%d)"
             % (len(recibidos()) - apunte_n, vt.descartados))
        mira(sum("TOPE" in x for x in regs_t) == 1, "V-1: el tope se apunta en el registro UNA vez por hora, no 490")
        mira(vt.recibe(aviso(placa="0FFF"), "192.168.1.7") is None, "V-1: pasado el tope no se acusa (la placa de verdad lo repetirá)")
        reloj[0] += 3601
        n1 = len(recibidos())
        for i in range(500, 1000):
            vt.recibe(aviso(placa="%04X" % i), "192.168.1.%d" % (i % 250 + 1))
        mira(len(recibidos()) - n1 == 10 and len(vt.estado) <= 64,
             "V-1: una hora después, otros 10 como mucho, y nunca más de 64 placas recordadas (%d)" % len(vt.estado))
        reloj[0] += 3601
        vt2 = hv.Vigia([orden], ["192.168.1.0/24"], os.path.join(tmp, "e6.json"), 24, reloj=lambda: reloj[0],
                       registro=regs_t.append, max_placas=3)
        for i in range(10):
            vt2.recibe(aviso(placa="%04X" % (0x100 + i)), "192.168.1.9")
        mira(len(vt2.estado) == 3 and vt2.recibe(aviso(placa="0100"), "192.168.1.9") is not None,
             "V-1: con max_placas = 3 solo se recuerdan 3 y las ya conocidas se siguen acusando")
        n2 = len(recibidos())
        vc = hv.Vigia([orden], ["192.168.1.0/24"], os.path.join(tmp, "e7.json"), 24, reloj=lambda: reloj[0],
                      registro=regs_t.append, placas=["1A2B"])
        r_otra = vc.recibe(aviso(placa="BEEF"), "192.168.1.30")
        r_mia = vc.recibe(aviso(placa="1A2B"), "192.168.1.30")
        mira(r_otra is None and r_mia is not None and len(recibidos()) - n2 == 1 and vc.descartados == 1,
             "V-1: con «placas = 1A2B», la BEEF se cuenta y se tira sin disparar nada; la 1A2B sí")

        # V-4: el cupo lleno de placas falsas no deja fuera a la de verdad para siempre
        reloj[0] += 3600 * 30
        regs_c = []
        ruta_c = os.path.join(tmp, "e9.json")
        vk = hv.Vigia([orden], ["192.168.1.0/24"], ruta_c, 24, reloj=lambda: reloj[0], registro=regs_c.append,
                      max_placas=5, avisos_hora=1000)
        for i in range(5):
            vk.recibe(aviso(placa="%04X" % (0xF00 + i)), "192.168.1.66")
        lleno = vk.recibe(aviso(placa="1A2B"), "192.168.1.30") is None
        reloj[0] += 86400 * 3
        vk.recibe(aviso(placa="0F00", suceso=1), "192.168.1.66")     # una falsa que sigue sonando
        reloj[0] += 86400 * 5                                        # 8 días desde las demás
        vk2 = hv.Vigia([orden], ["192.168.1.0/24"], ruta_c, 24, reloj=lambda: reloj[0], registro=regs_c.append,
                       max_placas=5, avisos_hora=1000)               # (también tras reiniciar el vigía)
        r_verdad = vk2.recibe(aviso(placa="1A2B"), "192.168.1.30")
        mira(lleno and r_verdad is not None and "0F00@192.168.1.66" in vk2.estado and len(vk2.estado) == 2
             and any("olvidadas 4" in x for x in regs_c),
             "V-4: 5 placas falsas llenan el cupo; a los 7 días se olvidan las no oídas (4) y la de verdad entra")
        reloj[0] += 86400 * 8
        vk2.recibe(aviso(placa="1A2B", suceso=9), "192.168.1.30")
        mira(list(vk2.estado) == ["1A2B@192.168.1.30"], "V-4: y la que deja de sonar también caduca (solo queda la que suena)")

        # V-2: un estado.json con tipos raros, y un disco que no deja guardar
        raro = os.path.join(tmp, "raro.json")
        with open(raro, "w") as f:
            f.write('{"1A2B@192.168.1.30": {"suceso": "x", "motivo": 3, "ultimo_aviso": "ayer"},'
                    ' "00FF@192.168.1.31": {"suceso": 1, "motivo": "m", "version": "v", "ultimo_aviso": true},'
                    ' "0A0A@192.168.1.32": [1, 2], "5": 7,'
                    ' "0B0B@192.168.1.33": {"suceso": 2, "motivo": "bien", "version": "v", "ultimo_aviso": 5}}')
        regs_r = []
        try:
            vr2 = hv.Vigia([orden], ["192.168.1.0/24"], raro, 24, reloj=lambda: reloj[0], registro=regs_r.append)
            r1 = vr2.recibe(aviso(placa="1A2B"), "192.168.1.30")
            r2 = vr2.recibe(aviso(placa="00FF"), "192.168.1.31")
            ok = r1 is not None and r2 is not None and list(vr2.estado) != [] and "0A0A@192.168.1.32" not in vr2.estado
        except Exception as x:
            ok = False
            print("      excepción: %r" % x)
        mira(ok, "V-2: un estado.json con tipos raros: se tiran esas entradas y el vigía sigue atendiendo")
        with open(raro, "w") as f:
            f.write("[" * 100000)
        try:
            hv.Vigia([orden], ["192.168.1.0/24"], raro, 24, registro=regs_r.append)
            ok = True
        except Exception as x:
            ok = False
            print("      excepción: %r" % x)
        mira(ok, "V-2: un estado.json anidado sin fin: arranca igual (estado vacío)")
        ocupado = os.path.join(tmp, "dir-en-vez-de-archivo")
        os.makedirs(os.path.join(ocupado, "x.json"))
        regs_d = []
        vd = hv.Vigia([orden], ["192.168.1.0/24"], os.path.join(ocupado, "x.json"), 24, reloj=lambda: reloj[0],
                      registro=regs_d.append)
        try:
            r = vd.recibe(aviso(placa="0C0C"), "192.168.1.30")
            ok = r is not None and any("NO SE PUEDE GUARDAR" in x for x in regs_d)
        except Exception as x:
            ok = False
            print("      excepción: %r" % x)
        mira(ok, "V-2: si no se puede guardar el estado (disco lleno, permisos): se dice, se acusa y se sigue")

        class Revienta(hv.Vigia):
            def recibe(self, datos, ip):
                raise RuntimeError("algo raro")
        sv = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sv.bind(("127.0.0.1", 0))
        sv.settimeout(2)
        regs_v = []
        vv = Revienta([orden], ["127.0.0.0/8"], os.path.join(tmp, "e8.json"), 24, registro=regs_v.append)
        cv = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        cv.sendto(aviso(), sv.getsockname())
        try:
            hv.sirve(sv, vv, True)
            ok = any("FALLO" in x for x in regs_v)
        except Exception as x:
            ok = False
            print("      excepción: %r" % x)
        mira(ok, "V-2: una excepción al atender un datagrama no tira el servicio (se apunta y se sigue)")
        sv.close()
        cv.close()

        # la configuración
        ini = os.path.join(tmp, "v.ini")
        with open(ini, "w") as f:
            f.write("[vigia]\nescucha = 127.0.0.1:0\npermitidas = 127.0.0.0/8\nestado = %s\norden = %s --asunto \"Hispa ARM\"\n"
                    % (os.path.join(tmp, "e3.json"), orden))
        h, p, o, perm, est, horas, plc, ah, mp, cad = hv.lee_config(ini)
        mira(o == [orden, "--asunto", "Hispa ARM"] and perm == ["127.0.0.0/8"] and horas == 24 and plc is None and ah == 10 and mp == 64
             and cad == 7,
             "lee vigia.ini (orden partida sin shell; topes por omisión 10 avisos/hora y 64 placas)")
        with open(ini, "a") as f:
            f.write("placas = 1a2b, 00FF\navisos_hora = 3\nmax_placas = 5\ncaducidad_dias = 2.5\n")
        h, p, o, perm, est, horas, plc, ah, mp, cad = hv.lee_config(ini)
        mira(plc == ["1A2B", "00FF"] and ah == 3 and mp == 5 and cad == 2.5,
             "V-1/V-4: lee «placas», «avisos_hora», «max_placas» y «caducidad_dias»")
        with open(ini, "a") as f:
            f.write("placas = 1A2B, ../x\n")
        try:
            hv.lee_config(ini)
            mira(False, "V-1: una «placa» que no es de 4 cifras hexadecimales: se niega")
        except (ValueError, Exception):
            mira(True, "V-1: una «placa» que no es de 4 cifras hexadecimales: se niega")
        with open(ini, "w") as f:
            f.write("[vigia]\norden = manda-aviso\n")
        try:
            hv.lee_config(ini)
            mira(False, "una orden sin ruta completa: se niega")
        except ValueError:
            mira(True, "una orden sin ruta completa: se niega")

        # por la red (UDP en 127.0.0.1): el acuse vuelve al puerto de la placa
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.bind(("127.0.0.1", 0))
        s.settimeout(5)
        vr = hv.Vigia([orden], ["127.0.0.0/8"], os.path.join(tmp, "e4.json"), 24, registro=regs.append)
        hilo = threading.Thread(target=hv.sirve, args=(s, vr, True))
        hilo.start()
        c = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        c.settimeout(5)
        c.sendto(aviso(placa="00FF", suceso=3), s.getsockname())
        try:
            resp = c.recv(200)
        except socket.timeout:
            resp = b""
        hilo.join(5)
        mira(resp == b"HISPA-ARM ACUSE 00FF 3\n", "por UDP de verdad: el acuse vuelve a quien lo mandó")
        s.close()
        c.close()
    print("Pruebas del vigía: %d bien, %d mal" % (BIEN, MAL))
    return 1 if MAL else 0


if __name__ == "__main__":
    sys.exit(main())
