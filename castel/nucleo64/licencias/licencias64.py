#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/licencias/licencias64.py - Hispa-64 [licencias] (docs/64/HISPA-64.md,
# «Las licencias de lo que va en la imagen»): la carpeta LICENCIAS que
# imagen.sh pone en la partición EFI del disco y en la raíz del CD (no en la
# unidad en memoria: no gasta memoria; GRUB no la lee).
#
#   licencias64.py SALIDA PROG [GRUBMODS]
#     SALIDA     la carpeta que se hace (se vacía antes), p. ej. S/LICENCIAS
#     PROG       la carpeta de los programas de la unidad (S/prog): mira si va
#                el Navegador (WebContent) para las crates de Rust de dentro
#     GRUBMODS   la carpeta de grubmods.py (con relocator.mod arreglado); si no
#                se da o no está, se dice que relocator.mod va sin cambiar
#   licencias64.py --grub          solo la versión de GRUB de este equipo (una
#                                  línea por paquete) y si es la fijada
#
# Lo que deja:
#   LEEME.TXT                el índice y la oferta de las fuentes
#   HISPA/GPL-2.0.TXT        la licencia de Hispa (LICENSE del repositorio)
#   GRUB/GRUB.TXT            qué GRUB es (los paquetes de Ubuntu del equipo que
#                            hace la imagen, con su versión exacta), qué se le
#                            cambia y dónde están sus fuentes
#   GRUB/GPL-3.0.TXT         la licencia de GRUB
#   GRUB/RELOCATOR-CAMBIO.TXT  el cambio de relocator.mod (grubmods.py --explica)
#   GRUB/COPYRIGHT-DEBIAN.TXT  los autores y licencias de GRUB según el paquete
#                            (si el equipo lo tiene: /usr/share/doc/grub-common)
#   TERCEROS/NOMBRE/...      de cada carpeta de terceros/ que puede ir en
#                            Hispa-64: su LEEME.txt y sus licencias
#   TERCEROS/rust-crates/... (con el Navegador) las licencias de las crates de
#                            Rust que van dentro de los programas
#   PAQUETES/NOMBRE/...      [Hispa-Servidor] de cada .H64P de la unidad, sus
#                            licencias y FUENTES.TXT; PAQUETES/LEEME.TXT, la
#                            lista de lo de otros (paquetes/terceros.py texto)
#
# GRUB no va fijado (es el del sistema del equipo que hace la imagen); lo que
# se apunta es su versión exacta. licencias/grub.fijo dice la que se espera:
# si no es esa, se avisa; con GRUB_FIJO=1, no se hace (código 1).
import os
import re
import shutil
import subprocess
import sys
import tarfile
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
N64 = os.path.dirname(AQUI)
R = os.path.dirname(os.path.dirname(N64))
# (LICENCIAS_TERCEROS=CARPETA: otra carpeta de terceros, solo para las pruebas)
TERCEROS = os.environ.get("LICENCIAS_TERCEROS") or os.path.join(R, "terceros")
REPO_PUBLICO = "https://github.com/instcide-Es/hispados"
FUENTES_HISPADOS = "https://hispados.es/fuentes/"
# de terceros/, lo que no va nunca en Hispa-64 (es de Hispa-Pentium/486)
FUERA = {"nanosvg", "netsurf", "quickjs"}
LIC = re.compile(r"^(LICEN[CS]E.*|COPYING.*|COPYRIGHT.*|OFL.*|LGPL.*|MPL.*|NOTICE.*|AUTHORS|LEEME\.txt|README-SDL\.txt)$", re.I)
# las que llevan la licencia al final del propio archivo (dicho en su LEEME)
AL_FINAL = {"dr_flac": ("dr_flac.h", "This software is available"),
            "stb_vorbis": ("stb_vorbis.c", "This software is available"),
            "lua": ("src/lua.h", "Copyright (C) 1994")}
