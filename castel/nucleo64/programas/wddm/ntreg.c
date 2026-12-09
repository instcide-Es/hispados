/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntreg.c - WDDMD, etapa W2: el registro de
 * Windows que ve el driver (un árbol de claves en memoria, que empieza
 * vacío) y el lector de .inf «de verdad»: del .inf del fabricante salen
 * los valores que su instalador pone en el registro para la tarjeta que
 * hay (la sección de modelos, la de instalar con sus AddReg, la de
 * hardware y la del servicio, con sus cadenas %...%).
 * El formato de los .inf y las funciones Zw*Key y Rtl*Registry* son las
 * públicas (Microsoft Learn). No se guarda nada en disco: el registro vive
 * lo que el servicio.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "nt.h"

/* ---- el árbol ---- */
struct valor { char *nombre; ULONG tipo, n; unsigned char *d; int del_driver; };
struct clave { ULONG marca; char *ruta; struct valor *v; int nv, cabe; struct clave *sig; };
#define MARCA 0x4C434B52u
static struct clave *claves;
struct clave *reg_driver, *reg_aparato, *reg_servicio;
static pthread_mutex_t reg_m = PTHREAD_MUTEX_INITIALIZER;
static int reg_del_driver;                              /* lo que se escribe ahora, ¿lo escribe el driver? */

static void normaliza(char *d, size_t cabe, const char *s)
{
    size_t k = 0;
    while (*s == '\\') s++;
    if (cabe) d[k++] = '\\';
    for (; *s && k + 1 < cabe; s++) { if (*s == '\\' && (k && d[k - 1] == '\\')) continue; d[k++] = *s; }
    while (k > 1 && d[k - 1] == '\\') k--;
    d[k] = 0;
}
struct clave *reg_clave(const char *ruta_, int crea)
{
    char ruta[600]; normaliza(ruta, sizeof ruta, ruta_);
    size_t n = strlen(ruta); struct clave *k, *padre_de = NULL;
    for (k = claves; k; k = k->sig) {
        if (!strcasecmp(k->ruta, ruta)) return k;
        if (!strncasecmp(k->ruta, ruta, n) && k->ruta[n] == '\\') padre_de = k;     /* está por encima de una que hay: existe */
    }
    if (!crea && !padre_de) return NULL;
    k = calloc(1, sizeof *k); if (!k) return NULL;
    k->marca = MARCA; k->ruta = strdup(ruta); k->sig = claves; claves = k;
    return k;
}
const char *reg_ruta(struct clave *k) { return k->ruta; }
static struct valor *valor_de(struct clave *k, const char *nombre)
{ for (int i = 0; i < k->nv; i++) if (!strcasecmp(k->v[i].nombre, nombre)) return &k->v[i]; return NULL; }
int reg_pon(struct clave *k, const char *nombre, ULONG tipo, const void *d, ULONG n)
{
    struct valor *v = valor_de(k, nombre);
    if (!v) {
        if (k->nv >= k->cabe) { int c = k->cabe ? k->cabe * 2 : 16; struct valor *t = realloc(k->v, (size_t)c * sizeof *t); if (!t) return -1; k->v = t; k->cabe = c; }
        v = &k->v[k->nv++]; memset(v, 0, sizeof *v); v->nombre = strdup(nombre);
    }
    unsigned char *c = malloc(n + 2); if (!c) return -1;
    if (n) memcpy(c, d, n);
    c[n] = c[n + 1] = 0;
    free(v->d); v->d = c; v->n = n; v->tipo = tipo; v->del_driver = reg_del_driver;
    return 0;
}
const void *reg_lee(struct clave *k, const char *nombre, ULONG *tipo, ULONG *n)
{ struct valor *v = valor_de(k, nombre); if (!v) return NULL; if (tipo) *tipo = v->tipo; if (n) *n = v->n; return v->d; }
static void pon_texto(struct clave *k, const char *nombre, const char *t)
{
    WCHAR w[300]; size_t n = 0;
    for (; t[n] && n < 299; n++) w[n] = (unsigned char)t[n];
    w[n] = 0; reg_pon(k, nombre, 1, w, (ULONG)(n + 1) * 2);
}
#define R_SISTEMA "\\Registry\\Machine\\System\\CurrentControlSet"
void reg_prepara(const char *servicio)
{
    char t[300];
    snprintf(t, sizeof t, R_SISTEMA "\\Services\\%s", servicio); reg_servicio = reg_clave(t, 1);
    snprintf(t, sizeof t, R_SISTEMA "\\Services\\%s\\Parameters", servicio); reg_clave(t, 1);
    reg_driver = reg_clave(R_SISTEMA "\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", 1);
    reg_aparato = reg_clave(R_SISTEMA "\\Enum\\PCI\\Tarjeta\\0\\Device Parameters", 1);
    reg_clave(R_SISTEMA "\\Control\\GraphicsDrivers", 1);
    reg_clave(R_SISTEMA "\\Control\\Video", 1);
    struct clave *v = reg_clave("\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion", 1);
    pon_texto(v, "CurrentBuildNumber", "19045"); pon_texto(v, "CurrentBuild", "19045"); pon_texto(v, "CurrentVersion", "6.3");
    pon_texto(v, "ProductName", "Windows 10 Pro"); pon_texto(v, "EditionID", "Professional"); pon_texto(v, "DisplayVersion", "22H2");
    ULONG diez = 10, cero = 0; reg_pon(v, "CurrentMajorVersionNumber", 4, &diez, 4); reg_pon(v, "CurrentMinorVersionNumber", 4, &cero, 4);
    pon_texto(reg_servicio, "ImagePath", "\\SystemRoot\\System32\\drivers\\driver.sys");
    ULONG tres = 3, uno = 1; reg_pon(reg_servicio, "Start", 4, &tres, 4); reg_pon(reg_servicio, "Type", 4, &uno, 4);
}
void nt_registro_pon(const char *nombre, ULONG v) { if (!reg_driver) reg_prepara("driver"); reg_pon(reg_driver, nombre, 4, &v, 4); }

