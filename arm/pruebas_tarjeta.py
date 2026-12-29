#!/usr/bin/env python3
# pruebas_tarjeta.py - el FAT de la tarjeta (fat.c) y el arranque con dos
# copias (copias.c) en el anfitrión, con ASan, contra herramientas que no son
# nuestras: las imágenes las hace mkfs.vfat, los archivos los pone y los saca
# mtools, y fsck.vfat dice si lo que ha escrito fat.c está bien.
#
#   python3 pruebas_tarjeta.py CARPETA     (CARPETA: donde está pruebas_tarjeta)
#
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
import hashlib
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile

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


def corre(*a, entrada=None, tiempo=60):
    return subprocess.run(list(a), input=entrada, capture_output=True, timeout=tiempo)


def haz_imagen(ruta, mib, fat, spc, tipo):
    """una tarjeta: MBR con una partición desde el sector 2048, y su FAT"""
    with open(ruta, "wb") as f:
        f.truncate(mib << 20)
    corre("sfdisk", "-q", ruta, entrada=("start=2048, type=%s\n" % tipo).encode())
    corre("mkfs.vfat", "-F", str(fat), "-s", str(spc), "--offset", "2048", "-n", "HISPA",
          ruta, str((mib << 10) - 1024))
    return ruta


def mt(img):
    return img + "@@1M"


def mtools(*a):
    env = dict(os.environ, MTOOLS_SKIP_CHECK="1", MTOOLS_NO_VFAT="0")
    return subprocess.run(list(a), capture_output=True, timeout=60, env=env)


def mpon(img, local, nombre):
    r = mtools("mcopy", "-o", "-i", mt(img), local, "::" + nombre)
    assert r.returncode == 0, r.stderr


def msaca(img, nombre, local):
    if os.path.exists(local):
        os.unlink(local)
    r = mtools("mcopy", "-n", "-i", mt(img), "::" + nombre, local)
    return r.returncode == 0 and os.path.exists(local)


def mnombres(img):
    """lo que dice mdir: {nombre 8.3: tamaño}"""
    r = mtools("mdir", "-a", "-i", mt(img), "::")
    salida = {}
    for l in r.stdout.decode("utf-8", "replace").splitlines():
        p = l.split()
        if len(p) >= 4 and p[2].isdigit() and not l.startswith(" "):
            nombre = p[0] + ("." + p[1] if p[1] != p[2] else "")
            salida[nombre.upper()] = int(p[2])
    return salida


def fsck(img, tmp):
    """fsck.vfat -n de la partición: (limpio, lo que dice)"""
    part = os.path.join(tmp, "part.img")
    with open(img, "rb") as f, open(part, "wb") as o:
        f.seek(2048 * 512)
        shutil.copyfileobj(f, o)
    r = corre("fsck.vfat", "-n", "-v", part)
    txt = (r.stdout + r.stderr).decode("utf-8", "replace")
    os.unlink(part)
    malo = r.returncode != 0 or "wrong" in txt or "Free cluster summary" in txt or "lost" in txt.lower()
    return not malo, txt


def fat1_estado(img, limpia=None):
    """(0.0.11) FAT[1] de cada FAT y el octeto de estado del BPB
    (BS_Reserved1: 0x25 en FAT16, 0x41 en FAT32), de FAT16 o FAT32. Con
    limpia=True pone el bit de «limpio» (ClnShutBitMask) en las FAT; con
    limpia=False lo quita (volumen sucio)"""
    with open(img, "r+b") as f:
        f.seek(2048 * 512)
        b = f.read(512)
        rsvd, nfats = struct.unpack_from("<H", b, 14)[0], b[16]
        f16 = struct.unpack_from("<H", b, 22)[0]
        fatsz = f16 or struct.unpack_from("<I", b, 36)[0]
        ancho, bit, o_est = (2, 0x8000, 0x25) if f16 else (4, 0x08000000, 0x41)
        vals = []
        for k in range(nfats):
            o = 2048 * 512 + (rsvd + k * fatsz) * 512 + ancho
            f.seek(o)
            v = int.from_bytes(f.read(ancho), "little")
            if limpia is not None:
                v = (v | bit) if limpia else (v & ~bit)
                f.seek(o)
                f.write(v.to_bytes(ancho, "little"))
            vals.append(v)
    return tuple(vals), b[o_est], bit