# las que no traen archivo de licencia aparte y la dicen en su LEEME.txt (o en
# el propio código: AL_FINAL). Una carpeta nueva de terceros/ sin archivo de
# licencia que no esté aquí PARA la construcción: nada de otros entra callado.
EN_EL_LEEME = {"pl_mpeg": "MIT, el texto en su LEEME.txt", "sqlite": "dominio público (su LEEME.txt)"}
# lo que cuenta como LICENCIA de verdad (LEEME.txt, AUTHORS y README-SDL.txt se
# copian pero no bastan solos)
LIC_DE_VERDAD = re.compile(r"^(LICEN[CS]E.*|UNLICENSE.*|COPYING.*|COPYRIGHT.*|OFL.*|LGPL.*|MPL.*|NOTICE.*)$", re.I)
# además de lo de arriba, estos archivos de dentro de una carpeta
EXTRA = {"freetype": ["docs/FTL.TXT", "docs/GPLv2.TXT"]}
GRUB_PAQUETES = ("grub-efi-amd64-bin", "grub-pc-bin", "grub-common")


def crlf(t):
    return t.replace("\r\n", "\n").replace("\n", "\r\n")


def escribe(ruta, texto):
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    with open(ruta, "w", encoding="utf-8", newline="") as f:
        f.write(crlf(texto))


def grub_version():
    """[(paquete, paquete de fuentes, versión)] de este equipo (dpkg-query); la
    versión «?» si no se sabe."""
    res = []
    for p in GRUB_PAQUETES:
        try:
            o = subprocess.run(["dpkg-query", "-W", "-f=${source:Package} ${source:Version}", p],
                               capture_output=True, text=True, timeout=30)
            src, ver = (o.stdout.split() + ["?", "?"])[:2] if o.returncode == 0 else ("?", "?")
        except (OSError, subprocess.SubprocessError):
            src, ver = "?", "?"
        res.append((p, src, ver))
    return res


def grub_fijo():
    f = os.path.join(AQUI, "grub.fijo")
    fijo = {}
    for l in open(f, encoding="utf-8"):
        l = l.split("#")[0].split()
        if len(l) == 3:
            fijo[l[0]] = (l[1], l[2])
    return fijo


def comprueba_grub(gv):
    """Los paquetes que no son los de grub.fijo (lista de textos)."""
    fijo = grub_fijo()
    return ["%s: %s %s (se espera %s %s)" % (p, s, v, *fijo.get(p, ("?", "?")))
            for p, s, v in gv if fijo.get(p) != (s, v)]


def fecha_imagen():
    """La fecha en que se hace la imagen (y Hispa cambia relocator.mod), en UTC:
    SOURCE_DATE_EPOCH si está (reproducible), si no, hoy."""
    return time.strftime("%Y-%m-%d", time.gmtime(int(os.environ.get("SOURCE_DATE_EPOCH", time.time()))))