/* lo que el driver ha dejado dicho de sí mismo (HardwareInformation.*: el nombre de la tarjeta, su memoria...) */
void reg_resumen(void)
{
    for (struct clave *k = claves; k; k = k->sig) for (int i = 0; i < k->nv; i++) {
        struct valor *v = &k->v[i];
        if (!v->del_driver || strncasecmp(v->nombre, "HardwareInformation.", 20)) continue;
        char t[200] = "";
        if (v->tipo == 1 || v->tipo == 7 || (v->tipo == 3 && v->n >= 4 && v->d[1] == 0 && v->d[0] >= 0x20)) wd_letras(t, sizeof t, (const WCHAR *)v->d, v->n / 2);
        else if (v->n == 4) { ULONG x; memcpy(&x, v->d, 4); snprintf(t, sizeof t, "%u (%Xh)", x, x); }
        else if (v->n == 8) { unsigned long long x; memcpy(&x, v->d, 8); snprintf(t, sizeof t, "%llu (%llu MB)", x, x >> 20); }
        else snprintf(t, sizeof t, "(%u octetos)", v->n);
        wd_di("  el driver dice de la tarjeta: %s = %s", v->nombre + 20, t);
    }
}

/* ---- el lector de .inf ---- */
struct inf { char *texto; char **lin; int *sec_de; int n; char **sec; int *sec_fin; int nsec; };
static char *limpia(char *s)
{
    int comillas = 0;
    for (char *p = s; *p; p++) { if (*p == '"') comillas = !comillas; else if (*p == ';' && !comillas) { *p = 0; break; } }
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = 0;
    return s;
}
static int inf_abre(struct inf *f, const char *ruta)
{
    memset(f, 0, sizeof *f);
    FILE *a = wd_abre(ruta); if (!a) return -1;
    fseek(a, 0, SEEK_END); long n = ftell(a); rewind(a);
    if (n <= 0 || n > (64L << 20)) { fclose(a); return -1; }
    f->texto = malloc((size_t)n + 1);
    if (!f->texto || fread(f->texto, 1, (size_t)n, a) != (size_t)n) { fclose(a); free(f->texto); return -1; }
    fclose(a); f->texto[n] = 0;
    int cabe = 0, sec = -1, cabe_s = 0;
    for (char *p = f->texto; p && *p;) {
        char *fin = strchr(p, '\n'); if (fin) *fin = 0;
        char *l = limpia(p);
        if (*l == '[') {
            char *q = strchr(l, ']'); if (q) *q = 0;
            l++; while (*l == ' ') l++;
            if (f->nsec >= cabe_s) { cabe_s = cabe_s ? cabe_s * 2 : 256; f->sec = realloc(f->sec, (size_t)cabe_s * sizeof *f->sec); f->sec_fin = realloc(f->sec_fin, (size_t)cabe_s * sizeof *f->sec_fin); }
            if (sec >= 0) f->sec_fin[sec] = f->n;
            sec = f->nsec; f->sec[f->nsec++] = l; f->sec_fin[sec] = f->n;
        } else if (*l && sec >= 0) {
            if (f->n >= cabe) { cabe = cabe ? cabe * 2 : 4096; f->lin = realloc(f->lin, (size_t)cabe * sizeof *f->lin); f->sec_de = realloc(f->sec_de, (size_t)cabe * sizeof *f->sec_de); }
            f->lin[f->n] = l; f->sec_de[f->n] = sec; f->n++;
        }
        p = fin ? fin + 1 : NULL;
        if (sec >= 0) f->sec_fin[sec] = f->n;
    }
    return 0;
}
static void inf_cierra(struct inf *f) { free(f->texto); free(f->lin); free(f->sec_de); free(f->sec); free(f->sec_fin); }
/* la línea siguiente de la sección «nombre» (sin distinguir mayúsculas), desde *i; NULL al acabar */
static char *inf_linea(struct inf *f, const char *nombre, int *i)
{
    /* (las líneas de cada sección van seguidas: la que no es, se salta entera) */
    while (*i < f->n) {
        int s = f->sec_de[*i];
        if (!strcasecmp(f->sec[s], nombre)) return f->lin[(*i)++];
        *i = f->sec_fin[s] > *i ? f->sec_fin[s] : *i + 1;
    }
    return NULL;
}
static int inf_hay(struct inf *f, const char *nombre) { for (int i = 0; i < f->nsec; i++) if (!strcasecmp(f->sec[i], nombre)) return 1; return 0; }
/* %clave% por su texto de [Strings]; quita las comillas de los lados */
static void inf_texto(struct inf *f, char *d, size_t cabe, const char *s)
{
    size_t k = 0;
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') { s++; n -= 2; }
    for (size_t i = 0; i < n && k + 1 < cabe; i++) {
        const char *fin = s[i] == '%' ? memchr(s + i + 1, '%', n - i - 1) : NULL;
        if (!fin) { d[k++] = s[i]; continue; }
        if (fin == s + i + 1) { d[k++] = '%'; i++; continue; }                       /* %% */
        char clave[128]; size_t nc = (size_t)(fin - (s + i + 1)); if (nc >= sizeof clave) nc = sizeof clave - 1;
        memcpy(clave, s + i + 1, nc); clave[nc] = 0;
        int j = 0; char *l; const char *v = NULL;
        while (!v && (l = inf_linea(f, "Strings", &j))) {
            char *eq = strchr(l, '='); if (!eq) continue;
            size_t nl = (size_t)(eq - l); while (nl && (l[nl - 1] == ' ' || l[nl - 1] == '\t')) nl--;
            if (nl == nc && !strncasecmp(l, clave, nc)) v = eq + 1;
        }
        if (v) {
            while (*v == ' ' || *v == '\t') v++;
            size_t nv = strlen(v); if (nv >= 2 && v[0] == '"' && v[nv - 1] == '"') { v++; nv -= 2; }
            for (size_t q = 0; q < nv && k + 1 < cabe; q++) d[k++] = v[q];
        }
        i = (size_t)(fin - s);
    }
    d[k] = 0;
}
/* parte una línea por las comas (fuera de comillas); devuelve cuántos campos */
static int campos(char *l, char **c, int cabe)
{
    int n = 0, comillas = 0; c[n++] = l;
    for (char *p = l; *p; p++) {
        if (*p == '"') comillas = !comillas;
        else if (*p == ',' && !comillas && n < cabe) { *p = 0; c[n++] = p + 1; }
    }
    return n;
}
static unsigned long numero(struct inf *f, const char *s)
{ char t[64]; inf_texto(f, t, sizeof t, s); return strtoul(t, NULL, 0); }

