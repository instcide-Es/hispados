# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# mon.py SOCKET ORDEN...: manda órdenes al monitor de QEMU (una por argumento; «espera:N» espera N s)
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.settimeout(5); s.connect(sys.argv[1]); time.sleep(.3)
try: s.recv(65536)
except Exception: pass
for o in sys.argv[2:]:
    if o.startswith('espera:'): time.sleep(float(o[7:])); continue
    s.send((o + '\n').encode()); time.sleep(.3)
    try:
        s.settimeout(1); print(s.recv(65536).decode(errors='replace'))
    except Exception: pass