def es_sucio(img):
    vals, _, bit = fat1_estado(img)
    return not (vals[0] & bit)


def fsck_sin_sucio(img, tmp):
    """fsck.vfat de una COPIA con el bit de «sucio» de FAT[1] quitado (FAT16 o
    FAT32): lo demás tiene que estar limpio"""
    copia = os.path.join(tmp, "copia-sin-sucio.img")
    shutil.copyfile(img, copia)
    fat1_estado(copia, limpia=True)
    limpio, txt = fsck(copia, tmp)
    os.unlink(copia)
    return limpio, txt


def pt(prog, *a, tiempo=60):
    return corre(prog, *a, tiempo=tiempo)


def lista(prog, img):
    r = pt(prog, "lista", img)
    d = {}
    for l in r.stdout.decode("utf-8", "replace").splitlines()[1:]:
        p = l.split(" ", 2)
        if len(p) >= 2:
            d[p[0].upper()] = (int(p[1]), p[2] if len(p) > 2 else "")
    return r.returncode, d


def una_tarjeta(prog, tmp, nombre, mib, fat, spc, tipo):
    print("== FAT%d, %u MiB, %u sectores por grupo (%s) ==" % (fat, mib, spc, nombre))
    img = haz_imagen(os.path.join(tmp, nombre), mib, fat, spc, tipo)
    al = random.Random(fat * 1000 + spc)
    cfg = os.path.join(tmp, "config.txt")
    with open(cfg, "w") as f:
        f.write("# config.txt de prueba\nkernel=kernel8.img\narm_64bit=1\nenable_uart=1\n")
    mpon(img, cfg, "config.txt")
    grande = os.path.join(tmp, "grande.bin")
    with open(grande, "wb") as f:
        f.write(bytes(al.randrange(256) for _ in range(300000)))
    mpon(img, grande, "GRANDE.BIN")
    largo = os.path.join(tmp, "largo.txt")
    with open(largo, "w") as f:
        f.write("un archivo con nombre largo\n")
    mpon(img, largo, "Un nombre largo de verdad.txt")
    for i in range(40):  # la raíz de más de un sector (y de un grupo, si son de 512)
        mpon(img, cfg, "R%02d.TXT" % i)

    fat1_antes = fat1_estado(img)
    rc, d = lista(prog, img)
    m = mnombres(img)
    mira(rc == 0 and all(k in d and d[k][0] == v for k, v in m.items() if "~" not in k) and len(d) == len(m),
         "la raíz: lo mismo que mdir (%d archivos)" % len(d))
    mira(any(v[1] == "Un nombre largo de verdad.txt" for v in d.values()), "el nombre largo se lee (UTF-8)")
    sal = os.path.join(tmp, "sale.bin")
    r = pt(prog, "lee", img, "GRANDE.BIN", sal)
    mira(r.returncode == 0 and open(sal, "rb").read() == open(grande, "rb").read(), "lee GRANDE.BIN (300000 octetos) igual que mtools")
    r = pt(prog, "lee", img, "un NOMBRE largo de verdad.TXT", sal)
    mira(r.returncode == 0 and open(sal, "rb").read() == open(largo, "rb").read(), "lo busca por el nombre largo (sin mayúsculas)")

    # escribir uno nuevo
    nuevo = os.path.join(tmp, "nuevo.bin")
    with open(nuevo, "wb") as f:
        f.write(bytes(al.randrange(256) for _ in range(123457)))
    r = pt(prog, "escribe", img, "NUEVO.BIN", nuevo)
    ok = r.returncode == 0 and msaca(img, "NUEVO.BIN", sal) and open(sal, "rb").read() == open(nuevo, "rb").read()
    mira(ok, "escribe NUEVO.BIN (123457 octetos): mtools lo lee igual")
    limpio, txt = fsck(img, tmp)
    mira(limpio, "fsck.vfat: limpio tras escribir (las dos FAT y FSInfo al día)")
    if not limpio:
        print(txt[-800:])
    ahora = fat1_estado(img)
    mira(ahora == fat1_antes and not es_sucio(img),
         "tras escribir bien: FAT[1] de las dos FAT (%s) y el octeto de estado del BPB (0x%02x), como estaban (volumen limpio)" %
         ("/".join("0x%x" % v for v in ahora[0]), ahora[1]))
    r = pt(prog, "escribe", img, "NUEVO.BIN", nuevo)
    mira(r.returncode != 0 and b"existe" in r.stdout.lower() + r.stdout, "escribir uno que ya está, sin «sustituye»: se niega")
    # sustituir, más grande y más pequeño
    for tam in (700001, 999, 0):
        with open(nuevo, "wb") as f:
            f.write(bytes(al.randrange(256) for _ in range(tam)))
        r = pt(prog, "escribe", img, "config.txt", nuevo, "sustituye")
        ok = r.returncode == 0 and msaca(img, "config.txt", sal) and open(sal, "rb").read() == open(nuevo, "rb").read()
        limpio, txt = fsck(img, tmp)
        mira(ok and limpio, "sustituye config.txt por %d octetos: mtools lo lee igual y fsck limpio" % tam)
        if not limpio:
            print(txt[-800:])
    r = pt(prog, "borra", img, "GRANDE.BIN")
    limpio, txt = fsck(img, tmp)
    mira(r.returncode == 0 and "GRANDE.BIN" not in mnombres(img) and limpio and fat1_estado(img) == fat1_antes,
         "borra GRANDE.BIN: ya no está, fsck limpio y FAT[1] como estaba")
    for malo in ("con espacio.txt", "DEMASIADOLARGO.TXT", "a*b.txt", "x.txtt", "", ".txt", "a/b.txt"):
        r = pt(prog, "escribe", img, malo, cfg)
        mira(r.returncode != 0, "nombre que no se escribe: «%s»" % malo)
    # hasta llenarla
    if mib <= 64:
        enorme = os.path.join(tmp, "enorme.bin")
        with open(enorme, "wb") as f:
            f.truncate(min(mib << 20, 900000))
        n = 0
        while n < 200:
            r = pt(prog, "escribe", img, "LLENA%03d.BIN" % n, enorme)
            if r.returncode != 0:
                break
            n += 1
        # (0.0.11) la operación fallida deja el volumen SUCIO (no lo limpia
        # por error); fsck lo dice, y quitado ese bit, lo demás está limpio
        sucio_ = es_sucio(img)
        limpio, txt = fsck_sin_sucio(img, tmp)
        mira(r.returncode != 0 and (b"lleno" in r.stdout.lower() or b"sitio" in r.stdout.lower()) and limpio and sucio_,
             "hasta llenarla (%d archivos): «llena», el volumen queda SUCIO (la operación fallida no lo limpia) y fsck, "
             "sin ese bit, limpio (sin grupos perdidos)" % n)
        if not limpio:
            print(txt[-800:])
        _, txt = fsck(img, tmp)
        mira("Dirty bit" in txt, "y fsck.vfat ve el bit de «sucio» de FAT[1] («Dirty bit is set»)")
    return img


