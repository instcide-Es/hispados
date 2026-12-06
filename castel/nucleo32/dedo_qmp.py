#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""dedo_qmp.py SOCKET_QMP ANCHO ALTO GIRO ORDEN... - (TOUCHPAD-TÁCTIL) el dedo
en la tableta de QEMU (usb-tablet, con «tabletausb»: Hispa-Pentium la lleva
como pantalla táctil) para probar la pantalla táctil COMO UN TOUCHPAD (lo de
fábrica desde el 05/12/2026): la flecha no salta al dedo, se mueve lo que se
mueve el dedo, y los clics van donde está ella.

Órdenes (los puntos, los de la pantalla como se ve; con GIRO 90/180/270, se
pasan a los de la de verdad, como probar.sh):
  mueve DX DY     desliza un dedo DX, DY puntos, a pasos de 2 (la flecha se
                  mueve eso mismo: sin aceleración, que empieza en 4 puntos
                  de una vez), empezando donde quepa (varias pasadas si hace
                  falta)
  toque           un toque corto (donde sea: el clic, donde está la flecha)
  doble           dos toques seguidos (doble clic)
  medio DX DY     toque y medio: toca, levanta, vuelve a tocar y, sin
                  levantar, arrastra DX, DY; luego levanta
  esquina         la flecha, arriba a la izquierda del todo (en 0, 0)
  pausa S
Por el monitor QMP de QEMU (input-send-event), con su propio socket.
"""
import json, socket, sys, time


class Qmp:
    def __init__(self, ruta):
        self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.s.connect(ruta)
        self.s.settimeout(2)
        self.f = self.s.makefile('rwb')
        self.f.readline()                       # el saludo
        self.orden({'execute': 'qmp_capabilities'})

    def orden(self, o):
        self.f.write((json.dumps(o) + '\n').encode())
        self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if 'return' in r or 'error' in r:
                return r

    def eventos(self, ev):
        self.orden({'execute': 'input-send-event', 'arguments': {'events': ev}})


def main():
    q = Qmp(sys.argv[1])
    an, al, giro = int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
    a = sys.argv[5:]

    def fis(x, y):
        if giro == 90:
            return an - 1 - y, x
        if giro == 180:
            return an - 1 - x, al - 1 - y
        if giro == 270:
            return y, al - 1 - x
        return x, y
    # lo que mide lo que se ve
    van, val = (al, an) if giro in (90, 270) else (an, al)

    def pon(x, y):
        x, y = fis(x, y)
        q.eventos([{'type': 'abs', 'data': {'axis': 'x', 'value': x * 32768 // an}},
                   {'type': 'abs', 'data': {'axis': 'y', 'value': y * 32768 // al}}])

    def boton(abajo):
        q.eventos([{'type': 'btn', 'data': {'down': abajo, 'button': 'left'}}])

    def pasada(x0, y0, dx, dy, espera=0.02):
        # de (x0, y0) a (x0 + dx, y0 + dy), a pasos de 2 puntos (y el dedo, puesto)
        n = max(abs(dx), abs(dy)) // 2 + 1
        for i in range(1, n + 1):
            pon(x0 + dx * i // n, y0 + dy * i // n)
            time.sleep(espera)

    def mueve(dx, dy, pulsado=False):
        # en pasadas que quepan en la pantalla (como mucho, lo que mide menos 40)
        while dx or dy:
            px = max(-(van - 40), min(van - 40, dx))
            py = max(-(val - 40), min(val - 40, dy))
            x0 = 20 if px >= 0 else van - 20
            y0 = 20 if py >= 0 else val - 20
            if not pulsado:
                pon(x0, y0)
                time.sleep(0.05)
                boton(True)
                time.sleep(0.05)
            pasada(x0, y0, px, py)
            time.sleep(0.05)
            boton(False)
            time.sleep(0.4)             # (que no sea el «medio» de un toque y medio)
            pulsado = False
            dx -= px
            dy -= py

    def toque(x=None, y=None):
        pon(van // 2 if x is None else x, val // 2 if y is None else y)
        time.sleep(0.05)
        boton(True)
        time.sleep(0.08)
        boton(False)

    i = 0
    while i < len(a):
        o = a[i]
        if o == 'mueve':
            mueve(int(a[i + 1]), int(a[i + 2]))
            i += 3
        elif o == 'toque':
            toque()
            time.sleep(0.5)
            i += 1
        elif o == 'doble':
            toque()
            time.sleep(0.1)
            toque()
            time.sleep(0.5)
            i += 1
        elif o == 'medio':
            dx, dy = int(a[i + 1]), int(a[i + 2])
            x0 = 20 if dx >= 0 else van - 20
            y0 = 20 if dy >= 0 else val - 20
            toque(x0, y0)
            time.sleep(0.1)
            pon(x0, y0)
            boton(True)
            time.sleep(0.15)
            pasada(x0, y0, dx, dy)
            time.sleep(0.1)
            boton(False)
            time.sleep(0.5)
            i += 3
        elif o == 'esquina':
            # la flecha, arriba a la izquierda del todo (deprisa: se para en el borde)
            for _ in range(3):
                pon(van - 20, val - 20)
                time.sleep(0.05)
                boton(True)
                time.sleep(0.05)
                for k in range(1, 21):
                    pon(van - 20 - (van - 40) * k // 20, val - 20 - (val - 40) * k // 20)
                    time.sleep(0.02)
                boton(False)
                time.sleep(0.4)
            i += 1
        elif o == 'pausa':
            time.sleep(float(a[i + 1]))
            i += 2
        else:
            raise SystemExit('dedo_qmp.py: orden desconocida: ' + o)


if __name__ == '__main__':
    main()
