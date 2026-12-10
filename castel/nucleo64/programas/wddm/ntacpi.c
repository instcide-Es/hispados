/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntacpi.c - WDDMD, etapa W2: el ACPI de la tarjeta
 * para el driver. En un portátil con dos gráficas (Optimus) el driver de
 * NVIDIA pide a ACPI los hijos de su aparato y los métodos _DSM, _DOD y
 * _ROM (la ROM de la tarjeta NO está en la tarjeta: se lee por _ROM); sin
 * eso no arranca (StartDevice: C000009A, visto en el Asus GL553V).
 *
 * El driver habla con los pedidos de control de ACPI de Windows
 * (IOCTL_ACPI_EVAL_METHOD 32C004h, su gemelo «sin esperar» 32C000h, los
 * dos «EX» con la ruta entera, 32C018h y 32C01Ch, y los hijos, 32C020h),
 * cada uno con su cabecera de cuatro letras. Aquí se pasan al pedido del
 * núcleo (la llamada 640, operación 20: acpi/hispa64/wddm_acpi.h) y la
 * respuesta se le devuelve como la da Windows. Este proceso está
 * enjaulado: ACPI lo toca el núcleo (ACPICA), solo los métodos de su
 * lista y solo del aparato de ACPI de la tarjeta tomada.
 * Las cabeceras están escritas por nosotros de la documentación pública.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wd.h"
#include "../../../../acpi/hispa64/wddm_acpi.h"

#define CABE 16384
static union { struct wa_pedido p; unsigned char todo[CABE]; } b;
static char ruta_ap[160];                               /* la ruta del aparato en ACPI, sin los «_» de relleno */
static int ap_mirado, ap_hay;
static struct { char m[5]; unsigned veces, bien; uint64_t octetos; } visto[32];
static int n_visto;
static unsigned rom_hasta, rom_firma;

static unsigned l16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned l32(const unsigned char *p) { return l16(p) | l16(p + 2) << 16; }
static void p32(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }

/* una ruta de ACPI sin el relleno: «\_SB_.PCI0» -> «\_SB.PCI0» */
static void sin_relleno(char *d, size_t cabe, const char *o)
{
    size_t n = 0;
    while (*o && n + 5 < cabe) {
        if (*o == '\\' || *o == '^' || *o == '.') { d[n++] = *o++; continue; }
        size_t k = 0; while (o[k] && o[k] != '.' && k < 4) k++;
        size_t u = k; while (u > 1 && o[u - 1] == '_') u--;
        memcpy(d + n, o, u); n += u; o += k;
        while (*o && *o != '.') o++;
    }
    d[n] = 0;
}

static int pide(void)
{
    if (!maq || !maq->acpi) return -1;
    return maq->acpi(&b, sizeof b);
}

/* ¿tiene la tarjeta aparato en ACPI? (y su ruta) */
int nt_acpi_aparato(void)
{
    if (ap_mirado) return ap_hay;
    ap_mirado = 1;
    memset(&b.p, 0, sizeof b.p); b.p.que = WA_INFO;
    if (pide()) { wd_di("acpi: este equipo (o este núcleo) no da el ACPI de la tarjeta al driver"); return 0; }
    if (b.p.estado != WA_BIEN) { wd_di("acpi: la tarjeta no tiene aparato en las tablas de ACPI (%u): para el driver, como una de sobremesa", b.p.estado); return 0; }
    b.todo[CABE - 1] = 0;
    sin_relleno(ruta_ap, sizeof ruta_ap, (const char *)(&b.p + 1));
    ap_hay = 1;
    wd_di("acpi: el aparato de ACPI de la tarjeta es %s (el núcleo evalúa sus métodos _ROM, _DSM, _DOD, _PS0, _PS3... por el driver)", ruta_ap);
    return 1;
}