def hostiles(prog, tmp, base, nombre):
    """imágenes estropeadas a propósito: no puede romperse (ASan), ni colgarse"""
    print("== Discos hostiles (%s) ==" % nombre)
    datos = bytearray(open(base, "rb").read())
    bpb = 2048 * 512
    spf = struct.unpack_from("<H", datos, bpb + 22)[0] or struct.unpack_from("<I", datos, bpb + 36)[0]
    res = struct.unpack_from("<H", datos, bpb + 14)[0]
    fat0 = bpb + res * 512
    zonas = [(0, 512), (bpb, 512), (bpb + 512, 512), (fat0, 4096)]
    nfat = datos[bpb + 16]
    raiz = fat0 + nfat * spf * 512
    zonas.append((raiz, 8192))
    caidas = []
    img = os.path.join(tmp, "hostil.img")

    def prueba(d, q):
        with open(img, "wb") as f:
            f.write(d)
        try:
            r = pt(prog, "hostil", img, tiempo=30)
            if r.returncode != 0:
                caidas.append("%s: código %d %s" % (q, r.returncode, r.stderr.decode("utf-8", "replace")[-300:]))
        except subprocess.TimeoutExpired:
            caidas.append(q + ": SE CUELGA")

    al = random.Random(4242)
    n = 0
    for i in range(160):
        d = bytearray(datos)
        ini, tam = zonas[i % len(zonas)]
        for _ in range(al.choice((1, 3, 20))):
            d[ini + al.randrange(tam)] = al.randrange(256)
        prueba(d, "azar %d" % i)
        n += 1
    # a mano: lo que un disco mal hecho o malicioso puede decir
    casos = []
    d = bytearray(datos); d[bpb + 13] = 0; casos.append((d, "sectores por grupo 0"))
    d = bytearray(datos); d[bpb + 13] = 3; casos.append((d, "sectores por grupo 3 (no potencia de 2)"))
    d = bytearray(datos); struct.pack_into("<H", d, bpb + 11, 4096); casos.append((d, "sectores de 4096"))
    d = bytearray(datos); struct.pack_into("<I", d, 446 + 12, 0x7FFFFFFF); casos.append((d, "partición más grande que el disco"))
    d = bytearray(datos); struct.pack_into("<I", d, 446 + 8, 0xFFFFFF00); casos.append((d, "partición fuera del disco"))
    d = bytearray(datos); d[bpb + 16] = 0; casos.append((d, "cero FAT"))
    d = bytearray(datos); d[bpb + 16] = 200; casos.append((d, "200 FAT"))
    d = bytearray(datos); d[510] = 0; casos.append((d, "MBR sin firma"))
    d = bytearray(datos); d[446 + 4] = 0x83; casos.append((d, "partición de Linux"))
    # en la FAT: un ciclo, un grupo fuera, todo «libre», todo «ocupado»
    ancho = 4 if datos[446 + 4] in (0x0B, 0x0C) else 2
    for g, v, q in ((3, 3, "un grupo que apunta a sí mismo (ciclo)"), (3, 0x0FFFFFF0 if ancho == 4 else 0xFFF0, "un grupo que apunta fuera"),
                    (4, 3, "un ciclo de dos")):
        d = bytearray(datos)
        for k in range(3, 400):
            if ancho == 4:
                struct.pack_into("<I", d, fat0 + 4 * k, k + 1)
            else:
                struct.pack_into("<H", d, fat0 + 2 * k, k + 1)
        if ancho == 4:
            struct.pack_into("<I", d, fat0 + 4 * g, v)
        else:
            struct.pack_into("<H", d, fat0 + 2 * g, v)
        casos.append((d, "FAT: " + q))
    d = bytearray(datos)
    d[fat0:fat0 + spf * 512] = b"\xff" * (spf * 512)
    casos.append((d, "FAT toda ocupada"))
    # entradas de la raíz con tamaños y grupos absurdos
    for off in range(0, 8192, 32):
        if datos[raiz + off] not in (0, 0xE5) and datos[raiz + off + 11] != 0x0F:
            d = bytearray(datos); struct.pack_into("<I", d, raiz + off + 28, 0xFFFFFFFF); casos.append((d, "tamaño 4 GiB"))
            d = bytearray(datos); struct.pack_into("<H", d, raiz + off + 26, 0xFFFF); struct.pack_into("<H", d, raiz + off + 20, 0x0FFF)
            casos.append((d, "primer grupo fuera del disco"))
            d = bytearray(datos); struct.pack_into("<H", d, raiz + off + 26, 1); struct.pack_into("<H", d, raiz + off + 20, 0)
            casos.append((d, "primer grupo 1"))
            break
    d = bytearray(datos)
    for off in range(0, 8192, 32):  # nombres largos rotos: todo LFN con sumas al azar
        d[raiz + off + 11] = 0x0F
        d[raiz + off] = 0x40 | al.randrange(1, 21)
    casos.append((d, "la raíz entera de nombres largos rotos"))
    for d, q in casos:
        prueba(d, q)
        n += 1
    for c in caidas[:6]:
        print("      " + c)
    mira(not caidas, "%d discos estropeados (al azar y a mano): ni se rompe, ni se cuelga, ni lee fuera" % n)

    # FAT32 con menos grupos de los que pide la especificación de Microsoft
    # (mkfs.vfat -F 32 -s 8 en 128 MiB): se niega con su motivo, sin romperse
    raro = haz_imagen(os.path.join(tmp, "raro.img"), 128, 32, 8, "c")
    r = pt(prog, "lista", raro)
    mira(r.returncode != 0 and b"NO MONTA" in r.stdout, "FAT32 de menos de 65525 grupos (fuera de la especificación): se niega y lo dice")
    os.unlink(raro)


