#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/terceros.py - Hispa-Servidor [licencias] (docs/64/
# SERVIDOR.md, «Programas de otros que lleva el servidor»): la lista de lo de
# otros que llevan los paquetes de la pila (nginx, php, acme, mariadb), sacada
# de las recetas (la versión, la URL y el SHA-256 son los de cada receta.sh:
# nada se escribe dos veces) y con la licencia de cada uno, dicha aquí.
#
#   terceros.py tabla               la tabla en Markdown (la de SERVIDOR.md)
#   terceros.py comprueba [DOC]     0 si la tabla de DOC (por omisión
#                                   docs/64/SERVIDOR.md, entre las marcas) es
#                                   la que sale de las recetas, y si todo lo
#                                   que baja una receta tiene aquí su licencia;
#                                   si no, 1 y lo que no cuadra
#   terceros.py pon [DOC]           escribe la tabla en DOC, entre las marcas
#   terceros.py oferta PAQUETE      el texto de FUENTES.TXT de ese paquete (la
#                                   oferta de las fuentes: URL exacta, SHA-256 y
#                                   hispados.es/fuentes), lo que la receta
#                                   pone en licencias/ del .H64P
#   terceros.py texto [PAQUETE]     la lista en texto llano (la de
#                                   LICENCIAS.TXT del CD; con PAQUETE, solo
#                                   lo suyo)
#
# Si se cambia una receta (otra versión, otra URL u otra suma) y no se pone
# aquí lo que hace falta, «comprueba» falla: lo corre pruebas_servidor.sh
# (PARTES=anfitrion) y pruebas_licencias.sh.
import os
import re
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
R = os.path.dirname(os.path.dirname(os.path.dirname(AQUI)))
DOC = os.path.join(R, "docs", "64", "SERVIDOR.md")
INI = "<!-- terceros.py: desde aquí, la tabla sale de las recetas (terceros.py pon) -->"
FIN = "<!-- terceros.py: hasta aquí -->"
FUENTES_HISPADOS = "https://hispados.es/fuentes/"
REPO = "https://github.com/instcide-Es/hispados"
RECETAS = ("nginx", "openssl", "php", "acme", "mariadb")

# Lo que baja cada receta, por el nombre del archivo: (programa, paquetes,
# licencia, copyleft, archivo de la licencia en el .H64P, parches de Hispa)
# (copyleft: la licencia pide dar las fuentes con el programa compilado)
BAJADOS = {
    "nginx-{V}.tar.gz": ("nginx", "nginx", "BSD-2-Clause", False, "nginx-LICENSE.txt", "paquetes/nginx/01-hispa-carpetas.patch"),
    "pcre2-{V}.tar.bz2": ("PCRE2", "nginx", "BSD-3-Clause (con la excepción de PCRE2)", False, "pcre2-LICENCE.md", ""),
    "openssl-{V}.tar.gz": ("OpenSSL", "nginx, php, acme", "Apache-2.0", False, "openssl-LICENSE.txt", ""),
    "php-{V}.tar.xz": ("PHP", "php", "PHP-3.01", False, "php-LICENSE.txt", "paquetes/php/01-hispa-carpetas.patch"),
    "curl-{V}.tar.gz": ("libcurl", "php", "curl (MIT/X)", False, "curl-COPYING.txt", ""),
    "{V}.tar.gz": ("acme.sh", "acme", "GPL-3.0", True, "acme.sh-LICENSE.md", ""),
    "busybox-{V}.tar.bz2": ("BusyBox", "acme", "GPL-2.0", True, "busybox-LICENSE.txt", "paquetes/acme/01-busybox-mayusculas.patch"),
    "mariadb-{V}.tar.gz": ("MariaDB Server", "mariadb", "GPL-2.0", True, "MARIADB-LICENCIA.TXT", "paquetes/mariadb/parches/"),
    "pcre2-{V}.zip": ("PCRE2 (la de MariaDB)", "mariadb", "BSD-3-Clause (con la excepción de PCRE2)", False, "MARIADB-LICENCIA.TXT", ""),
    "fmt-{V}.zip": ("{fmt}", "mariadb", "MIT", False, "MARIADB-LICENCIA.TXT", ""),
    "ncurses-{V}.tar.gz": ("ncurses", "mariadb", "X11 (MIT)", False, "MARIADB-LICENCIA.TXT", ""),
}
# Lo que va dentro sin bajarse aparte (va dentro de otro archivo o es del
# repositorio): programa, versión, paquetes, origen, licencia, copyleft
DENTRO = [
    ("wolfSSL", "5.9.4", "mariadb", "dentro de mariadb-12.3.4.tar.gz (extra/wolfssl)",
     "GPL-3.0-or-later, con su excepción: con MariaDB Server, GPL-2.0 (LICENSING)", True),
    ("GNU Readline", "5.2", "mariadb", "dentro de mariadb-12.3.4.tar.gz (extra/readline)", "GPL-2.0", True),
    ("zlib (la de MariaDB)", "1.3.2", "mariadb", "dentro de mariadb-12.3.4.tar.gz (zlib)", "Zlib", False),
    ("zlib", "1.4", "nginx, php", "terceros/zlib del repositorio de Hispa (su LEEME: origen y SHA-256)", "Zlib", False),
    ("autoridades de Mozilla", "20260816", "php", "terceros/autoridades-mozilla del repositorio de Hispa", "MPL-2.0", True),
    ("musl", "1.2.6", "todos (estáticos)", "terceros/musl del repositorio de Hispa (el compilador cruzado)", "MIT", False),
    ("libgcc y libstdc++ (GCC)", "14.3.0", "todos (estáticos)", "gcc-14.3.0.tar.xz (programas/cxx/hazgcc.sh)",
     "GPL-3.0 con la GCC Runtime Library Exception", False),
]