/* el nombre que da el driver (4 letras, o una ruta) -> el hijo («ruta») y el método; 0 si no es del aparato */
static int parte(const char *nombre, size_t n, char ruta[20], char metodo[5])
{
    char t[256]; size_t k = 0;
    while (k < n && k < sizeof t - 1 && nombre[k]) { t[k] = nombre[k]; k++; }
    t[k] = 0;
    char limpio[256]; sin_relleno(limpio, sizeof limpio, t);
    const char *r = limpio;
    if (*r == '\\') {
        size_t la = strlen(ruta_ap);
        if (strncmp(r, ruta_ap, la) || (r[la] != '.' && r[la])) return 0;
        r += la; if (*r == '.') r++;
    }
    if (strchr(r, '^') || strchr(r, '\\')) return 0;
    const char *ult = strrchr(r, '.'); ult = ult ? ult + 1 : r;
    if (!*ult || strlen(ult) > 4) return 0;
    memcpy(metodo, "____", 5); memcpy(metodo, ult, strlen(ult));
    /* los trozos de antes, de cuatro en cuatro con su relleno */
    size_t q = 0; ruta[0] = 0;
    for (const char *s = r; s < ult;) {
        const char *f = strchr(s, '.'); size_t l = (size_t)(f - s);
        if (l == 0 || l > 4 || q + 5 >= 20) return 0;
        if (q) ruta[q++] = '.';
        memcpy(ruta + q, "____", 4); memcpy(ruta + q, s, l); q += 4; ruta[q] = 0;
        s = f + 1;
    }
    return 1;
}

static void apunta(const char *m, int bien, unsigned octetos)
{
    int i; for (i = 0; i < n_visto && memcmp(visto[i].m, m, 4); i++) ;
    if (i == n_visto) { if (n_visto == 32) return; memcpy(visto[i].m, m, 4); visto[i].m[4] = 0; n_visto++; }
    visto[i].veces++; if (bien) { visto[i].bien++; visto[i].octetos += octetos; }
}

/* (La firma de la respuesta de los hijos es «AeiG», con «i»: en acpiioct.h las dos de los hijos son 'HieA' y 'GieA';
 * no «AeoG», como haría pensar la de los métodos, «AeoB». Con «AeoG» el driver de NVIDIA daba la respuesta por mala.) */
/* los hijos (32C020h): «AeiH», marcas, largo del nombre y el nombre (el filtro) -> «AeiG», cuántos y, por cada uno, marcas,
 * largo y ruta. Si no cabe: «desborda», con lo que haría falta en «cuántos». El primero es el propio aparato; los demás,
 * todos los objetos con nombre de dentro (acpi/hispa64/wddm_acpi.c dice por qué no solo los aparatos) */
static NTSTATUS hijos(unsigned char *t, ULONG nent, ULONG cabe, ULONG_PTR *puesto)
{
    unsigned marcas = nent >= 8 ? l32(t + 4) : 1, lnom = nent >= 12 ? l32(t + 8) : 0;
    memset(&b.p, 0, sizeof b.p); b.p.que = WA_HIJOS;
    b.p.marcas = (marcas & 2 ? WA_H_TODOS : WA_H_INMEDIATOS);
    if ((marcas & 4) && lnom >= 4 && nent >= 16) { b.p.marcas |= WA_H_FILTRO; memcpy(b.p.metodo, t + 12, 4); }
    if (pide()) return STATUS_OBJECT_NAME_NOT_FOUND;

    if (b.p.estado != WA_BIEN && b.p.estado != WA_NO_CABE) return STATUS_OBJECT_NAME_NOT_FOUND;
    if (cabe < 8) return STATUS_BUFFER_TOO_SMALL;
    /* las rutas, sin el relleno (como las da Windows) */
    static unsigned char s[CABE]; unsigned ns = 0, cuenta = b.p.estado == WA_BIEN ? b.p.cuenta : 0;
    const unsigned char *d = (const unsigned char *)(&b.p + 1); unsigned pos = 0;
    static int dicho;
    for (unsigned i = 0; i < cuenta && pos + 8 <= b.p.n_sal; i++) {
        unsigned l = l32(d + pos + 4); if (l == 0 || l > 160 || pos + 8 + l > b.p.n_sal) break;
        char nom[160]; sin_relleno(nom, sizeof nom, (const char *)d + pos + 8);
        unsigned ln = (unsigned)strlen(nom) + 1;
        if (ns + 8 + ln > sizeof s) break;
        p32(s + ns, l32(d + pos)); p32(s + ns + 4, ln); memcpy(s + ns + 8, nom, ln); ns += 8 + ln;
        if (!dicho || wd_charla >= 2) wd_di("acpi: hijo %u: %s%s", i, nom, l32(d + pos) & 1 ? " (con cosas dentro)" : "");   /* (la lista, una vez) */
        pos += 8 + l;
    }
    if (cuenta) dicho = 1;
    /* (lo del núcleo trae las rutas con su relleno, «\_SB_.PCI0»; al driver van sin él, como las da Windows: por eso ocupan menos) */
    wd_traza("acpi: los hijos (marcas %u%s%.4s; el driver da sitio para %u octetos): %u; al driver le ocupan %u octetos con la cabecera (del núcleo vienen %u, con el relleno de los nombres; estado %u)",
             marcas, b.p.marcas & WA_H_FILTRO ? ", filtro " : "", b.p.marcas & WA_H_FILTRO ? b.p.metodo : "", cabe, b.p.cuenta, 8 + ns, b.p.n_sal, b.p.estado);
    apunta("hijo", 1, ns);
    memcpy(t, "AeiG", 4);
    if (b.p.estado == WA_NO_CABE || cabe < 8 + ns) {
        p32(t + 4, 8 + (b.p.estado == WA_NO_CABE ? b.p.n_sal : ns));
        *puesto = cabe < 20 ? cabe : 20;
        return STATUS_BUFFER_OVERFLOW;
    }
    p32(t + 4, cuenta); memcpy(t + 8, s, ns); *puesto = 8 + ns;
    return STATUS_SUCCESS;
}