# ---- W-1: una tarjeta que ha tocado Windows ----
# Lo que deja Windows al meter la tarjeta: la carpeta «System Volume
# Information» (oculta y de sistema, con nombre largo, «.» y «..», y archivos
# dentro), el volumen marcado como «sucio» (FAT[1] sin ClnShutBit ni
# HrdErrBit; y el bit 0 de BS_Reserved1, 0x41, que pone Linux) y FSInfo
# desfasado. La carpeta y sus archivos los hace mtools (no la idea de FAT de
# fat.c); sobre eso, el ciclo entero de las dos copias con pruebas_tarjeta
# «paso», mirando entre paso y paso con mtools y fsck.vfat.
SVI = "System Volume Information"


def geometria(img):
    with open(img, "rb") as f:
        f.seek(2048 * 512)
        b = f.read(512)
    rsvd, fatsz, fsi = struct.unpack_from("<H", b, 14)[0], struct.unpack_from("<I", b, 36)[0], struct.unpack_from("<H", b, 48)[0]
    return 2048 * 512, rsvd, fatsz, fsi


def sucio(img, poner=None):
    """(FAT[1] de las dos FAT, octeto 0x41 del sector de arranque); con
    poner=True los marca como Windows (sucio), con False los limpia"""
    base, rsvd, fatsz, _ = geometria(img)
    with open(img, "r+b") as f:
        vals = []
        for k in range(2):
            o = base + (rsvd + k * fatsz) * 512 + 4
            f.seek(o)
            v = struct.unpack("<I", f.read(4))[0]
            if poner is not None:
                v = (v & ~0x0C000000) if poner else (v | 0x0C000000)
                f.seek(o)
                f.write(struct.pack("<I", v))
            vals.append(v)
        f.seek(base + 0x41)
        r1 = f.read(1)[0]
        if poner is not None:
            r1 = (r1 | 1) if poner else (r1 & ~1)
            f.seek(base + 0x41)
            f.write(bytes([r1]))
    return tuple(vals), r1