def texto_grub(gv, cambio_hecho):
    l = ["GRUB EN ESTA IMAGEN DE Hispa-64",
         "",
         "El cargador de arranque es GRUB 2 (https://www.gnu.org/software/grub/),",
         "software libre con la licencia GNU General Public License, versión 3 o",
         "posterior (GPL-3.0-or-later; el texto entero en GPL-3.0.TXT). Copyright (C)",
         "Free Software Foundation, Inc. y los autores de GRUB (COPYRIGHT-DEBIAN.TXT).",
         "",
         "Es el GRUB de Ubuntu del equipo que hizo esta imagen, tal cual lo dan sus",
         "paquetes (GRUB con los parches de Debian y Ubuntu), en esta versión exacta:",
         ""]
    for p, s, v in gv:
        l.append("  %-20s del paquete de fuentes %s, versión %s" % (p, s, v))
    l += ["",
          "Qué va de GRUB en la imagen:",
          "  - \\EFI\\BOOT\\BOOTX64.EFI (y GRUBX64.EFI dentro de HISPA64.INS): GRUB para",
          "    UEFI de 64 bits, hecho con grub-mkimage con los módulos de",
          "    grub-efi-amd64-bin;",
          "  - con la entrada de la BIOS (BIOS=1) y en el CD: boot.img y core.img de",
          "    grub-pc-bin (i386-pc); el CD, hecho con grub-mkrescue (grub-common),",
          "    lleva además sus módulos en \\boot\\grub.",
          "",
          "Lo que Hispa-64 le cambia:",
          ]
    if cambio_hecho:
        l += ["  - relocator.mod (x86_64-efi): una marca en la cabecera de una sección",
              "    (SHF_WRITE), nada de su código. El detalle, octeto a octeto, con el",
              "    SHA-256 del original y del cambiado, en RELOCATOR-CAMBIO.TXT. Lo hace",
              "    castel/nucleo64/grubmods.py, en el repositorio de Hispa, al hacer",
              "    esta imagen: CAMBIADO EL %s (fecha de esta imagen, UTC). El" % fecha_imagen(),
              "    arreglo existe desde el 06/12/2026 (docs/64/HISPA-64.md, sección 71).",
              ]
    else:
        l += ["  - nada en esta imagen (relocator.mod va como lo da el paquete: ver",
              "    RELOCATOR-CAMBIO.TXT).",
              ]
    l += ["  - (al escribir el disco, como hace grub-bios-setup: en boot.img, dónde",
          "    está core.img; en core.img, la lista de sus sectores; biosboot.py.",
          "    Son datos de la instalación, no cambios del programa.)",
          "  - la configuración (\\boot\\grub\\grub.cfg) es de Hispa.",
          "",
          "Las fuentes (la GPL-3.0 pide darlas con el programa):",
          "  - las del paquete de Ubuntu de cada versión de arriba, en Launchpad:",
          ]
    vistos = set()
    for p, s, v in gv:
        if (s, v) in vistos or s == "?":
            continue
        vistos.add((s, v))
        l.append("      https://launchpad.net/ubuntu/+source/%s/%s" % (s, v))
        l.append("      (o, en un Ubuntu: apt-get source %s=%s)" % (s, v))
    if any(s == "grub2-unsigned" for _, s, _ in gv):
        l += ["    (grub2-unsigned es un paquete de fuentes completo: su .dsc trae el",
              "    código de GRUB, su orig.tar.xz, y los parches de Debian y Ubuntu, su",
              "    debian.tar.xz.)"]
        if any(s == "grub2-unsigned" and v == "2.14-2ubuntu1" for _, s, v in gv):
            l += ["    (En la 2.14-2ubuntu1, su orig.tar.xz es el mismo que el de grub2 2.14:",
                  "    SHA-256 bc8d3c73535b8838d8c8e2654d73edc4e6ae8c8acdb45d5df5dc9a1547446d43,",
                  "    7.725.668 octetos.)"]
    l += ["  - el cambio y cómo se hace la imagen: castel/nucleo64/grubmods.py e",
          "    imagen.sh, en " + REPO_PUBLICO + ";",
          "  - y las mismas fuentes, con el cambio, en " + FUENTES_HISPADOS,
          "    (ver LEEME.TXT, «Las fuentes»).",
          ]
    if any(v == "?" for _, _, v in gv):
        l += ["", "AVISO: este equipo no dijo la versión de algún paquete de GRUB (sin dpkg):",
              "la imagen no se debe repartir así."]
    return "\n".join(l) + "\n"


def texto_leeme(gv, crates, paqs=(), cambio=True):
    hoy = fecha_imagen()
    vers = ", ".join(sorted({"%s %s" % (s, v) for _, s, v in gv}))
    l = ["LICENCIAS DE ESTA IMAGEN DE Hispa-64 (hecha el %s)" % hoy,
         "",
         "Hispa-64 es software libre: Copyright (C) 2026 Carlos Sanz y contribuidores,",
         "con la licencia GNU General Public License, versión 2 o posterior",
         "(HISPA/GPL-2.0.TXT). Sus fuentes, enteras: " + REPO_PUBLICO,
         "",
         "Además lleva programas y datos de otros, cada uno con su licencia:",
         "",
         "  GRUB/       el cargador de arranque, GRUB 2 (GPL-3.0 o posterior), de los",
         "              paquetes de Ubuntu (%s)%s" % (vers, ", con un" if cambio else ";"),
         "              cambio pequeño en relocator.mod: GRUB/GRUB.TXT lo explica." if cambio
         else "              sin cambiar: GRUB/GRUB.TXT dice cuál es.",
         "  TERCEROS/   las bibliotecas, letras y datos de otros que lleva Hispa-64",
         "              (según la imagen: el Navegador, el multimedia y los juegos",
         "              van aparte), con su LEEME (versión, origen, SHA-256) y su",
         "              licencia. Entre ellas, con licencias que piden dar las fuentes:",
         "                sinonimos     LGPL-2.1   (SINONIM.DAT, los sinónimos de Pluma)",
         "                libde265      LGPL-3.0   (el vídeo HEVC del Reproductor)",
         "                autoridades-mozilla  MPL-2.0  (las autoridades de certificados)",
         "                ffmpeg-cabeceras     LGPL-2.1 (solo cabeceras)",
         ]
    if crates:
        l += ["                rust-crates   adblock 0.13.5, MPL-2.0 (dentro del Navegador)",
              "              y TERCEROS/rust-crates/, las licencias de las %d crates de Rust" % crates,
              "              que van dentro del Navegador."]
    if paqs:
        l += ["  PAQUETES/   [Hispa-Servidor] los paquetes de la pila de este CD (%s):" % ", ".join(paqs),
              "              de cada uno, sus licencias y FUENTES.TXT (la URL exacta y el",
              "              SHA-256 de sus fuentes, y la oferta); PAQUETES/LEEME.TXT, la lista."]
    l += ["",
          "LAS FUENTES",
          "",
          "De todo lo que va compilado en esta imagen se pueden tener las fuentes",
          "exactas, sin pagar nada:",
          "  - las de Hispa y las de terceros/ (con lo que se les cambia): en",
          "    " + REPO_PUBLICO + ", en la versión de esta imagen;",
          "  - las de GRUB: los paquetes de fuentes de Ubuntu de GRUB/GRUB.TXT;",
          "  - y todas juntas, con su SHA-256, en " + FUENTES_HISPADOS,
          "    durante al menos tres años desde la última vez que se reparta esta",
          "    versión.",
          "",
          "Si algo de esto falta, pídalo en " + REPO_PUBLICO + "/issues",
          "y se le dará la fuente que corresponde a su imagen.",
          ]
    return "\n".join(l) + "\n"


