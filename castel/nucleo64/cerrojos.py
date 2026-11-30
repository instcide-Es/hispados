#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/cerrojos.py MAPA CARPETA - [0.13.2] con el mapa de NASM del núcleo
# (hispa64.map) y las fuentes (.cas): los cerrojos y las palabras atómicas de
# módulo (lo que se toca con «xchg» o con «lock»: toma, intenta, suma_atómica,
# cambia_si, pon_atómico; los Mutex, Suceso, Semáforo y Espera) que no están
# alineados a 8 o que quedan PARTIDOS entre dos líneas de caché (64 octetos):
# un «xchg» partido es correcto pero bloquea el bus entero, y en una máquina
# virtual puede costar una salida al anfitrión cada vez. Castel alinea a 8 lo
# de 8 octetos o más en «modelo hispa64»: tiene que decir 0 y 0 (pruebas.sh).
import re,sys,glob,os
mapa, src = sys.argv[1], sys.argv[2]
syms=[]
for ln in open(mapa,encoding='utf-8',errors='replace'):
    m=re.match(r'^([0-9A-F]{16})\s+([0-9A-F]{16})\s+(\S+)$',ln.strip())
    if m: syms.append((int(m.group(1),16),m.group(3)))
syms.sort()
addr={n:a for a,n in syms}
# tipos de las variables de módulo
tipos={}
atom=set()
pat=re.compile(r'(toma|toma_sin|toma_atento|intenta|suma_atómica|cambia_si|pon_atómico)\(dirección\(([\wáéíóúñü_]+)(\[[^\]]*\])?\)')
for f in glob.glob(src+'/*.cas'):
    mod=None; prof=0
    for ln in open(f,encoding='utf-8'):
        s=ln.split(';')[0]
        m=re.match(r'^\s*módulo\s+(\S+)',s)
        if m: mod=m.group(1)
        m=re.match(r'^    (?:público\s+)?variable\s+([\wáéíóúñü_, ]+):\s*(.+?)\s*$',s)
        if m and mod:
            for n in m.group(1).split(','):
                tipos[(mod,n.strip())]=m.group(2)
        for m in pat.finditer(s):
            if mod: atom.add((mod,m.group(2)))
ESTR=('Mutex','Suceso','Semáforo','Espera')
res=[]
for (mod,n),t in tipos.items():
    g='G_%s__%s'%(mod,n)
    if g not in addr: g='G_'+n
    if g not in addr: continue
    a=addr[g]
    palabras=[]
    t0=t.split(' alineado')[0].split('=')[0].strip()
    es_atom=(mod,n) in atom or 'cerrojo' in n
    m=re.match(r'arreglo \[(\w+)\] de (\S+)',t0)
    if t0 in ESTR: palabras=[(a,'cerrojo de '+t0)]
    elif m and m.group(2) in ESTR: palabras=[(a,'[0] cerrojo de '+m.group(2))]
    elif m and m.group(2)=='nat64' and es_atom:
        try: k=int(m.group(1))
        except: k=64
        palabras=[(a+8*i,'[%d]'%i) for i in range(k)]
    elif t0=='nat64' and es_atom: palabras=[(a,'')]
    for p,q in palabras:
        res.append((p,g,q,t0))
tot=len(res); part=[r for r in res if r[0]%64>56]; desal=[r for r in res if r[0]%8]
print('palabras atómicas/cerrojos de módulo:',tot,'; sin alinear a 8:',len(desal),'; PARTIDAS entre dos líneas de caché:',len(part))
for p,g,q,t in sorted(part): print('  PARTIDA %016X (mod 64 = %2d, mod 4096 = %4d) %s %s  [%s]'%(p,p%64,p%4096,g,q,t))
pg=[r for r in res if r[0]%4096>4088]
for p,g,q,t in pg: print('  ENTRE DOS PÁGINAS %016X %s %s'%(p,g,q))
if len(sys.argv)>3:
    for w in sys.argv[3:]:
        for a,n in syms:
            if w in n: print('  %016X mod64=%2d mod8=%d %s'%(a,a%64,a%8,n))