def fsinfo(img, libres=None, proximo=None):
    base, _, _, fsi = geometria(img)
    with open(img, "r+b") as f:
        f.seek(base + fsi * 512 + 488)
        l, p = struct.unpack("<II", f.read(8))
        if libres is not None:
            f.seek(base + fsi * 512 + 488)
            f.write(struct.pack("<II", libres, proximo))
    return l, p


def svi_foto(img, tmp):
    """lo de la carpeta de Windows: sus grupos (mshowfat), su lista (mdir -a)
    y el contenido de cada archivo"""
    foto = {}
    r = mtools("mshowfat", "-i", mt(img), "::" + SVI)
    foto["(carpeta) grupos"] = r.stdout.decode("utf-8", "replace").strip() if r.returncode == 0 else "?"
    r = mtools("mdir", "-a", "-i", mt(img), "::" + SVI)
    foto["(carpeta) lista"] = "\n".join(l for l in r.stdout.decode("utf-8", "replace").splitlines()
                                        if "free" not in l.lower() and "bytes" not in l.lower())
    r = mtools("mdir", "-b", "-a", "-i", mt(img), "::" + SVI)
    for ruta in sorted(l.strip() for l in r.stdout.decode("utf-8", "replace").splitlines() if l.strip()):
        if ruta.endswith("/.") or ruta.endswith("/.."):
            continue
        nombre = ruta.split("/")[-1]
        g = mtools("mshowfat", "-i", mt(img), ruta)
        loc = os.path.join(tmp, "svi.bin")
        if not msaca(img, ruta.lstrip(":").lstrip("/"), loc):
            foto[nombre] = "no se lee"
            continue
        with open(loc, "rb") as fh:
            foto[nombre] = (g.stdout.decode("utf-8", "replace").strip(), hashlib.sha256(fh.read()).hexdigest())
    return foto


def fsck_limpiando_sucio(img, tmp):
    """fsck.vfat de una COPIA con el bit de sucio quitado (ese bit lo dejó
    Windows y fsck lo dice siempre): (limpio, usados, total, lo que dice)"""
    copia = os.path.join(tmp, "copia-fsck.img")
    shutil.copyfile(img, copia)
    sucio(copia, poner=False)
    limpio, txt = fsck(copia, tmp)
    os.unlink(copia)
    m = re.search(r"(\d+)/(\d+) clusters", txt)
    return limpio, int(m.group(1)) if m else -1, int(m.group(2)) if m else -1, txt