def variables(texto):
    v = {}
    for m in re.finditer(r"^([A-Z][A-Z0-9_]*)=([^\s$`\"'(]+)\s*(?:#.*)?$", texto, re.M):
        v[m.group(1)] = m.group(2)
    return v


def expande(s, v):
    return re.sub(r"\$\{?([A-Z][A-Z0-9_]*)\}?", lambda m: v.get(m.group(1), m.group(0)), s)


def de_las_recetas():
    """[(receta, archivo, versión, url, sha256)] de lo que baja cada receta."""
    res = []
    for n in RECETAS:
        t = open(os.path.join(AQUI, n, "receta.sh"), encoding="utf-8").read()
        v = variables(t)
        # las de comun.sh: baja "URL" $SUMA
        for m in re.finditer(r'baja\s+"([^"]+)"\s+\$\{?([A-Z][A-Z0-9_]*)\}?', t):
            url = expande(m.group(1), v)
            res.append((n, os.path.basename(url), url, v.get(m.group(2), "?")))
        # la de MariaDB: FUENTES="archivo|URL|SHA256 ..."
        m = re.search(r'^FUENTES="(.*?)"', t, re.M | re.S)
        if m:
            for l in m.group(1).split():
                a, url, sha = expande(l, v).split("|")
                res.append((n, a, url, sha))
    out = []
    vistos = set()
    for n, a, url, sha in res:
        if (a, sha) in vistos:
            continue
        vistos.add((a, sha))
        ver = "?"
        for pat in BAJADOS:
            r = "^" + re.escape(pat).replace(re.escape("{V}"), r"([0-9][0-9A-Za-z.]*?)") + "$"
            mm = re.match(r, a)
            if mm:
                ver = mm.group(1)
                break
        out.append((n, a, ver, url, sha))
    return out


def patron(a):
    for pat in BAJADOS:
        r = "^" + re.escape(pat).replace(re.escape("{V}"), r"[0-9][0-9A-Za-z.]*?") + "$"
        if re.match(r, a):
            return pat
    return None


def filas():
    """Las filas de la tabla: (programa, versión, paquetes, origen, sha256, licencia, copyleft, parches)."""
    f = []
    for n, a, ver, url, sha in de_las_recetas():
        p = patron(a)
        if p is None:
            f.append(("?", ver, n, url, sha, "SIN LICENCIA EN terceros.py", False, ""))
            continue
        prog, paqs, lic, cl, _, parches = BAJADOS[p]
        f.append((prog, ver, paqs, url, sha, lic, cl, parches))
    for prog, ver, paqs, origen, lic, cl in DENTRO:
        f.append((prog, ver, paqs, origen, "", lic, cl, ""))
    return f


def tabla():
    l = ["| Programa | Versión | Paquete | Origen oficial (las fuentes) | SHA-256 | Licencia |",
         "|---|---|---|---|---|---|"]
    for prog, ver, paqs, origen, sha, lic, cl, parches in filas():
        o = ("<%s>" % origen) if origen.startswith("https://") else origen
        if parches:
            o += " + `castel/nucleo64/%s`" % parches
        lic2 = lic + (" **(pide las fuentes)**" if cl else "")
        l.append("| %s | %s | %s | %s | %s | %s |" % (prog, ver, paqs, o, ("`%s`" % sha) if sha else "(la del origen)", lic2))
    return "\n".join(l) + "\n"


def texto(paquete=None):
    l = []
    for prog, ver, paqs, origen, sha, lic, cl, parches in filas():
        if paquete and paquete not in [x.strip() for x in paqs.split(",")] and not paqs.startswith("todos"):
            continue
        l.append("%s %s (%s): %s" % (prog, ver, ("paquetes " if "," in paqs else "paquete ") + paqs if not paqs.startswith("todos") else "en todos: van estáticos", lic))
        l.append("    fuentes: %s" % origen)
        if sha:
            l.append("    SHA-256: %s" % sha)
        if parches:
            l.append("    con los cambios de Hispa: castel/nucleo64/%s (%s)" % (parches, REPO))
    return "\n".join(l) + "\n"