def copia_terceros(dest):
    hechos = []
    for n in sorted(os.listdir(TERCEROS)):
        d = os.path.join(TERCEROS, n)
        if not os.path.isdir(d) or n in FUERA or n == "rust-crates":
            continue
        o = os.path.join(dest, "TERCEROS", n)
        os.makedirs(o, exist_ok=True)
        for f in sorted(os.listdir(d)):
            p = os.path.join(d, f)
            if os.path.isfile(p) and LIC.match(f):
                shutil.copyfile(p, os.path.join(o, f))
            elif os.path.isdir(p) and f == "licencias":
                shutil.copytree(p, os.path.join(o, f))
        for f in EXTRA.get(n, []):
            shutil.copyfile(os.path.join(d, f), os.path.join(o, os.path.basename(f)))
        if n in AL_FINAL:
            a, marca = AL_FINAL[n]
            t = open(os.path.join(d, a), encoding="utf-8", errors="replace").read()
            i = t.rfind(marca)
            if i < 0:
                raise SystemExit("licencias64.py: terceros/%s: en %s ya no está «%s» (AL_FINAL): mira su licencia" % (n, a, marca))
            escribe(os.path.join(o, "LICENCIA-%s.txt" % os.path.basename(a)), "(el final de %s)\n\n%s" % (a, t[i:]))
        # se mira la carpeta de ORIGEN: un archivo de licencia de verdad, una
        # carpeta licencias/ con algo, EXTRA o AL_FINAL; si no, la lista
        # EN_EL_LEEME. Lo demás (código y un LEEME, un AUTHORS solo...) PARA.
        tiene = (any(LIC_DE_VERDAD.match(f) and os.path.isfile(os.path.join(d, f)) for f in os.listdir(d))
                 or (os.path.isdir(os.path.join(d, "licencias")) and os.listdir(os.path.join(d, "licencias")))
                 or n in EXTRA or n in AL_FINAL)
        if not tiene and n not in EN_EL_LEEME:
            raise SystemExit("licencias64.py: terceros/%s no trae archivo de licencia (LICENSE, COPYING...) y "
                             "no está en EN_EL_LEEME ni en AL_FINAL: no entra callado" % n)
        hechos.append(n)
    # de rust-crates, siempre su LEEME (las licencias de cada crate, con el
    # Navegador: copia_crates)
    # cada .crate, con su línea en rust-crates/LEEME.txt (uso y licencia): una
    # crate nueva sin ella PARA la construcción
    rc = os.path.join(TERCEROS, "rust-crates")
    dichas = set()
    for l in open(os.path.join(rc, "LEEME.txt"), encoding="utf-8"):
        m = re.match(r"^(\S+) (\d\S*)\s+(dentro|compilar|resolver)\S*\s+\S", l)
        if m:
            dichas.add("%s-%s" % (m.group(1), m.group(2)))
    sin = sorted(f[:-6] for f in os.listdir(rc) if f.endswith(".crate") and f[:-6] not in dichas)
    if sin:
        raise SystemExit("licencias64.py: crates de terceros/rust-crates sin su línea (uso y licencia) en su "
                         "LEEME.txt: %s: no entran calladas" % ", ".join(sin))
    o = os.path.join(dest, "TERCEROS", "rust-crates")
    os.makedirs(o, exist_ok=True)
    shutil.copyfile(os.path.join(TERCEROS, "rust-crates", "LEEME.txt"), os.path.join(o, "LEEME.txt"))
    return hechos