def windows(prog, tmp, variante):
    print("== W-1: una tarjeta que ha tocado Windows (FSInfo %s) ==" % variante)
    img = haz_imagen(os.path.join(tmp, "w32.img"), 64, 32, 1, "c")
    rnd = random.Random("windows" + variante)
    for f_, n_ in (("kernel8.img", 24576), ("config.txt", 300), ("cmdline.txt", 80), ("start.elf", 200000)):
        ruta_ = os.path.join(tmp, f_)
        with open(ruta_, "wb") as fh:
            fh.write(bytes(rnd.getrandbits(8) for _ in range(n_)))
        mpon(img, ruta_, f_)
    r = pt(prog, "prepara", img)
    mira(r.returncode == 0, "W-1: la tarjeta con las dos copias (la A, serie 8)")
    # lo que deja Windows, con mtools
    r1 = mtools("mmd", "-i", mt(img), "::" + SVI)
    guid = os.path.join(tmp, "IndexerVolumeGuid")
    with open(guid, "wb") as fh:
        fh.write(("{%s}" % "-".join("%08X" % rnd.getrandbits(32) for _ in range(4))).encode("utf-16-le"))
    wps = os.path.join(tmp, "WPSettings.dat")
    with open(wps, "wb") as fh:
        fh.write(bytes(rnd.getrandbits(8) for _ in range(12)))
    mpon(img, guid, SVI + "/IndexerVolumeGuid")
    mpon(img, wps, SVI + "/WPSettings.dat")
    for i in range(40):		# la carpeta, de varios grupos; y archivos de varios grupos
        ruta_ = os.path.join(tmp, "x.dat")
        with open(ruta_, "wb") as fh:
            fh.write(bytes(rnd.getrandbits(8) for _ in range(rnd.randint(100, 3000))))
        mpon(img, ruta_, SVI + "/Datos de índice %02d.dat" % i)
    r2 = mtools("mattrib", "+h", "+s", "-i", mt(img), "::" + SVI)
    antes = svi_foto(img, tmp)
    _, usados0, total, _ = fsck_limpiando_sucio(img, tmp)
    mira(r1.returncode == 0 and r2.returncode == 0 and len(antes) == 44 and "?" not in antes["(carpeta) grupos"],
         "W-1: mtools hace la carpeta «%s» (oculta y de sistema) con 42 archivos dentro" % SVI)
    primer = re.search(r"<(\d+)", antes["(carpeta) grupos"])
    primer = int(primer.group(1)) if primer else 3
    sucio0 = sucio(img, poner=True)
    if variante == "desfasado":
        fsinfo(img, 12345, primer)	# libres que no son y el «siguiente libre» EN la carpeta
    else:
        fsinfo(img, 0xFFFFFFFF, 0xFFFFFFFF)
    r = pt(prog, "lista", img)
    sale = r.stdout.decode("utf-8", "replace")
    mira(r.returncode == 0 and "SYSTEM~1 0 System Volume Information" in sale,
         "W-1: Hispa la ve: «SYSTEM~1 0 System Volume Information»")
    usados = usados0
    pasos = (("guarda", "9", "guarda: BIEN ranura B"), ("arranca", None, "arranca: BIEN ranura B modo 2 serie 9"),
             ("confirma", "B", "confirma: BIEN ranura B"),
             ("guarda", "10", "guarda: BIEN ranura A"), ("arranca", None, "arranca: BIEN ranura A modo 2 serie 10"),
             ("adopta", "A", "adopta: BIEN ranura A"), ("borra", "NUCLEO_B.PAQ", None))
    for que, arg, espera in pasos:
        r = pt(prog, "borra", img, arg) if que == "borra" else pt(prog, "paso", img, que, *([arg] if arg else []))
        sale = r.stdout.decode("utf-8", "replace").strip()
        hecho = ("%s %s" % (que, arg or "")).strip()
        mira(r.returncode == 0 and (espera is None or sale.startswith(espera)), "W-1 %s: %s" % (hecho, sale or "hecho"))
        despues = svi_foto(img, tmp)
        mira(despues == antes, "W-1 %s: la carpeta de Windows y sus 42 archivos, intactos (mismos grupos y contenido)" % hecho)
        limpio, u, t, txt = fsck_limpiando_sucio(img, tmp)
        l_fsi, p_fsi = fsinfo(img)
        mira(limpio and t - u == l_fsi,
             "W-1 %s: fsck.vfat limpio; FSInfo dice %d libres y fsck cuenta %d" % (hecho, l_fsi, t - u))
        if not limpio:
            print(txt[-800:])
        usados = u
    mira(sucio(img) == sucio0, "W-1: el bit de «sucio» que dejó Windows queda como estaba (ya venía sucio: Hispa no lo quita; y el octeto del BPB no lo toca)")
    print("      grupos usados: %d al empezar, %d al acabar (la A es ahora la serie 10; la B, borrada)" % (usados0, usados))
    os.unlink(img)