/* un pedido de control de ACPI del driver: «t» es de entrada (nent octetos) y de salida (cabe) */
NTSTATUS nt_acpi(ULONG codigo, unsigned char *t, ULONG nent, ULONG cabe, ULONG_PTR *puesto)
{
    *puesto = 0;
    if (!t || nent < 8) return STATUS_INVALID_PARAMETER;
    if (!nt_acpi_aparato()) {
        /* sin aparato en ACPI: lo que contesta Windows cuando el método no existe; los hijos, ninguno */
        if ((codigo & 0xFFFF) == 0xC020 && cabe >= 8) { memcpy(t, "AeiG", 4); p32(t + 4, 0); *puesto = 8; return STATUS_SUCCESS; }
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    if ((codigo & 0xFFFF) == 0xC020) return hijos(t, nent, cabe, puesto);
    unsigned fn = codigo & 0xFFFF;
    if (fn != 0xC000 && fn != 0xC004 && fn != 0xC018 && fn != 0xC01C) {
        wd_di("acpi: el driver manda a ACPI el pedido %Xh, que no se atiende", codigo);
        return STATUS_NOT_SUPPORTED;
    }
    /* la cabecera: «Aei» y B (sin argumentos), I (un entero), S (un texto), C (varios); con la ruta entera, A, D, E y F */
    char ruta[20], m[5]; unsigned char clase = t[3]; unsigned d;   /* d: dónde acaba el nombre */
    if (memcmp(t, "Aei", 3)) { wd_di("acpi: un pedido %Xh con una cabecera que no se conoce (%02X %02X %02X %02X)", codigo, t[0], t[1], t[2], t[3]); return STATUS_INVALID_PARAMETER; }
    int ex = clase == 'A' || clase == 'D' || clase == 'E' || clase == 'F';
    if (ex) { if (nent < 260) return STATUS_INVALID_PARAMETER; d = 260; clase = clase == 'A' ? 'B' : clase == 'D' ? 'I' : clase == 'E' ? 'S' : 'C'; }
    else d = 8;
    if (!parte((const char *)t + 4, ex ? 256 : 4, ruta, m)) {
        char q[64]; snprintf(q, sizeof q, "%.*s", ex ? 60 : 4, (const char *)t + 4);
        wd_di("acpi: el driver pide el método «%s», que no es de su aparato (%s): no se le deja", q, ruta_ap);
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    memset(&b.p, 0, sizeof b.p); b.p.que = WA_METODO; memcpy(b.p.ruta, ruta, sizeof b.p.ruta); memcpy(b.p.metodo, m, 4);
    unsigned char *a = (unsigned char *)(&b.p + 1); unsigned na = 0, la = 0;
    char que[96] = "";
    if (clase == 'I') {
        if (nent < d + 4) return STATUS_INVALID_PARAMETER;
        a[0] = 0; a[1] = 0; a[2] = 4; a[3] = 0; memcpy(a + 4, t + d, 4); na = 1; la = 8;
        snprintf(que, sizeof que, "(%Xh)", l32(t + d));
    } else if (clase == 'S') {
        if (nent < d + 4) return STATUS_INVALID_PARAMETER;
        unsigned l = l32(t + d); if (l > 1024 || nent < d + 4 + l) return STATUS_INVALID_PARAMETER;
        a[0] = 1; a[1] = 0; a[2] = (unsigned char)(l + 1); a[3] = (unsigned char)((l + 1) >> 8); memcpy(a + 4, t + d + 4, l); a[4 + l] = 0;
        na = 1; la = 4 + l + 1 < 8 ? 8 : 4 + l + 1;
    } else if (clase == 'C') {
        if (nent < d + 8) return STATUS_INVALID_PARAMETER;
        /* (los argumentos ocupan lo que diga cada uno, hasta el final de la entrada; el «Size» de la cabecera no se mira:
         * el driver de NVIDIA lo deja en 44 aunque el cuarto argumento sea de 8 octetos y no de 4, y a Windows le vale.
         * Visto en el Asus: el _DSM A3132D01, con 124 octetos de entrada, daba «el pedido no vale») */
        na = l32(t + d + 4); la = nent - (d + 8);
        if (na > 7 || la > CABE - sizeof b.p - 64) return STATUS_INVALID_PARAMETER;
        memcpy(a, t + d + 8, la);
        /* para lo dicho: de _DSM, la función (el tercer argumento) y el principio del identificador; de _ROM, desde dónde */
        unsigned pos = 0, v[4] = { 0, 0, 0, 0 }, tipo0 = 9, l0 = 0;
        for (unsigned i = 0; i < na && i < 4 && pos + 8 <= la; i++) {
            unsigned tp = l16(a + pos), l = l16(a + pos + 2);
            if (i == 0) { tipo0 = tp; l0 = l; }
            if (tp == 0 || i == 0) v[i] = l32(a + pos + 4);
            pos += l + 4 < 8 ? 8 : l + 4;
        }
        if (!memcmp(m, "_DSM", 4) && tipo0 == 2 && l0 == 16) snprintf(que, sizeof que, "(identificador %08X..., revisión %Xh, función %Xh)", v[0], v[1], v[2]);
        else if (na) snprintf(que, sizeof que, "(%u argumentos: %Xh, %Xh)", na, v[0], v[1]);
    } else if (clase != 'B') { wd_di("acpi: un pedido %Xh con la cabecera «Aei%c», que no se conoce", codigo, clase); return STATUS_INVALID_PARAMETER; }
    b.p.n_args = na; b.p.n_ent = la;
    unsigned rom_de = !memcmp(m, "_ROM", 4) && na == 2 ? l32(a + 4) : 0;
    if (pide()) return STATUS_OBJECT_NAME_NOT_FOUND;
    const unsigned char *s = (const unsigned char *)(&b.p + 1);
    int es_rom = !memcmp(m, "_ROM", 4);
    char donde[40] = ""; if (ruta[0]) snprintf(donde, sizeof donde, " del hijo %s", ruta);
    apunta(m, b.p.estado == WA_BIEN, b.p.n_sal);
    static char dichos[48][72]; static int nd; char clave[72]; snprintf(clave, sizeof clave, "%s%s%s:%u", m, ruta, es_rom ? "" : que, b.p.estado);
    int ya = 0; for (int i = 0; i < nd; i++) if (!strcmp(dichos[i], clave)) ya = 1;
    if (!ya && nd < 48) snprintf(dichos[nd++], sizeof dichos[0], "%s", clave);
    int decir = !ya || wd_charla;
    switch (b.p.estado) {
    case WA_BIEN: break;
    case WA_NO_ESTA: if (decir) wd_di("acpi: el método %s%s %s: no está en este equipo", m, donde, que); return STATUS_OBJECT_NAME_NOT_FOUND;
    case WA_NO_SE_DEJA: if (decir) wd_di("acpi: el método %s%s %s: NO es de los que se dejan evaluar al driver (se le dice que no está)", m, donde, que); return STATUS_OBJECT_NAME_NOT_FOUND;
    case WA_FALLO: if (decir) wd_di("acpi: el método %s%s %s: ha fallado al evaluarlo (ACPICA %Xh)", m, donde, que, b.p.cuenta); return STATUS_UNSUCCESSFUL;
    case WA_NO_CABE: if (decir) wd_di("acpi: el método %s%s %s: devuelve %u octetos, más de lo que se pasa de una vez", m, donde, que, b.p.n_sal); return STATUS_UNSUCCESSFUL;
    default: if (decir) wd_di("acpi: el método %s%s %s: el pedido no vale (%u)", m, donde, que, b.p.estado); return STATUS_INVALID_PARAMETER;
    }
    if (!b.p.n_sal || b.p.n_sal < 8) { if (decir) wd_di("acpi: el método %s%s %s: hecho (no devuelve nada)", m, donde, que); return STATUS_SUCCESS; }
    /* lo devuelto: «AeoB», el largo de todo, cuántos y los argumentos; un paquete se da abierto (sus elementos) */
    unsigned tipo = l16(s), largo = l16(s + 2), cuantos = 1; const unsigned char *datos = s; unsigned nd2 = b.p.n_sal;
    if (tipo == 3) {
        datos = s + 4; nd2 = largo; cuantos = 0;
        for (unsigned q = 0; q + 8 <= largo;) { unsigned l = l16(s + 4 + q + 2); q += l + 4 < 8 ? 8 : l + 4; cuantos++; }
        if (!cuantos) nd2 = 0;
    }
    if (es_rom && tipo == 2) {
        if (rom_de == 0 && largo >= 2) rom_firma = l16(s + 4);
        if (rom_de + largo > rom_hasta) rom_hasta = rom_de + largo;
        if (decir && !wd_charla) wd_di("acpi: el método _ROM (la ROM de la tarjeta, que en este equipo está en ACPI): el driver la va leyendo a trozos (el primero: %u octetos desde %Xh; empieza por %02X %02X)",
                                       largo, rom_de, largo ? s[4] : 0, largo > 1 ? s[5] : 0);
        else if (wd_charla) wd_traza("acpi: _ROM desde %Xh: %u octetos", rom_de, largo);
    } else if (decir) {
        char h[80] = ""; unsigned k = 0;
        for (unsigned i = 0; i < nd2 && i < 16 && k + 4 < sizeof h; i++) k += (unsigned)snprintf(h + k, sizeof h - k, " %02X", datos[i]);
        wd_di("acpi: el método %s%s %s: devuelve %u %s (%u octetos:%s%s)", m, donde, que, cuantos, tipo == 3 ? "elementos de un paquete" : tipo == 2 ? "búfer" : tipo == 1 ? "texto" : "entero", nd2, h, nd2 > 16 ? "..." : "");
    }
    unsigned total = 12 + nd2;
    if (cabe < 20) return STATUS_BUFFER_TOO_SMALL;
    memcpy(t, "AeoB", 4); p32(t + 4, total); p32(t + 8, cuantos);
    if (cabe < total) { memset(t + 12, 0, 8); *puesto = 20; return STATUS_BUFFER_OVERFLOW; }
    memcpy(t + 12, datos, nd2);
    if (total < 20) { memset(t + total, 0, 20 - total); total = 20; }
    *puesto = total;
    return STATUS_SUCCESS;
}

/* Un pedido de control de ACPI tal como lo manda el driver: la entrada en un sitio y la salida en OTRO.
 * Los pedidos de ACPI de Windows son «con búfer» (los dos últimos bits del código, a cero): Windows copia la entrada
 * a un búfer suyo, el que atiende contesta en ese mismo búfer y, al acabar, Windows copia a la salida del driver los
 * «puesto» octetos, si no ha sido un error (con un aviso como «desborda», 80000005h, también se copian). Aquí igual.
 * (Visto en el Asus GL553V: la respuesta se escribía en la ENTRADA del driver y su salida se quedaba como estaba; el
 * driver de NVIDIA, que pregunta los hijos en dos veces con la salida aparte, dejaba StartDevice con C014000F.)
 * «por» dice por dónde ha venido el pedido. Lo pedido y lo contestado se dice entero las primeras veces. */
NTSTATUS nt_acpi_pedido(ULONG codigo, const void *ent, ULONG nent, void *sal, ULONG cabe, ULONG_PTR *puesto, const char *por)
{
    static unsigned dichos; ULONG_PTR nada;
    if (!puesto) puesto = &nada;
    *puesto = 0;
    if (!ent || nent < 8) return STATUS_INVALID_PARAMETER;
    if (nent > (1u << 20)) return STATUS_INVALID_PARAMETER;
    ULONG sitio = cabe > (1u << 20) ? (1u << 20) : cabe;                                 /* (lo contestado nunca pasa de CABE) */
    size_t n = (nent > sitio ? nent : sitio) + 64;
    unsigned char *t = calloc(1, n); if (!t) return STATUS_NO_MEMORY;
    memcpy(t, ent, nent);
    int es_rom = nent >= 8 && !memcmp(t + 4, "_ROM", 4);
    int decir = wd_charla && (dichos < 40 || wd_charla >= 2) && !(es_rom && dichos > 6 && wd_charla < 2);
    if (decir) {
        char h[400] = ""; unsigned k = 0;
        for (ULONG i = 0; i < nent && i < 96 && k + 4 < sizeof h; i++) k += (unsigned)snprintf(h + k, sizeof h - k, " %02X", t[i]);
        wd_di("acpi: >> pedido %Xh (%s): entrada de %u octetos («%c%c%c%c»):%s%s; salida: %s, sitio para %u octetos", codigo, por, nent,
              t[0] >= 0x20 && t[0] < 0x7F ? t[0] : '?', t[1] >= 0x20 && t[1] < 0x7F ? t[1] : '?', t[2] >= 0x20 && t[2] < 0x7F ? t[2] : '?', t[3] >= 0x20 && t[3] < 0x7F ? t[3] : '?',
              h, nent > 96 ? "..." : "", !sal ? "NO HAY" : sal == ent ? "la misma memoria que la entrada" : "aparte", cabe);
    }
    NTSTATUS r = nt_acpi(codigo, t, nent, sal ? sitio : 0, puesto);
    if (*puesto > sitio) *puesto = sitio;
    if (sal && !((unsigned)r >> 30 == 3) && *puesto) memcpy(sal, t, *puesto);            /* (un error, C...: no se copia nada) */
    if (decir) {
        char h[260] = ""; unsigned k = 0;
        for (ULONG_PTR i = 0; i < *puesto && i < 64 && k + 4 < sizeof h; i++) k += (unsigned)snprintf(h + k, sizeof h - k, " %02X", t[i]);
        wd_di("acpi: << pedido %Xh: resultado %08X%s; se le dejan %lu octetos en su salida%s%s%s", codigo, (unsigned)r,
              r == STATUS_SUCCESS ? " (bien)" : r == STATUS_BUFFER_OVERFLOW ? " (no cabe: se le dice cuánto hace falta)" : r == STATUS_OBJECT_NAME_NOT_FOUND ? " (no está)" :
              r == STATUS_BUFFER_TOO_SMALL ? " (su salida no llega ni para la cabecera)" : "",
              (unsigned long)((unsigned)r >> 30 == 3 ? 0 : *puesto), *puesto && (unsigned)r >> 30 != 3 ? ":" : "", (unsigned)r >> 30 != 3 ? h : "", *puesto > 64 ? "..." : "");
        dichos++;
        if (dichos == 40 && wd_charla < 2) wd_di("acpi: (ya van 40 pedidos dichos enteros; de los siguientes, solo el resumen)");
    }
    if ((unsigned)r >> 30 == 3) *puesto = 0;
    free(t);
    return r;
}

/* lo de ACPI, en una línea, para el resumen */
void nt_acpi_resumen(void)
{
    if (!ap_mirado) return;
    char t[400] = ""; size_t k = 0;
    for (int i = 0; i < n_visto && k + 48 < sizeof t; i++)
        k += (size_t)snprintf(t + k, sizeof t - k, "%s%s %u veces (%u bien)", i ? "; " : "", visto[i].m, visto[i].veces, visto[i].bien);
    if (ap_hay) wd_di("acpi: lo pedido por el driver al aparato %s: %s", ruta_ap, n_visto ? t : "nada");
    if (rom_hasta) wd_di("acpi: la ROM de la tarjeta leída por _ROM: hasta %u octetos (%u KB); empieza por %04X (%s)", rom_hasta, rom_hasta >> 10, rom_firma,
                         rom_firma == 0xAA55 ? "la firma de una ROM: bien" : "NO es la firma 55 AA de una ROM");
}

/* (las pruebas, «acpi» en wddm=) los pedidos que haría un driver, hechos por nosotros, con sus cabeceras de Windows */
void nt_acpi_prueba(void)
{
    static unsigned char t[8192]; ULONG_PTR puesto; NTSTATUS r;
    wd_di("acpi: prueba: el aparato: %s", nt_acpi_aparato() ? ruta_ap : "no hay");
    memset(t, 0, sizeof t); memcpy(t, "AeiH", 4); p32(t + 4, 1);
    r = nt_acpi(0x32C020, t, 12, sizeof t, &puesto);
    wd_di("acpi: prueba: hijos: %08X, %lu octetos, cabecera %.4s, cuántos %u", (unsigned)r, (unsigned long)puesto, (const char *)t, l32(t + 4));
    memset(t, 0, sizeof t); memcpy(t, "AeiH", 4); p32(t + 4, 1);
    r = nt_acpi(0x32C020, t, 12, 8, &puesto);
    wd_di("acpi: prueba: hijos sin sitio: %08X, %lu octetos, harían falta %u", (unsigned)r, (unsigned long)puesto, l32(t + 4));
    {   /* como lo hace un driver de verdad: la entrada (16 octetos) y la salida aparte; primero con sitio solo para
         * la cabecera (20), para saber cuánto hace falta, y luego con eso */
        unsigned char e[16], e0[16], s20[20]; static unsigned char s2[4096];
        memset(e, 0, sizeof e); memcpy(e, "AeiH", 4); p32(e + 4, 1); memcpy(e0, e, 16); memset(s20, 0xEE, sizeof s20);
        r = nt_acpi_pedido(0x32C020, e, 16, s20, sizeof s20, &puesto, "la prueba");
        unsigned hace = l32(s20 + 4);
        wd_di("acpi: prueba: hijos, en dos veces: la primera (sitio para 20): %08X, %lu octetos, cabecera %.4s, hacen falta %u; la entrada %s", (unsigned)r, (unsigned long)puesto,
              (const char *)s20, hace, memcmp(e, e0, 16) ? "HA CAMBIADO" : "sigue igual");
        if (hace >= 20 && hace <= sizeof s2) {
            memset(s2, 0xEE, sizeof s2);
            r = nt_acpi_pedido(0x32C020, e, 16, s2, hace, &puesto, "la prueba");
            wd_di("acpi: prueba: hijos, en dos veces: la segunda (sitio para %u): %08X, %lu octetos, cabecera %.4s, cuántos %u; el primero: marcas %u, largo %u, «%s»; detrás %s; la entrada %s", hace,
                  (unsigned)r, (unsigned long)puesto, (const char *)s2, l32(s2 + 4), l32(s2 + 8), l32(s2 + 12), l32(s2 + 12) < 200 ? (const char *)s2 + 16 : "?",
                  s2[hace] == 0xEE ? "no se toca" : "SE HA ESCRITO", memcmp(e, e0, 16) ? "HA CAMBIADO" : "sigue igual");
        }
        /* y un método con la salida aparte y sin sitio: nada escrito */
        unsigned char m[8]; memcpy(m, "AeiB_DOD", 8); memset(s20, 0xEE, sizeof s20);
        r = nt_acpi_pedido(0x32C004, m, 8, s20, 12, &puesto, "la prueba");
        wd_di("acpi: prueba: _DOD con la salida aparte y sitio para 12: %08X, %lu octetos; la salida %s", (unsigned)r, (unsigned long)puesto, s20[0] == 0xEE ? "no se toca" : "SE HA ESCRITO");
        r = nt_acpi_pedido(0x32C004, m, 8, s2, sizeof s2, &puesto, "la prueba");
        wd_di("acpi: prueba: _DOD con la salida aparte: %08X, %lu octetos, cabecera %.4s, largo %u, cuántos %u; la entrada %s", (unsigned)r, (unsigned long)puesto, (const char *)s2, l32(s2 + 4), l32(s2 + 8),
              memcmp(m, "AeiB_DOD", 8) ? "HA CAMBIADO" : "sigue igual");
    }
    memset(t, 0, sizeof t); memcpy(t, "AeiB_DOD", 8);
    r = nt_acpi(0x32C004, t, 8, sizeof t, &puesto);
    wd_di("acpi: prueba: _DOD: %08X, %lu octetos, cabecera %.4s, largo %u, cuántos %u; el primero: tipo %u, largo %u, valor %Xh; el segundo: %Xh", (unsigned)r, (unsigned long)puesto,
          (const char *)t, l32(t + 4), l32(t + 8), l16(t + 12), l16(t + 14), l32(t + 16), l32(t + 24));
    /* _DSM: un identificador de 16, la revisión, la función y un búfer */
    static const unsigned char dsm[] = { 2, 0, 16, 0, 0x75, 0x0B, 0xA5, 0xD4, 0xC7, 0x65, 0xF7, 0x46, 0xBF, 0xB7, 0x41, 0x51, 0x4C, 0xEA, 0x02, 0x44,
                                         0, 0, 4, 0, 0x02, 0x01, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 2, 0, 4, 0, 0, 0, 0, 0 };
    memset(t, 0, sizeof t); memcpy(t, "AeiC_DSM", 8); p32(t + 8, sizeof dsm); p32(t + 12, 4); memcpy(t + 16, dsm, sizeof dsm);
    r = nt_acpi(0x32C004, t, 16 + sizeof dsm, sizeof t, &puesto);
    wd_di("acpi: prueba: _DSM: %08X, %lu octetos, cuántos %u; tipo %u, largo %u: %02X %02X %02X %02X", (unsigned)r, (unsigned long)puesto, l32(t + 8), l16(t + 12), l16(t + 14), t[16], t[17], t[18], t[19]);
    {   /* _DSM como lo manda el driver de NVIDIA: 116 octetos de entrada (de argumentos, 44), el cuarto argumento un
         * «paquete» (tipo 3) de largo 4 con 4 octetos sueltos, y la salida aparte con sitio para 4124 */
        static unsigned char e[116], sal[4124];
        memset(e, 0, sizeof e); memcpy(e, "AeiC_DSM", 8); p32(e + 8, 0x2C); p32(e + 12, 4); memcpy(e + 16, dsm, sizeof dsm); e[16 + 36] = 3;
        memset(sal, 0xEE, sizeof sal);
        r = nt_acpi_pedido(0x32C004, e, sizeof e, sal, sizeof sal, &puesto, "la prueba");
        wd_di("acpi: prueba: _DSM como lo manda el driver de NVIDIA (el cuarto argumento, tipo 3 con 4 octetos sueltos): %08X, %lu octetos, cabecera %.4s, largo %u, cuántos %u; tipo %u, largo %u: %02X %02X %02X %02X; detrás %s",
              (unsigned)r, (unsigned long)puesto, (const char *)sal, l32(sal + 4), l32(sal + 8), l16(sal + 12), l16(sal + 14), sal[16], sal[17], sal[18], sal[19], sal[20] == 0xEE ? "no se toca" : "SE HA ESCRITO");
    }
    {   /* y con 124 octetos de entrada y el cuarto argumento de OCHO octetos sueltos, pero el «Size» de la cabecera en 44
         * (como manda el driver el _DSM A3132D01): vale igual */
        static unsigned char e[124], sal[4124];
        memset(e, 0, sizeof e); memcpy(e, "AeiC_DSM", 8); p32(e + 8, 0x2C); p32(e + 12, 4); memcpy(e + 16, dsm, 36);
        e[52] = 3; e[54] = 8; e[56] = 1; e[59] = 0x80;
        r = nt_acpi_pedido(0x32C004, e, sizeof e, sal, sizeof sal, &puesto, "la prueba");
        wd_di("acpi: prueba: _DSM con el cuarto argumento de 8 octetos sueltos y el tamaño de la cabecera corto: %08X, %lu octetos, cabecera %.4s, cuántos %u; tipo %u, largo %u", (unsigned)r, (unsigned long)puesto,
              (const char *)sal, l32(sal + 8), l16(sal + 12), l16(sal + 14));
    }
    /* _ROM: desde 0, 4096; y luego desde 4096 */
    unsigned suma = 0, total = 0;
    for (unsigned de = 0; de < 16384; de += 4096) {
        static const unsigned char rom[] = { 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0x10, 0, 0 };
        memset(t, 0, sizeof t); memcpy(t, "AeiC_ROM", 8); p32(t + 8, sizeof rom); p32(t + 12, 2); memcpy(t + 16, rom, sizeof rom); p32(t + 20, de);
        r = nt_acpi(0x32C004, t, 16 + sizeof rom, sizeof t, &puesto);
        if (r || l16(t + 12) != 2) break;
        unsigned l = l16(t + 14); for (unsigned i = 0; i < l; i++) suma = suma * 31 + t[16 + i];
        total += l; if (l < 4096) break;
    }
    wd_di("acpi: prueba: _ROM: %u octetos leídos, suma %08X (el último pedido: %08X)", total, suma, (unsigned)r);
    memset(t, 0, sizeof t); memcpy(t, "AeiB_INI", 8);
    r = nt_acpi(0x32C004, t, 8, sizeof t, &puesto);
    wd_di("acpi: prueba: _INI (no se deja): %08X", (unsigned)r);
    memset(t, 0, sizeof t); memcpy(t, "AeiA", 4); snprintf((char *)t + 4, 256, "\\_SB.PCI0.LPCB._STA");
    r = nt_acpi(0x32C018, t, 260, sizeof t, &puesto);
    wd_di("acpi: prueba: un método de otro aparato: %08X", (unsigned)r);
    memset(t, 0, sizeof t); memcpy(t, "AeiA", 4); snprintf((char *)t + 4, 256, "%s.DD01._DCS", ruta_ap);
    r = nt_acpi(0x32C018, t, 260, sizeof t, &puesto);
    wd_di("acpi: prueba: _DCS del hijo DD01, por su ruta entera: %08X, %lu octetos, valor %Xh", (unsigned)r, (unsigned long)puesto, l32(t + 16));
    memset(t, 0, sizeof t); memcpy(t, "AeiC_DSM", 8); p32(t + 8, 8); p32(t + 12, 4); t[16] = 3; t[18] = 0xFF; t[19] = 0xFF;
    r = nt_acpi(0x32C004, t, 24, sizeof t, &puesto);
    wd_di("acpi: prueba: _DSM mal hecho: %08X", (unsigned)r);
    nt_acpi_resumen();
}