static int addreg(struct inf *f, const char *seccion, struct clave *base)
{
    int i = 0, puestos = 0; char *l;
    while ((l = inf_linea(f, seccion, &i))) {
        char copia[2048]; snprintf(copia, sizeof copia, "%s", l);
        char *c[70]; int nc = campos(copia, c, 70);
        if (nc < 2) continue;
        char raiz[16], sub[300], nombre[200], ruta[700];
        inf_texto(f, raiz, sizeof raiz, c[0]); inf_texto(f, sub, sizeof sub, c[1]);
        inf_texto(f, nombre, sizeof nombre, nc > 2 ? c[2] : "");
        unsigned long marcas = nc > 3 ? numero(f, c[3]) : 0;
        struct clave *k;
        if (!strcasecmp(raiz, "HKR")) { if (*sub) { snprintf(ruta, sizeof ruta, "%s\\%s", base->ruta, sub); k = reg_clave(ruta, 1); } else k = base; }
        else if (!strcasecmp(raiz, "HKLM")) { snprintf(ruta, sizeof ruta, "\\Registry\\Machine\\%s", sub); k = reg_clave(ruta, 1); }
        else continue;
        if (!k || (marcas & 0x10) || nc < 4) continue;                                 /* solo la clave */
        if ((marcas & 2) && valor_de(k, nombre)) continue;                             /* no pisar */
        unsigned alto = (unsigned)(marcas >> 16) & 0xFFFF;
        if (marcas & 1) {                                                              /* binario, DWORD, QWORD */
            ULONG tipo = alto == 0 ? 3 : alto == 1 ? 4 : alto == 2 ? 0 : alto;
            unsigned char b[512]; ULONG nb = 0;
            if ((tipo == 4 || tipo == 11) && nc == 5) {                                /* un número */
                char t[64]; inf_texto(f, t, sizeof t, c[4]); unsigned long long v = strtoull(t, NULL, 0);
                nb = tipo == 4 ? 4 : 8; memcpy(b, &v, nb);
            } else for (int j = 4; j < nc && nb < sizeof b; j++) { char t[16]; inf_texto(f, t, sizeof t, c[j]); if (*t) b[nb++] = (unsigned char)strtoul(t, NULL, 16); }
            reg_pon(k, nombre, tipo, b, nb); puestos++;
        } else {
            ULONG tipo = alto == 1 ? 7 : alto == 2 ? 2 : 1;
            WCHAR w[1024]; ULONG nw = 0;
            for (int j = 4; j < nc && nw < 1000; j++) {
                char t[600]; inf_texto(f, t, sizeof t, c[j]);
                for (const unsigned char *p = (const unsigned char *)t; *p && nw < 1000; p++) {
                    unsigned ch = *p;                                                  /* (UTF-8 a UTF-16, lo justo: hasta 3 octetos) */
                    if (ch >= 0xE0 && p[1] && p[2]) { ch = (ch & 15) << 12 | (p[1] & 63u) << 6 | (p[2] & 63u); p += 2; }
                    else if (ch >= 0xC0 && p[1]) { ch = (ch & 31) << 6 | (p[1] & 63u); p++; }
                    w[nw++] = (WCHAR)ch;
                }
                w[nw++] = 0;
                if (tipo != 7) break;
            }
            if (tipo == 7) w[nw++] = 0;
            if (!nw) w[nw++] = 0;
            reg_pon(k, nombre, tipo, w, nw * 2); puestos++;
        }
    }
    return puestos;
}
/* las AddReg de la sección de instalar «sec» (y sus variantes de plataforma) */
static int instala(struct inf *f, const char *sec, const char *sufijo, struct clave *base, int *vistas)
{
    static const char *const plat[] = { "", ".NT", ".NTamd64" };
    int puestos = 0;
    for (int p = 0; p < 3; p++) {
        char nombre[200]; snprintf(nombre, sizeof nombre, "%s%s%s", sec, plat[p], sufijo);
        if (!inf_hay(f, nombre)) continue;
        if (vistas) (*vistas)++;
        int i = 0; char *l;
        while ((l = inf_linea(f, nombre, &i))) {
            char copia[2048]; snprintf(copia, sizeof copia, "%s", l);
            char *eq = strchr(copia, '='); if (!eq) continue;
            *eq = 0; char *k = limpia(copia);
            if (!strcasecmp(k, "AddReg")) {
                char *c[40]; int nc = campos(eq + 1, c, 40);
                for (int j = 0; j < nc; j++) { char s[200]; inf_texto(f, s, sizeof s, c[j]); if (*s) puestos += addreg(f, s, base); }
            } else if (!strcasecmp(k, "AddService") && reg_servicio) {
                char *c[8]; int nc = campos(eq + 1, c, 8);
                if (nc >= 3) {                                                          /* nombre, marcas, sección del servicio */
                    char s[200]; inf_texto(f, s, sizeof s, c[2]);
                    int j = 0; char *l2;
                    while ((l2 = inf_linea(f, s, &j))) {
                        char cp[1024]; snprintf(cp, sizeof cp, "%s", l2);
                        char *e2 = strchr(cp, '='); if (!e2) continue;
                        *e2 = 0;
                        if (!strcasecmp(limpia(cp), "AddReg")) {
                            char *c2[40]; int n2 = campos(e2 + 1, c2, 40);
                            for (int q = 0; q < n2; q++) { char s2[200]; inf_texto(f, s2, sizeof s2, c2[q]); if (*s2) puestos += addreg(f, s2, reg_servicio); }
                        }
                    }
                }
            }
        }
    }
    return puestos;
}
/* Del .inf del fabricante, lo que su instalador pone en el registro para
 * la tarjeta fab:apa (con su subsistema): la línea de modelos que mejor
 * casa (con el subsistema, mejor), su sección de instalar y las que
 * cuelgan. En «modelo», el nombre comercial de la tarjeta según el .inf. */