def copia_crates(dest):
    """Las licencias de las crates «dentro» (las que van en los programas del
    Navegador), sacadas de su .crate."""
    rc = os.path.join(TERCEROS, "rust-crates")
    n = 0
    for l in open(os.path.join(rc, "LEEME.txt"), encoding="utf-8"):
        m = re.match(r"^(\S+) (\S+)\s+dentro\S*\s+(.+)$", l.rstrip())
        if not m:
            continue
        nom, ver = m.group(1), m.group(2)
        c = os.path.join(rc, "%s-%s.crate" % (nom, ver))
        if not os.path.isfile(c):
            raise SystemExit("licencias64.py: falta %s (la dice rust-crates/LEEME.txt)" % c)
        o = os.path.join(dest, "TERCEROS", "rust-crates", "%s-%s" % (nom, ver))
        os.makedirs(o, exist_ok=True)
        with tarfile.open(c, "r:gz") as t:
            for i in t.getmembers():
                b = i.name.split("/")
                if i.isfile() and len(b) == 2 and re.match(r"^(LICEN[CS]E.*|COPYING.*|COPYRIGHT.*|NOTICE.*|UNLICENSE.*)$", b[1], re.I):
                    with open(os.path.join(o, b[1]), "wb") as f:
                        f.write(t.extractfile(i).read())
        lic = m.group(3).strip()
        txt = "%s %s: %s (crates.io; el .crate entero, en terceros/rust-crates del repositorio)\n" % (nom, ver, lic)
        if not os.listdir(o):
            # el .crate no trae el texto de su licencia (solo «license =» en su
            # Cargo.toml): sus autores y el texto de la licencia que dice
            with tarfile.open(c, "r:gz") as t:
                toml = t.extractfile("%s-%s/Cargo.toml" % (nom, ver)).read().decode("utf-8", "replace")
            meta = re.findall(r'(?ms)^(authors\s*=\s*\[.*?\]|repository\s*=.*?$|license\s*=.*?$)', toml)
            txt += ("\nEl .crate no trae el texto de la licencia; de su Cargo.toml:\n  "
                    + "\n  ".join(x.replace("\n", " ") for x in meta) + "\n")
            if "MIT" in lic:
                mit = open(os.path.join(TERCEROS, "simdutf", "LICENSE-MIT"), encoding="utf-8").read().split("\n", 1)[1]
                txt += "\nLa licencia MIT (Copyright: los autores de arriba):\n" + mit
            elif "Apache-2.0" in lic:
                txt += "\n" + open(os.path.join(TERCEROS, "simdutf", "LICENSE-APACHE"), encoding="utf-8").read()
        escribe(os.path.join(o, "LICENCIA.TXT"), txt)
        n += 1
    return n


def copia_paquetes(dest, prog):
    """[Hispa-Servidor] de cada paquete de la pila que lleva la unidad
    (NOMBRE.H64P, o .H64P.xz), sus licencias y su FUENTES.TXT, a
    PAQUETES/NOMBRE/; y la lista de lo de otros (terceros.py texto)."""
    import io
    import lzma
    hechos = []
    for f in sorted(os.listdir(prog)):
        if not (f.endswith(".H64P") or f.endswith(".H64P.xz")):
            continue
        d = open(os.path.join(prog, f), "rb").read()
        if f.endswith(".xz"):
            d = lzma.decompress(d)
        nom = f.split(".H64P")[0]
        o = os.path.join(dest, "PAQUETES", nom)
        os.makedirs(o, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(d)) as t:
            for i in t.getmembers():
                b = os.path.basename(i.name)
                if i.isfile() and (i.name.startswith("licencias/") or re.match(r"^prog/[A-Z0-9-]*(LICENCIA|FUENTES)[A-Z0-9-]*\.TXT$", i.name)):
                    with open(os.path.join(o, b), "wb") as g:
                        g.write(t.extractfile(i).read())
        hechos.append(nom)
    if hechos:
        sys.path.insert(0, os.path.join(N64, "paquetes"))
        import terceros
        escribe(os.path.join(dest, "PAQUETES", "LEEME.TXT"),
                "LO DE OTROS QUE LLEVAN LOS PAQUETES DE LA PILA DE ESTE CD (%s)\n\n" % ", ".join(hechos)
                + "Cada carpeta: las licencias de un paquete y su FUENTES.TXT (dónde están las\n"
                + "fuentes exactas, con su SHA-256, y la oferta de las fuentes). La lista:\n\n"
                + terceros.texto() + "\n(docs/64/SERVIDOR.md, «Programas de otros que lleva el servidor»)\n")
    return hechos


