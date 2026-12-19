# pruebas de rechazo del firmador de la Pi (19/12/2026); como root en el VPS
import os, re, sys, glob, hashlib, subprocess, threading
sys.path.insert(0, '/root/hispados-tareas/firma-pi')
import pide_firma as P
PUB = '/www/hispados/pentium'
antes_txt = open(PUB + '/CATALOGO.TXT', 'rb').read()
antes_fir = open(PUB + '/CATALOGO.FIR', 'rb').read()
dia = open('/root/.claude/jobs/3ad96a62/tmp/firma-pi/prueba2/sal/ESCDIA.HPQ', 'rb').read()

def hpq_cambia(datos, f):
    fin = datos.find(b'\r\nfin\r\n')
    cab = datos[:fin].split(b'\r\n')
    return b'\r\n'.join(f(cab)) + datos[fin:]

def extra_nucleo(cab):
    return cab + [b'archivo=\\HISPA\\NUCLEO.BIN 4 ' + hashlib.sha256(b'MALO').hexdigest().encode()]
dia_nucleo = hpq_cambia(dia, extra_nucleo) + b'MALO'
dia_vieja = hpq_cambia(dia, lambda c: [x.replace(b'version=28215', b'version=28100').replace(b'daily.cvd 28215', b'daily.cvd 28100') for x in c])
dia_desc = hpq_cambia(dia, lambda c: [x.replace(b'del d\xa1a', b'del dia (y algo mas)') if x.startswith(b'descripcion=') else x for x in c])
viejo = sorted(glob.glob('/www/backup/hispados-pentium-antes-08*/CATALOGO.TXT'))[0]
viejo_txt = open(viejo, 'rb').read(); viejo_fir = open(viejo[:-3] + 'FIR', 'rb').read()
ver = open('/www/hispados/versiones.txt', 'rb').read()

casos = [
  ('ESCDIA con un archivo de más (\\HISPA\\NUCLEO.BIN)', 'pentium-escudo', {'ANTES.TXT': antes_txt, 'ANTES.FIR': antes_fir, 'ESCDIA.HPQ': dia_nucleo}),
  ('ESCDIA con versión más vieja que la publicada', 'pentium-escudo', {'ANTES.TXT': antes_txt, 'ANTES.FIR': antes_fir, 'ESCDIA.HPQ': dia_vieja}),
  ('ESCDIA con otra descripción', 'pentium-escudo', {'ANTES.TXT': antes_txt, 'ANTES.FIR': antes_fir, 'ESCDIA.HPQ': dia_desc}),
  ('catálogo publicado retocado (firma mala)', 'pentium-escudo', {'ANTES.TXT': antes_txt.replace(b'escudo 0.2.4', b'escudo 0.2.9'), 'ANTES.FIR': antes_fir, 'ESCDIA.HPQ': dia}),
  ('catálogo publicado VIEJO bien firmado (%s)' % viejo.split('/')[3], 'pentium-escudo', {'ANTES.TXT': viejo_txt, 'ANTES.FIR': viejo_fir, 'ESCDIA.HPQ': dia}),
  ('un paquete que no es de Escudo (BASE.HPQ) en un pedido automático', 'pentium-escudo', {'ANTES.TXT': antes_txt, 'ANTES.FIR': antes_fir, 'BASE.HPQ': open(PUB + '/BASE.HPQ', 'rb').read()}),
  ('versiones.txt retocado (firma mala)', 'versiones-refirma', {'ANTES.TXT': ver.replace(b'hispados-0.9.37.paq', b'malo-0.9.37.paq')}),
  ('tipo de pedido desconocido', 'firma-lo-que-sea', {'ANTES.TXT': b'x'}),
]
mal = 0
def corre(i, nombre, tipo, arch, res):
    res[i] = P.pide(tipo, arch, espera=300)
res = {}
hilos = []
for i, (nombre, tipo, arch) in enumerate(casos):
    h = threading.Thread(target=corre, args=(i, nombre, tipo, arch, res)); h.start(); hilos.append(h)
    import time; time.sleep(1.1)
subprocess.run(['bash', '-c', "echo 'systemctl start hispa-firma.service' | /root/.claude/jobs/3ad96a62/tmp/pi5c.sh --sudo"])
for h in hilos: h.join()
print('\n==== RESULTADOS')
for i, (nombre, tipo, arch) in enumerate(casos):
    ident, info, sale = res[i]
    e = info.get('estado') if info else 'sin respuesta'
    bien = e == 'rechazado' and not sale
    mal += not bien
    print('%s  %-62s -> %s: %s' % ('BIEN' if bien else 'MAL ', nombre, e, (info or {}).get('motivo', '')[:150]))
sys.exit(1 if mal else 0)