int reg_inf(const char *ruta, unsigned fab, unsigned apa, unsigned subsis, char *modelo, size_t cabe)
{
    struct inf f; if (inf_abre(&f, ruta)) return -1;
    if (!reg_driver) reg_prepara("driver");
    if (modelo && cabe) modelo[0] = 0;
    /* las secciones de modelos, de [Manufacturer]; de cada una, la variante de la versión de Windows mayor que no pase de la nuestra */
    char con[64], sin[40], instalar[128] = "", desc[200] = ""; int mejor = 0; unsigned long mejor_ver = 0;
    snprintf(sin, sizeof sin, "PCI\\VEN_%04X&DEV_%04X", fab, apa);
    snprintf(con, sizeof con, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%08X", fab, apa, subsis);
    int i = 0; char *l;
    while ((l = inf_linea(&f, "Manufacturer", &i))) {
        char copia[1024]; snprintf(copia, sizeof copia, "%s", l);
        char *eq = strchr(copia, '='); if (!eq) continue;
        char *c[12]; int nc = campos(eq + 1, c, 12);
        char base[100]; inf_texto(&f, base, sizeof base, c[0]);
        for (int j = 0; j < nc; j++) {
            char sec[200], dec[80] = ""; unsigned long ver = 0;
            if (j) { inf_texto(&f, dec, sizeof dec, c[j]); if (strncasecmp(dec, "NT", 2)) continue; char *p = strrchr(dec, '.'); if (p && p[1]) ver = strtoul(p + 1, NULL, 10); if (ver > 19045) continue; }
            snprintf(sec, sizeof sec, "%s%s%s", base, j ? "." : "", dec);
            int k = 0; char *m;
            while ((m = inf_linea(&f, sec, &k))) {
                int vale = strcasestr(m, con) ? 2 : 0;
                if (!vale) { char *p = strcasestr(m, sin); if (p && !strcasestr(p, "&SUBSYS_")) vale = 1; }
                if (!vale || vale < mejor || (vale == mejor && ver < mejor_ver)) continue;
                char cp[1024]; snprintf(cp, sizeof cp, "%s", m);
                char *e2 = strchr(cp, '='); if (!e2) continue;
                *e2 = 0; char *cc[4]; if (campos(e2 + 1, cc, 4) < 2) continue;
                inf_texto(&f, instalar, sizeof instalar, cc[0]); inf_texto(&f, desc, sizeof desc, cp);
                mejor = vale; mejor_ver = ver;
            }
        }
    }
    if (!mejor) { inf_cierra(&f); return 0; }
    if (modelo && cabe) snprintf(modelo, cabe, "%s", desc);
    int vistas = 0, n = instala(&f, instalar, "", reg_driver, &vistas);
    n += instala(&f, instalar, ".SoftwareSettings", reg_driver, NULL);
    n += instala(&f, instalar, ".HW", reg_aparato, NULL);
    n += instala(&f, instalar, ".Services", reg_servicio, NULL);
    pon_texto(reg_driver, "DriverDesc", desc); pon_texto(reg_driver, "InfSection", instalar); pon_texto(reg_driver, "MatchingDeviceId", mejor == 2 ? con : sin);
    wd_di("del .inf: el modelo «%s»%s; la sección de instalar «%s»; %d valores del registro", desc, mejor == 2 ? " (por su subsistema)" : "", instalar, n);
    inf_cierra(&f);
    return n;
}
/* lo de la etapa W0: las líneas «HKR,, Nombre, %REG_DWORD%, valor» de todo el .inf (sin mirar de qué tarjeta) */
int nt_registro_inf(const char *ruta)
{
    FILE *f = wd_abre(ruta); if (!f) return -1;
    if (!reg_driver) reg_prepara("driver");
    char l[512]; int n = 0;
    while (fgets(l, sizeof l, f)) {
        char *p = l; while (*p == ' ' || *p == '\t') p++;
        if (strncasecmp(p, "HKR", 3)) continue;
        char *c[5] = { 0 }; int k = 0;
        for (char *q = p; k < 5 && q; k++) { c[k] = q; q = strchr(q, ','); if (q) *q++ = 0; }
        if (k < 5) continue;
        for (int i = 0; i < 5; i++) { while (*c[i] == ' ' || *c[i] == '\t' || *c[i] == '"') c[i]++; char *e = c[i] + strlen(c[i]); while (e > c[i] && strchr(" \t\r\n\"", e[-1])) *--e = 0; }
        if (*c[1] || !*c[2]) continue;
        if (strcasecmp(c[3], "%REG_DWORD%") && strcasecmp(c[3], "0x00010001")) continue;
        nt_registro_pon(c[2], (ULONG)strtoul(c[4], NULL, 0)); n++;
    }
    fclose(f); return n;
}

/* ---- lo que llama el driver ---- */
static struct clave *de_asa(HANDLE h) { struct clave *k = h; return k && ((uintptr_t)k & 7) == 0 && k->marca == MARCA ? k : NULL; }
static void ruta_de(char *d, size_t cabe, const ATRIBUTOS *a)
{
    char n[400] = ""; if (a && a->ObjectName) de_u(n, sizeof n, a->ObjectName);
    struct clave *raiz = a ? de_asa(a->RootDirectory) : NULL;
    if (raiz) snprintf(d, cabe, "%s\\%s", raiz->ruta, n); else snprintf(d, cabe, "%s", n);
}
/* lo pedido al registro, en cuentas: una línea por cada valor que no está (el driver de NVIDIA pregunta por cientos) solo
 * sale con «charla2»; siempre, el resumen */
static unsigned reg_pedidos, reg_no_estan, reg_abiertas, reg_abiertas_no;
void nt_reg_resumen(void)
{
    if (reg_pedidos || reg_abiertas)
        wd_di("reg: el driver ha pedido %u valores del registro: %u están y %u no; ha abierto %u claves (%u no están)%s", reg_pedidos, reg_pedidos - reg_no_estan,
              reg_no_estan, reg_abiertas, reg_abiertas_no, wd_charla > 1 ? "" : " (uno por uno, con «charla2»)");
}
static MS NTSTATUS ZwOpenKey(HANDLE *h, ULONG acceso, ATRIBUTOS *a)
{
    char r[700]; ruta_de(r, sizeof r, a);
    struct clave *k = reg_clave(r, 0);
    reg_abiertas++; if (!k) reg_abiertas_no++;
    if (wd_charla > 1) wd_traza("reg: abre %s: %s", r, k ? "está" : "no está");
    if (!k) return STATUS_OBJECT_NAME_NOT_FOUND;
    *h = k; return STATUS_SUCCESS;
}
static MS NTSTATUS ZwCreateKey(HANDLE *h, ULONG acceso, ATRIBUTOS *a, ULONG ti, PVOID clase, ULONG opciones, ULONG *que)
{
    char r[700]; ruta_de(r, sizeof r, a);
    struct clave *antes = reg_clave(r, 0), *k = antes ? antes : reg_clave(r, 1);
    wd_traza("reg: crea %s%s", r, antes ? " (ya estaba)" : "");
    if (!k) return STATUS_NO_MEMORY;
    if (que) *que = antes ? 2 : 1;
    *h = k; return STATUS_SUCCESS;
}
MS NTSTATUS ZwClose(HANDLE h) { return STATUS_SUCCESS; }
static void texto_valor(char *t, size_t cabe, const struct valor *v)
{
    if (v->tipo == 4 && v->n == 4) { ULONG x; memcpy(&x, v->d, 4); snprintf(t, cabe, "%u", x); }
    else if (v->tipo == 1 || v->tipo == 2) wd_letras(t, cabe, (const WCHAR *)v->d, v->n / 2);
    else snprintf(t, cabe, "(tipo %u, %u octetos)", v->tipo, v->n);
}
static NTSTATUS da_valor(const struct valor *v, int clase, unsigned char *b, ULONG cabe, ULONG *hace_falta)
{
    ULONG nn = (ULONG)strlen(v->nombre) * 2, total, fijo;
    switch (clase) {
    case 0: fijo = 12; total = 12 + nn; break;                                           /* básica */
    case 1: fijo = 20; total = ((20 + nn + 7) & ~7u) + v->n; break;                      /* entera */
    case 2: fijo = 12; total = 12 + v->n; break;                                         /* parcial */
    case 4: fijo = 8; total = 8 + v->n; break;                                           /* parcial, alineada a 64 */
    default: return STATUS_INVALID_PARAMETER;
    }
    if (hace_falta) *hace_falta = total;
    if (cabe < fijo) return STATUS_BUFFER_TOO_SMALL;
    ULONG *o = (ULONG *)b;
    if (clase == 0) { o[0] = 0; o[1] = v->tipo; o[2] = nn; }
    else if (clase == 1) { o[0] = 0; o[1] = v->tipo; o[2] = (20 + nn + 7) & ~7u; o[3] = v->n; o[4] = nn; }
    else if (clase == 2) { o[0] = 0; o[1] = v->tipo; o[2] = v->n; }
    else { o[0] = v->tipo; o[1] = v->n; }
    if (cabe < total) return STATUS_BUFFER_OVERFLOW;
    if (clase == 0 || clase == 1) { WCHAR *w = (WCHAR *)(b + (clase == 0 ? 12 : 20)); for (ULONG i = 0; i < nn / 2; i++) w[i] = (unsigned char)v->nombre[i]; }
    if (clase == 1) memcpy(b + o[2], v->d, v->n);
    else if (clase == 2) memcpy(b + 12, v->d, v->n);
    else if (clase == 4) memcpy(b + 8, v->d, v->n);
    return STATUS_SUCCESS;
}
static MS NTSTATUS ZwQueryValueKey(HANDLE h, UNICODE_STRING *nombre, int clase, PVOID b, ULONG cabe, ULONG *hace_falta)
{
    struct clave *k = de_asa(h); if (!k) return (NTSTATUS)0xC0000008;
    char n[200]; de_u(n, sizeof n, nombre);
    pthread_mutex_lock(&reg_m);
    struct valor *v = valor_de(k, n); NTSTATUS r = STATUS_OBJECT_NAME_NOT_FOUND;
    reg_pedidos++;
    if (v) { r = da_valor(v, clase, b, cabe, hace_falta); if (wd_charla) { char t[120]; texto_valor(t, sizeof t, v); wd_traza("reg: lee %s = %s", n, t); } }
    else { reg_no_estan++; if (wd_charla > 1) wd_traza("reg: %s no está (en %s)", n, strrchr(k->ruta, '\\') ? strrchr(k->ruta, '\\') + 1 : k->ruta); }
    pthread_mutex_unlock(&reg_m);
    return r;
}
static MS NTSTATUS ZwEnumerateValueKey(HANDLE h, ULONG i, int clase, PVOID b, ULONG cabe, ULONG *hace_falta)
{
    struct clave *k = de_asa(h); if (!k) return (NTSTATUS)0xC0000008;
    if ((int)i >= k->nv) return (NTSTATUS)0x8000001A;                                    /* STATUS_NO_MORE_ENTRIES */
    return da_valor(&k->v[i], clase, b, cabe, hace_falta);
}
static MS NTSTATUS ZwSetValueKey(HANDLE h, UNICODE_STRING *nombre, ULONG ti, ULONG tipo, PVOID dato, ULONG n)
{
    struct clave *k = de_asa(h); if (!k) return (NTSTATUS)0xC0000008;
    char nn[200]; de_u(nn, sizeof nn, nombre);
    if (n > (1u << 20)) return STATUS_NO_MEMORY;
    pthread_mutex_lock(&reg_m);
    reg_del_driver = 1; int r = reg_pon(k, nn, tipo, dato, n); reg_del_driver = 0;
    if (wd_charla && !r) { char t[120]; texto_valor(t, sizeof t, valor_de(k, nn)); wd_traza("reg: pone %s = %s", nn, t); }
    pthread_mutex_unlock(&reg_m);
    return r ? STATUS_NO_MEMORY : STATUS_SUCCESS;
}
static MS NTSTATUS ZwDeleteValueKey(HANDLE h, UNICODE_STRING *nombre)
{
    struct clave *k = de_asa(h); if (!k) return (NTSTATUS)0xC0000008;
    char n[200]; de_u(n, sizeof n, nombre);
    pthread_mutex_lock(&reg_m);
    struct valor *v = valor_de(k, n); NTSTATUS r = STATUS_OBJECT_NAME_NOT_FOUND;
    if (v) { free(v->nombre); free(v->d); *v = k->v[--k->nv]; r = STATUS_SUCCESS; }
    pthread_mutex_unlock(&reg_m);
    return r;
}
static MS NTSTATUS ZwQueryKey(HANDLE h, int clase, unsigned char *b, ULONG cabe, ULONG *hace_falta)
{
    struct clave *k = de_asa(h); if (!k) return (NTSTATUS)0xC0000008;
    const char *ult = strrchr(k->ruta, '\\'); ult = ult ? ult + 1 : k->ruta;
    ULONG total, fijo;
    if (clase == 3) { ULONG nn = (ULONG)strlen(k->ruta) * 2; fijo = 4; total = 4 + nn;                       /* el nombre entero */
        if (hace_falta) *hace_falta = total;
        if (cabe < fijo) return STATUS_BUFFER_TOO_SMALL;
        memcpy(b, &nn, 4); if (cabe < total) return STATUS_BUFFER_OVERFLOW;
        WCHAR *w = (WCHAR *)(b + 4); for (ULONG i = 0; i < nn / 2; i++) w[i] = (unsigned char)k->ruta[i];
        return STATUS_SUCCESS; }
    if (clase == 0) { ULONG nn = (ULONG)strlen(ult) * 2; fijo = 16; total = 16 + nn;                         /* básica */
        if (hace_falta) *hace_falta = total;
        if (cabe < total) return cabe < fijo ? STATUS_BUFFER_TOO_SMALL : STATUS_BUFFER_OVERFLOW;
        memset(b, 0, 16); memcpy(b + 12, &nn, 4);
        WCHAR *w = (WCHAR *)(b + 16); for (ULONG i = 0; i < nn / 2; i++) w[i] = (unsigned char)ult[i];
        return STATUS_SUCCESS; }
    if (clase == 2) {                                                                                         /* entera: cuántos valores y lo que miden */
        total = 44; if (hace_falta) *hace_falta = total;
        if (cabe < total) return STATUS_BUFFER_TOO_SMALL;
        ULONG *o = (ULONG *)b; memset(b, 0, 44); ULONG mn = 0, md = 0;
        for (int i = 0; i < k->nv; i++) { ULONG a = (ULONG)strlen(k->v[i].nombre) * 2; if (a > mn) mn = a; if (k->v[i].n > md) md = k->v[i].n; }
        o[3] = 44; o[8] = (ULONG)k->nv; o[9] = mn; o[10] = md;
        return STATUS_SUCCESS; }
    return STATUS_INVALID_PARAMETER;
}
static MS NTSTATUS IoOpenDeviceRegistryKey(PVOID pdo, ULONG cual, ULONG acceso, HANDLE *h)
{
    if (!reg_driver) reg_prepara("driver");
    *h = (cual & 2) ? reg_driver : reg_aparato;                                          /* 1: la del aparato; 2: la del driver */
    return STATUS_SUCCESS;
}
static MS NTSTATUS IoOpenDriverRegistryKey(PVOID driver, int cual, ULONG acceso, ULONG fl, HANDLE *h)
{
    char t[400]; if (!reg_servicio) reg_prepara("driver");
    snprintf(t, sizeof t, "%s\\%s", reg_servicio->ruta, cual == 0 ? "Parameters" : "State");
    *h = reg_clave(t, 1); return *h ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}
/* RtlQueryRegistryValues y compañía: «relativo a» una de las raíces de siempre, o a una clave abierta */
static struct clave *relativa(ULONG rel, const WCHAR *ruta, int crea)
{
    static const char *const raices[] = { "", R_SISTEMA "\\Services", R_SISTEMA "\\Control",
        "\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion", "\\Registry\\Machine\\Hardware\\DeviceMap", "\\Registry\\User\\.Default" };
    if (rel & 0x40000000) return de_asa((HANDLE)ruta);
    rel &= 0xFF; if (rel > 5) return NULL;
    char n[400], r[700]; wd_letras(n, sizeof n, ruta, 399);
    snprintf(r, sizeof r, "%s\\%s", raices[rel], n);
    return reg_clave(r, crea);
}
static MS NTSTATUS RtlCreateRegistryKey(ULONG rel, const WCHAR *ruta) { return relativa(rel, ruta, 1) ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER; }
static MS NTSTATUS RtlWriteRegistryValue(ULONG rel, const WCHAR *ruta, const WCHAR *nombre, ULONG tipo, PVOID d, ULONG n)
{
    struct clave *k = relativa(rel, ruta, 1); if (!k) return STATUS_INVALID_PARAMETER;
    char nn[200]; wd_letras(nn, sizeof nn, nombre, 199);
    pthread_mutex_lock(&reg_m); reg_del_driver = 1; int r = reg_pon(k, nn, tipo, d, n); reg_del_driver = 0; pthread_mutex_unlock(&reg_m);
    wd_traza("reg: pone %s (tipo %u, %u octetos) en %s", nn, tipo, n, k->ruta);
    return r ? STATUS_NO_MEMORY : STATUS_SUCCESS;
}
struct pregunta { MS NTSTATUS (*rutina)(const WCHAR *, ULONG, PVOID, ULONG, PVOID, PVOID); ULONG marcas; ULONG r_; WCHAR *nombre; PVOID donde; ULONG tipo_def; ULONG r2; PVOID def; ULONG n_def; ULONG r3; };
_Static_assert(sizeof(struct pregunta) == 56, "RTL_QUERY_REGISTRY_TABLE");
static NTSTATUS directo(struct pregunta *p, ULONG tipo, const unsigned char *d, ULONG n)
{
    if (tipo == 1 || tipo == 2 || tipo == 7) {
        UNICODE_STRING *u = p->donde;
        if (!u->Buffer) { u->Buffer = ar_pide(n + 2, 16, 0); if (!u->Buffer) return STATUS_NO_MEMORY; u->MaximumLength = (USHORT)(n + 2); }
        ULONG c = n < u->MaximumLength ? n : u->MaximumLength; memcpy(u->Buffer, d, c);
        u->Length = (USHORT)(c >= 2 && !u->Buffer[c / 2 - 1] ? c - 2 : c);
        return STATUS_SUCCESS;
    }
    if (n <= 4) { ULONG v = 0; memcpy(&v, d, n); memcpy(p->donde, &v, 4); return STATUS_SUCCESS; }
    if (n == 8 && tipo == 11) { memcpy(p->donde, d, 8); return STATUS_SUCCESS; }
    LONG cabe; memcpy(&cabe, p->donde, 4);
    if (cabe < 0) { ULONG c = (ULONG)-cabe < n ? (ULONG)-cabe : n; memcpy(p->donde, d, c); return STATUS_SUCCESS; }
    if ((ULONG)cabe < n + 8) return STATUS_BUFFER_TOO_SMALL;
    ULONG *o = p->donde; o[0] = n; o[1] = tipo; memcpy(o + 2, d, n);
    return STATUS_SUCCESS;
}
static MS NTSTATUS RtlQueryRegistryValues(ULONG rel, const WCHAR *ruta, struct pregunta *p, PVOID ctx, PVOID entorno)
{
    struct clave *raiz = relativa(rel, ruta, 0), *k = raiz;
    if (!raiz) return (rel & 0x80000000) ? STATUS_SUCCESS : STATUS_OBJECT_NAME_NOT_FOUND;
    for (; p->rutina || p->nombre; p++) {
        char nn[200] = ""; if (p->nombre) wd_letras(nn, sizeof nn, p->nombre, 199);
        if (p->marcas & 2) k = raiz;                                                      /* de vuelta a la de arriba */
        if (p->marcas & 1) {                                                              /* a una subclave */
            char r[700]; snprintf(r, sizeof r, "%s\\%s", k->ruta, nn);
            struct clave *s = reg_clave(r, 0);
            if (!s) { if (p->marcas & 4) return STATUS_OBJECT_NAME_NOT_FOUND; continue; }
            k = s; continue;
        }
        ULONG tipo = 0, n = 0; const unsigned char *d = p->nombre ? reg_lee(k, nn, &tipo, &n) : NULL;
        reg_pedidos++; if (!d) reg_no_estan++;
        if (d || wd_charla > 1) wd_traza("reg: pregunta %s en %s: %s", nn, strrchr(k->ruta, '\\') ? strrchr(k->ruta, '\\') + 1 : k->ruta, d ? "está" : "no está");
        if (!d) {
            if (p->marcas & 4) return STATUS_OBJECT_NAME_NOT_FOUND;                       /* era obligatoria */
            if (!p->tipo_def || !p->def) continue;
            tipo = p->tipo_def & 0xFFFFFF; d = p->def; n = p->n_def;
            if (!n && (tipo == 1 || tipo == 2)) n = (ULONG)(wlargo(p->def) + 1) * 2;
            if (!n && tipo == 4) n = 4;
        }
        NTSTATUS r = STATUS_SUCCESS;
        if (p->marcas & 0x20) r = directo(p, tipo, d, n);
        else if (p->rutina) r = p->rutina(p->nombre, tipo, (PVOID)d, n, ctx, p->donde);
        if (!NT_BIEN(r)) return r;
    }
    return STATUS_SUCCESS;
}
#define F(x) { #x, (void *)x, 0, NULL }
const struct exporta ntreg_tabla[] = {
    F(ZwOpenKey), F(ZwCreateKey), F(ZwClose), F(ZwQueryValueKey), F(ZwEnumerateValueKey), F(ZwSetValueKey), F(ZwDeleteValueKey), F(ZwQueryKey),
    F(IoOpenDeviceRegistryKey), F(IoOpenDriverRegistryKey), F(RtlCreateRegistryKey), F(RtlWriteRegistryValue), F(RtlQueryRegistryValues),
};
const int ntreg_n = (int)(sizeof ntreg_tabla / sizeof ntreg_tabla[0]);
/* para las pruebas de ntos.c */
MS NTSTATUS nt_pr_abre(HANDLE *h) { return IoOpenDeviceRegistryKey(NULL, 2, 0, h); }
MS NTSTATUS nt_pr_lee(HANDLE h, UNICODE_STRING *n, int clase, PVOID b, ULONG cabe, ULONG *hf) { return ZwQueryValueKey(h, n, clase, b, cabe, hf); }