def main(a):
    if a == ["--grub"]:
        gv = grub_version()
        for p, s, v in gv:
            print("%s %s %s" % (p, s, v))
        mal = comprueba_grub(gv)
        for m in mal:
            print("distinto del fijado: " + m)
        return 1 if mal else 0
    if not 2 <= len(a) <= 3:
        print("uso: licencias64.py SALIDA PROG [GRUBMODS] | licencias64.py --grub", file=sys.stderr)
        return 2
    sal, prog = a[0], a[1]
    gm = a[2] if len(a) == 3 else ""
    gv = grub_version()
    mal = comprueba_grub(gv)
    if mal:
        for m in mal:
            print("licencias64.py: GRUB de este equipo distinto del fijado (licencias/grub.fijo): " + m, file=sys.stderr)
        if os.environ.get("GRUB_FIJO") == "1":
            print("licencias64.py: GRUB_FIJO=1: no se hace la imagen", file=sys.stderr)
            return 1
    shutil.rmtree(sal, ignore_errors=True)
    os.makedirs(sal)
    os.makedirs(os.path.join(sal, "HISPA"))
    shutil.copyfile(os.path.join(R, "LICENSE"), os.path.join(sal, "HISPA", "GPL-2.0.TXT"))
    g = os.path.join(sal, "GRUB")
    os.makedirs(g)
    shutil.copyfile(os.path.join(AQUI, "GPL-3.0.txt"), os.path.join(g, "GPL-3.0.TXT"))
    if os.path.isfile("/usr/share/doc/grub-common/copyright"):
        shutil.copyfile("/usr/share/doc/grub-common/copyright", os.path.join(g, "COPYRIGHT-DEBIAN.TXT"))
    rel = os.path.join(gm, "relocator.mod") if gm else ""
    org = "/usr/lib/grub/x86_64-efi/relocator.mod"
    sys.path.insert(0, N64)
    import grubmods
    cambio = False
    if rel and os.path.isfile(rel) and os.path.isfile(org):
        d0 = open(org, "rb").read()
        cambio = open(rel, "rb").read() != d0
        exp = grubmods.explica(d0)
    elif os.path.isfile(org):
        exp = "relocator.mod va como lo da el paquete (grubmods.py no se usó en esta imagen).\n"
    else:
        exp = "Este equipo no tiene los módulos de GRUB x86_64-efi en %s.\n" % os.path.dirname(org)
    if cambio:
        exp = exp.replace("\n", "\nCambiado por Hispa-64 el %s (al hacer esta imagen, UTC; SOURCE_DATE_EPOCH\nsi se da), con castel/nucleo64/grubmods.py.\n" % fecha_imagen(), 1)
    escribe(os.path.join(g, "RELOCATOR-CAMBIO.TXT"), exp)
    escribe(os.path.join(g, "GRUB.TXT"), texto_grub(gv, cambio))
    copia_terceros(sal)
    crates = 0
    if any(os.path.exists(os.path.join(prog, x)) for x in ("WebContent", "WebContent.xz", "NAVEGADOR", "MWEB")):
        crates = copia_crates(sal)
    paqs = copia_paquetes(sal, prog)
    escribe(os.path.join(sal, "LEEME.TXT"), texto_leeme(gv, crates, paqs, cambio))
    tam = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(sal) for f in fs)
    print("licencias64.py: %s (%d KB; GRUB %s; relocator.mod %s; %d crates)" % (
        sal, tam // 1024, ", ".join(sorted({v for _, _, v in gv})), "cambiado" if cambio else "sin cambiar", crates))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