def sucio_cortes(prog, tmp, nombre, mib, fat, spc, tipo):
    """(0.0.11) el bit de «sucio» con imágenes de mkfs.vfat y el corte de luz
    en varias escrituras de «sustituir»; fsck.vfat lo mira"""
    print("== Bit de «sucio» y cortes de luz (FAT%d, mkfs.vfat y fsck.vfat) ==" % fat)
    img = haz_imagen(os.path.join(tmp, nombre), mib, fat, spc, tipo)
    al = random.Random("sucio%d" % fat)
    viejo = os.path.join(tmp, "viejo.bin")
    with open(viejo, "wb") as f:
        f.write(bytes(al.randrange(256) for _ in range(40000)))
    mpon(img, viejo, "VIEJO.BIN")
    nuevo = os.path.join(tmp, "nuevo.bin")
    with open(nuevo, "wb") as f:
        f.write(bytes(al.randrange(256) for _ in range(70000)))
    antes = fat1_estado(img)
    copia = os.path.join(tmp, "corte.img")
    shutil.copyfile(img, copia)
    r = pt(prog, "corta", copia, "VIEJO.BIN", nuevo, "0")
    m = re.match(r"escrituras (\d+) bien volumen limpio", r.stdout.decode())
    total = int(m.group(1)) if m else 0
    sal = os.path.join(tmp, "sale.bin")
    limpio, txt = fsck(copia, tmp)
    ok = total > 0 and msaca(copia, "VIEJO.BIN", sal) and open(sal, "rb").read() == open(nuevo, "rb").read()
    mira(ok and limpio and fat1_estado(copia) == antes and not es_sucio(copia),
         "FAT%d: sustituir sin corte (%d escrituras): bien, fsck limpio, FAT[1] y el octeto de estado del BPB como estaban" %
         (fat, total))
    if not total:
        return
    with open(img, "rb") as f:
        original = f.read()
    malos = []
    puntos = sorted(set([1, 2, 3, total // 4, total // 2, total - 2, total - 1, total]))
    for c in puntos:
        shutil.copyfile(img, copia)
        r = pt(prog, "corta", copia, "VIEJO.BIN", nuevo, str(c))
        sale = r.stdout.decode().strip()
        _, txt = fsck(copia, tmp)
        if c == 1:
            with open(copia, "rb") as f:
                bien = f.read() == original
        else:
            # sucio, y fsck lo ve (lo demás tras un corte, en las pruebas de
            # las copias: grupos perdidos como mucho)
            bien = es_sucio(copia) and "Dirty bit" in txt and sale.endswith("volumen sucio")
        if not bien:
            malos.append((c, sale, txt[-300:]))
    mira(not malos, "FAT%d: corte de luz en las escrituras %s de %d: si llegó la primera, el volumen queda SUCIO, "
         "fsck.vfat lo ve («Dirty bit is set») y fat_volumen_sucio (lo que dice «tarjeta», D-1) también; si se corta en la "
         "primera, la tarjeta no ha cambiado" %
         (fat, ", ".join(map(str, puntos)), total))
    for x in malos[:3]:
        print("      %r" % (x,))
    # y si ya venía sucio, sustituir bien no lo limpia
    shutil.copyfile(img, copia)
    fat1_estado(copia, limpia=False)
    sucio_antes = fat1_estado(copia)
    r = pt(prog, "corta", copia, "VIEJO.BIN", nuevo, "0")
    limpio, _ = fsck_sin_sucio(copia, tmp)
    mira(r.stdout.decode().startswith("escrituras") and "bien" in r.stdout.decode() and fat1_estado(copia) == sucio_antes and limpio,
         "FAT%d: el volumen ya venía sucio: sustituir va bien y lo deja SUCIO (no limpia lo que no ensució)" % fat)
    os.unlink(copia)
    os.unlink(img)


def main():
    carpeta = sys.argv[1] if len(sys.argv) > 1 else "construido"
    prog = os.path.abspath(os.path.join(carpeta, "pruebas_tarjeta"))
    for h in ("mkfs.vfat", "mcopy", "mdir", "fsck.vfat", "sfdisk"):
        if not shutil.which(h):
            print("Falta %s: estas pruebas necesitan dosfstools, mtools y fdisk." % h)
            sys.exit(1)
    r = pt(prog, "puras")
    sys.stdout.write(r.stdout.decode())
    global BIEN, MAL
    for l in r.stdout.decode().splitlines():
        if l.startswith("  bien:"):
            BIEN += 1
        elif l.startswith("  MAL:"):
            MAL += 1
    with tempfile.TemporaryDirectory(prefix="hispa-tarjeta-") as tmp:
        f32 = una_tarjeta(prog, tmp, "f32.img", 64, 32, 1, "c")
        una_tarjeta(prog, tmp, "f32g.img", 256, 32, 4, "c")
        f16 = una_tarjeta(prog, tmp, "f16.img", 32, 16, 4, "6")
        hostiles(prog, tmp, haz_imagen(os.path.join(tmp, "h32.img"), 64, 32, 1, "c"), "FAT32")
        hostiles(prog, tmp, haz_imagen(os.path.join(tmp, "h16.img"), 32, 16, 4, "6"), "FAT16")
        for nombre, mib, fat, spc, tipo in (("c32.img", 64, 32, 1, "c"), ("c16.img", 32, 16, 4, "6")):
            img = haz_imagen(os.path.join(tmp, nombre), mib, fat, spc, tipo)
            # (c) lo que Hispa no escribe nunca (pruebas_tarjeta.c lo compara
            # octeto a octeto tras cada caso de corte)
            rnd = random.Random(nombre)
            for f_, n_ in (("kernel8.img", 24576), ("config.txt", 300), ("cmdline.txt", 80), ("start.elf", 200000),
                           ("fixup.dat", 7000), ("bootcode.bin", 52000), ("bcm2710-rpi-3-b.dtb", 30000),
                           ("bcm2710-rpi-3-b-plus.dtb", 31000)):
                ruta_ = os.path.join(tmp, f_)
                with open(ruta_, "wb") as fh:
                    fh.write(bytes(rnd.getrandbits(8) for _ in range(n_)))
                mpon(img, ruta_, f_)
            r = pt(prog, "prepara", img)
            limpio, txt = fsck(img, tmp)
            mira(r.returncode == 0 and limpio, "FAT%d: prepara las dos copias (NUCLEO_A.PAQ, ARRANQUE.EST) y fsck limpio" % fat)
            r = pt(prog, "copias", img, tiempo=1800)	# (con ASan, en un PC lento pasa de 9 min)
            for l in r.stdout.decode().splitlines():
                if l.startswith("  bien:"):
                    BIEN += 1
                    print(l)
                elif l.startswith("  MAL:"):
                    MAL += 1
                    print(l)
                elif l.startswith("      ") and "eslabón:" not in l:
                    print(l)
            if r.returncode != 0 and "MAL" not in r.stdout.decode():
                MAL += 1
                print("  MAL:  las pruebas de las copias acaban mal: " + r.stderr.decode()[-500:])
        sucio_cortes(prog, tmp, "s32.img", 64, 32, 1, "c")
        sucio_cortes(prog, tmp, "s16.img", 32, 16, 4, "6")
        windows(prog, tmp, "desfasado")
        windows(prog, tmp, "0xFFFFFFFF")
    print("Pruebas de la tarjeta: %d bien, %d mal" % (BIEN, MAL))
    sys.exit(1 if MAL else 0)


if __name__ == "__main__":
    main()