def oferta(paquete):
    fs = [x for x in filas() if paquete in [y.strip() for y in x[2].split(",")] or x[2].startswith("todos")]
    if not any(x[2] != "todos (estáticos)" for x in fs):
        raise SystemExit("terceros.py: no hay paquete «%s»" % paquete)
    cl = [x for x in fs if x[6]]
    l = ["LAS FUENTES DE LO QUE LLEVA EL PAQUETE «%s» DE Hispa-Servidor" % paquete,
         "",
         "Lo de otros que va compilado en este paquete, con su versión exacta, dónde",
         "están sus fuentes oficiales (con su SHA-256: son esas y no otras) y su",
         "licencia (el texto entero de cada una, en esta misma carpeta):",
         ""]
    l += texto(paquete).rstrip("\n").split("\n")
    l += ["",
          "Cómo se compila (la receta, los parches y la configuración de Hispa):",
          "castel/nucleo64/paquetes/%s/ y paquetes/comun.sh, en %s" % (paquete, REPO),
          ""]
    if cl:
        nombres = [x[0] for x in cl]
        nombres = nombres[0] if len(nombres) == 1 else ", ".join(nombres[:-1]) + " y " + nombres[-1]
        l += ["OFERTA DE LAS FUENTES. %s tiene%s una licencia que pide dar las fuentes" % (
                  nombres, "n" if len(cl) > 1 else ""),
              "con el programa compilado. Las fuentes exactas de este paquete (los",
              "archivos de arriba, con esas mismas sumas, y los cambios de Hispa) están",
              "en " + FUENTES_HISPADOS + " durante al menos tres años desde la última",
              "vez que se reparta esta versión del paquete, sin pagar nada. Si no las",
              "encuentra, pídalas en %s/issues." % REPO,
              ""]
    return "\n".join(l)


def comprueba(doc):
    mal = []
    for n, a, ver, url, sha, in [x[:5] for x in de_las_recetas()]:
        if patron(a) is None:
            mal.append("la receta %s baja %s y terceros.py no dice su licencia (BAJADOS)" % (n, a))
        if not re.fullmatch(r"[0-9a-f]{64}", sha):
            mal.append("la receta %s: %s sin SHA-256 que se entienda (%s)" % (n, a, sha))
    archivos = {x[1] for x in de_las_recetas()}
    for prog, ver, paqs, origen, lic, cl in DENTRO:
        m = re.match(r"dentro de (\S+)", origen)
        if m and m.group(1) not in archivos:
            mal.append("%s %s: dice ir dentro de %s, y ninguna receta lo baja (¿otra versión? DENTRO)" % (prog, ver, m.group(1)))
    t = open(doc, encoding="utf-8").read()
    if INI not in t or FIN not in t:
        mal.append("%s no tiene las marcas de la tabla" % doc)
    else:
        actual = t.split(INI, 1)[1].split(FIN, 1)[0].strip("\n") + "\n"
        if actual != tabla():
            mal.append("la tabla de %s no es la de las recetas (terceros.py pon)" % os.path.relpath(doc, R))
    return mal


def pon(doc):
    archivos = {x[1] for x in de_las_recetas()}
    for prog, ver, paqs, origen, lic, cl in DENTRO:
        m = re.match(r"dentro de (\S+)", origen)
        if m and m.group(1) not in archivos:
            mal.append("%s %s: dice ir dentro de %s, y ninguna receta lo baja (¿otra versión? DENTRO)" % (prog, ver, m.group(1)))
    t = open(doc, encoding="utf-8").read()
    if INI not in t or FIN not in t:
        raise SystemExit("terceros.py: %s no tiene las marcas" % doc)
    a, b = t.split(INI, 1)
    _, c = b.split(FIN, 1)
    open(doc, "w", encoding="utf-8").write(a + INI + "\n" + tabla() + FIN + c)


def main(a):
    if a == ["tabla"]:
        sys.stdout.write(tabla())
    elif a[:1] == ["texto"] and len(a) <= 2:
        sys.stdout.write(texto(a[1] if len(a) == 2 else None))
    elif a[:1] == ["comprueba"] and len(a) <= 2:
        mal = comprueba(a[1] if len(a) == 2 else DOC)
        for m in mal:
            print("terceros.py: MAL: " + m)
        if not mal:
            print("terceros.py: bien: %d programas de otros, la tabla al día con las recetas" % len(filas()))
        return 1 if mal else 0
    elif a[:1] == ["pon"] and len(a) <= 2:
        pon(a[1] if len(a) == 2 else DOC)
    elif a[:1] == ["oferta"] and len(a) == 2:
        sys.stdout.write(oferta(a[1]))
    else:
        print("uso: terceros.py tabla | texto [PAQUETE] | comprueba [DOC] | pon [DOC] | oferta PAQUETE", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
