/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntio.c - WDDMD, etapa W2: lo de ntoskrnl.exe,
 * HAL.dll y NETIO.SYS que pide un driver grande y que toca «el sistema»:
 * los aparatos (IoCreateDevice, las propiedades del PnP), la memoria
 * (MDL, memoria seguida, ver registros), los archivos (solo los que se
 * leyeron antes de enjaularse), los procesos (uno, de mentira: «System»),
 * la energía y la configuración PCI de otros aparatos (de solo leer).
 *
 * Aquí hay dos clases de funciones, y el informe las cuenta aparte:
 *  - las hechas: hacen lo que dice la documentación de Microsoft;
 *  - las «de compromiso»: contestan algo inofensivo (bien, o «no hay») sin
 *    hacer lo que haría Windows, porque aquí no hay con qué (no hay otros
 *    procesos que avisar, ni registro de sucesos, ni red). Cada una dice su
 *    nombre la primera vez que el driver la llama: así se sabe cuáles usa.
 * Todo escrito de cero desde la documentación pública (Microsoft Learn).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include "nt.h"

/* ---- la tarjeta, para el PnP ---- */
static struct { unsigned bus, df, fab, apa, subsis, rev, clase; int hay; } pci;
void ntio_pci(unsigned bus, unsigned df, unsigned fab, unsigned apa, unsigned subsis, unsigned rev, unsigned clase)
{ pci.bus = bus; pci.df = df; pci.fab = fab; pci.apa = apa; pci.subsis = subsis; pci.rev = rev; pci.clase = clase; pci.hay = 1; }
int maq_pci_lee(unsigned bus, unsigned df, unsigned despl, void *b, unsigned n)
{
    if (maq && maq->pci_lee) return maq->pci_lee(bus, df, despl, b, n);
    if (maq && maq->conf_lee && pci.hay && bus == pci.bus && df == pci.df) return maq->conf_lee(despl, b, n);
    return -1;
}

/* ---- memoria ---- */
static void *fis_a_virt(FISICA f)
{
    if (!maq || !maq->arena) return NULL;
    FISICA base = maq->fisica(maq->arena);
    if (base && f >= base && f - base < maq->arena_n && maq->fisica(maq->arena + (f - base)) == f) return maq->arena + (f - base);
    return NULL;
}
static MS PVOID ExAllocatePoolWithQuotaTag(int tipo, SIZE_T n, ULONG marca) { return ExAllocatePoolWithTag(tipo, n, marca); }
static MS PVOID MmAllocateContiguousMemorySpecifyCache(SIZE_T n, FISICA baja, FISICA alta, FISICA borde, int cache)
{
    unsigned char *p = ar_pide(n, 4096, 1);
    if (p && alta && maq->fisica(p) + n - 1 > alta) {
        wd_di("nt: el driver pide %llu octetos seguidos por debajo de %llXh y la memoria que hay está más arriba: no se le da", (unsigned long long)n, (unsigned long long)alta);
        ar_suelta(p); return NULL;
    }
    return p;
}
static MS void MmFreeContiguousMemorySpecifyCache(PVOID p, SIZE_T n, int cache) { ar_suelta(p); }
static MS PVOID MmAllocateNonCachedMemory(SIZE_T n) { return ar_pide(n, 4096, 0); }
static MS void MmFreeNonCachedMemory(PVOID p, SIZE_T n) { ar_suelta(p); }
static MS PVOID MmMapIoSpaceEx(FISICA f, SIZE_T n, ULONG proteccion)
{
    PVOID v = maq->mapea(f, n);
    wd_traza("nt: MmMapIoSpaceEx(%llX, %llu) = %p", (unsigned long long)f, (unsigned long long)n, v);
    return v;
}
/* páginas para una MDL: un trozo seguido de la arena */
static MS MDL *MmAllocatePagesForMdlEx(FISICA baja, FISICA alta, FISICA salta, SIZE_T n, int cache, ULONG fl)
{
    uint64_t pags = (n + 0xFFF) >> 12;
    if (!pags || pags > (1u << 20)) return NULL;
    unsigned char *p = ar_pide(pags << 12, 4096, 1);
    if (!p) return NULL;
    /* (la MDL, de la arena: en Windows es memoria del sistema que el driver suelta él mismo con ExFreePool después de
     * MmFreePagesFromMdl; visto en el Asus: «el driver suelta ..., que no es memoria de la arena») */
    MDL *m = ar_pide(sizeof *m + pags * 8, 16, 0);
    if (!m) { ar_suelta(p); return NULL; }
    memset(m, 0, sizeof *m + pags * 8);
    m->Size = (int16_t)(sizeof *m + pags * 8); m->ByteCount = (ULONG)(pags << 12); m->MdlFlags = 0x0002;       /* sujetas */
    uint64_t *marco = (uint64_t *)(m + 1);
    for (uint64_t i = 0; i < pags; i++) marco[i] = maq->fisica(p + (i << 12)) >> 12;
    return m;
}
static MS void MmFreePagesFromMdl(MDL *m)
{
    uint64_t *marco = (uint64_t *)(m + 1);
    if (m->ByteCount) ar_suelta(fis_a_virt(marco[0] << 12));
    m->ByteCount = 0;                                                                    /* (ya sin páginas: soltarla dos veces no hace nada) */
}
/* (para dxgk.c: DxgkCbAllocateContiguousMemory y DxgkCbAllocatePagesForMdl son las mismas de arriba, por dxgkrnl) */
PVOID nt_mem_seguida(SIZE_T n, FISICA baja, FISICA alta)
{
    unsigned char *p = MmAllocateContiguousMemorySpecifyCache(n, 0, alta, 0, 0);
    if (p && baja && maq->fisica(p) < baja) {
        wd_di("nt: el driver pide %llu octetos seguidos por encima de %llXh y la memoria que hay está más abajo: no se le da", (unsigned long long)n, (unsigned long long)baja);
        ar_suelta(p); return NULL;
    }
    return p;
}
void nt_mem_seguida_suelta(PVOID p) { ar_suelta(p); }
MDL *nt_mdl_pide(FISICA baja, FISICA alta, SIZE_T n) { return MmAllocatePagesForMdlEx(baja, alta, 0, n, 0, 0); }
/* (se sueltan las páginas; la MDL la suelta el driver con ExFreePool, como con MmFreePagesFromMdl) */
void nt_mdl_suelta(MDL *m) { if (m && ar_mide(m)) MmFreePagesFromMdl(m); }

/* poner a la vista las páginas de una MDL: aquí solo se puede si son
 * nuestras (de la arena) o registros de la tarjeta, y van seguidas */
static PVOID mdl_a_la_vista(MDL *m)
{
    if (m->MdlFlags & 0x0005) return m->MappedSystemVa;                                 /* ya lo está */
    uint64_t pags = ((uint64_t)m->ByteOffset + m->ByteCount + 0xFFF) >> 12, *marco = (uint64_t *)(m + 1);
    if (!pags) return NULL;
    for (uint64_t i = 1; i < pags; i++) if (marco[i] != marco[0] + i) {
        wd_di("nt: el driver quiere ver una MDL de %llu páginas que no van seguidas: aquí no se puede (falta en el servicio)", (unsigned long long)pags);
        return NULL;
    }
    unsigned char *v = fis_a_virt(marco[0] << 12);
    if (!v) v = maq->mapea(marco[0] << 12, pags << 12);
    if (!v) return NULL;
    m->MappedSystemVa = v + m->ByteOffset; m->MdlFlags |= 0x0001;
    return m->MappedSystemVa;
}
static MS PVOID MmMapLockedPagesSpecifyCache(MDL *m, int modo, int cache, PVOID pedida, ULONG para, ULONG prioridad) { return mdl_a_la_vista(m); }
static MS PVOID MmMapLockedPagesWithReservedMapping(PVOID sitio, ULONG marca, MDL *m, int cache) { nt_una_vez("MmMapLockedPagesWithReservedMapping"); return mdl_a_la_vista(m); }
static MS void MmUnmapLockedPages(PVOID v, MDL *m) { }
static MS void MmUnmapReservedMapping(PVOID v, ULONG marca, MDL *m) { }
static MS PVOID MmAllocateMappingAddress(SIZE_T n, ULONG marca)
{
    nt_una_vez("MmAllocateMappingAddress");
    void *p = mmap(NULL, (n + 0xFFF) & ~(size_t)0xFFF, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}
static MS void MmFreeMappingAddress(PVOID p, ULONG marca) { }
static MS PVOID MmGetPhysicalMemoryRanges(void)
{
    uint64_t *r = ar_pide(32, 16, 0); if (!r) return NULL;
    r[0] = 0x1000; r[1] = (maq->memoria ? maq->memoria : (8ull << 30)) - 0x1000;         /* y un par a ceros, el final */
    return r;
}
static MS PVOID MmLockPagableDataSection(PVOID p) { return p; }
static MS void MmLockPagableSectionByHandle(PVOID p) { }
static MS void MmUnlockPagableImageSection(PVOID p) { }
static MS void ProbeForRead(PVOID p, SIZE_T n, ULONG alin) { }
static MS void ProbeForWrite(PVOID p, SIZE_T n, ULONG alin) { }
/* Hasta dónde llega «la memoria de los programas» (MmHighestUserAddress y MmUserProbeAddress): un driver los usa
 * para saber si una dirección es del núcleo (por encima) o de un programa (por debajo). Aquí TODO lo que ve el
 * driver (su imagen, la memoria que se le da) vive en la mitad baja, la de los programas, y programas de Windows no
 * hay: se ponen abajo del todo, y así todo lo suyo cuenta como del núcleo, que es lo que es para él. */
static PVOID mm_tope_usuario = (PVOID)0xFFFFull, mm_tope_sonda = (PVOID)0x10000ull;
static MS NTSTATUS ZwAllocateVirtualMemory(HANDLE proc, PVOID *base, ULONG_PTR ceros, SIZE_T *n, ULONG clase, ULONG prot)
{
    size_t t = (*n + 0xFFF) & ~(size_t)0xFFF;
    void *p = mmap(NULL, t, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return STATUS_NO_MEMORY;
    *base = p; *n = t; return STATUS_SUCCESS;
}
static MS NTSTATUS ZwFreeVirtualMemory(HANDLE proc, PVOID *base, SIZE_T *n, ULONG clase) { return STATUS_SUCCESS; }

/* ---- los aparatos ---- */
/* El bus PCI que ve el driver: además de su tarjeta (dx_pdo, el de dxgk.c), los demás aparatos del equipo, cada
 * uno con su «aparato del bus» de mentira. Un driver grande los recorre (la lista de aparatos del driver del bus) y
 * les lee la configuración PCI para encontrar, por ejemplo, el puente del que cuelga su tarjeta. De los demás solo
 * se puede LEER la configuración. */
extern char dx_bus_driver[], dx_dxg_driver[];
static PVOID creados[16]; static int n_creados;
struct otro_pci { unsigned char obj[0x150]; unsigned char encima[0x150]; unsigned char arch[0x100]; unsigned bus, df; };   /* el del bus y, pegado encima, el de su driver (o el filtro de ACPI) */
static struct otro_pci *otros[64]; static int n_otros;
extern char dx_pdo[], dx_fdo[], dx_bus_driver[];
static struct otro_pci *otro_de(PVOID aparato) { for (int i = 0; i < n_otros; i++) if ((PVOID)otros[i] == aparato || (PVOID)otros[i]->encima == aparato) return otros[i]; return NULL; }
static void bus_explora_(unsigned bus, int fondo)
{
    for (unsigned d = 0; d < 32; d++) for (unsigned f = 0; f < 8; f++) {
        unsigned char c[0x20]; unsigned df = d << 3 | f;
        if (maq_pci_lee(bus, df, 0, c, 0x20) || (c[0] == 0xFF && c[1] == 0xFF)) { if (!f) break; continue; }
        if (!(pci.hay && bus == pci.bus && df == pci.df) && n_otros < 64) {
            struct otro_pci *o = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (o == MAP_FAILED) return;
            PVOID drv = dx_bus_driver; uint32_t marcas = 0x1000 | 0x2000;
            o->obj[0] = 3; o->obj[2] = 0x50; o->obj[3] = 1; memcpy(o->obj + 8, &drv, 8); memcpy(o->obj + 0x30, &marcas, 4); o->obj[0x4C] = 1;
            PVOID enc = o->encima; memcpy(o->obj + 0x18, &enc, 8);
            o->encima[0] = 3; o->encima[2] = 0x50; o->encima[3] = 1; memcpy(o->encima + 8, &drv, 8); marcas = 0x2000; memcpy(o->encima + 0x30, &marcas, 4); o->encima[0x4C] = 2;
            o->bus = bus; o->df = df; otros[n_otros++] = o;
            nt_vigila(o, 0x1000, "otro aparato del bus (el del bus en +0, el de encima en +150h)");
            wd_traza("nt: en el bus PCI: %02X:%02X.%X %02X%02X:%02X%02X (clase %02X%02X)", bus, d, f, c[1], c[0], c[3], c[2], c[0x0B], c[0x0A]);
        }
        if ((c[0x0E] & 0x7F) == 1 && fondo < 6 && c[0x19] > bus) bus_explora_(c[0x19], fondo + 1);   /* un puente: lo que cuelga de él */
        if (!f && !(c[0x0E] & 0x80)) break;                                                        /* de una sola función */
    }
}
char nt_arch_pci[0x100];
/* «\Device\NTPNP_PCInnnn», el nombre que Windows da a cada aparato del bus PCI: el 0000, la tarjeta; del 0001 en
 * adelante, los demás, por orden. De cada uno se da lo de más arriba de su pila y un «archivo abierto» que apunta al del bus. */
int ntio_pnp_nombre(unsigned n, PVOID *archivo, PVOID *aparato)
{
    if (n == 0) { PVOID p = dx_pdo; nt_arch_pci[0] = 5; nt_arch_pci[2] = (char)0xD8; memcpy(nt_arch_pci + 8, &p, 8); *archivo = nt_arch_pci; *aparato = dx_fdo; return 0; }
    if (n > (unsigned)n_otros) return -1;
    struct otro_pci *o = otros[n - 1]; PVOID p = o->obj;
    o->arch[0] = 5; o->arch[2] = 0xD8; memcpy(o->arch + 8, &p, 8);
    *archivo = o->arch; *aparato = o->encima; return 0;
}
const char *ntio_cual(PVOID o)
{
    static char t[64];
    if (o == (PVOID)nt_arch_pci) return "el archivo abierto de su aparato";
    for (int i = 0; i < n_otros; i++) if ((PVOID)otros[i] == o || (PVOID)otros[i]->encima == o || (PVOID)otros[i]->arch == o) {
        snprintf(t, sizeof t, "el aparato %02X:%02X.%X%s", otros[i]->bus, otros[i]->df >> 3, otros[i]->df & 7, (PVOID)otros[i] == o ? " (el del bus)" : (PVOID)otros[i]->encima == o ? " (el de encima)" : " (su archivo abierto)"); return t;
    }
    for (int i = 0; i < n_creados; i++) if (creados[i] == o) return "un aparato creado por el driver";
    snprintf(t, sizeof t, "otra cosa (%p)", o); return t;
}
void ntio_bus_explora(void) { if (!n_otros) bus_explora_(0, 0); wd_di("el bus PCI que se le enseña al driver: su tarjeta y %d aparatos más (de esos, solo leer su configuración)", n_otros); }
/* de qué aparato PCI se habla: el bus y dispositivo/función del «aparato del bus» dado (el de la tarjeta, o uno de los otros) */
static void donde_pci(PVOID aparato, unsigned *bus, unsigned *df)
{ struct otro_pci *o = otro_de(aparato); if (o) { *bus = o->bus; *df = o->df; } else { *bus = pci.bus; *df = pci.df; } }
extern char dxg_aparato[], dx_pdo[], dx_fdo[], dx_objeto_driver[];
unsigned char *nt_proceso;
static char tipo_objeto[3][256]; static PVOID tipo_suceso = tipo_objeto[0], tipo_aparato = tipo_objeto[1], tipo_hilo = tipo_objeto[2];
static MS NTSTATUS IoCreateDevice(PVOID driver, ULONG n_ext, UNICODE_STRING *nombre, ULONG tipo, ULONG rasgos, BOOLEAN exclusivo, PVOID *aparato)
{
    /* DEVICE_OBJECT (150h octetos) y, detrás, la extensión del driver */
    unsigned char *d = ar_pide(0x150 + ((size_t)n_ext + 15) / 16 * 16 + 0x80, 16, 0);
    if (!d) return STATUS_NO_MEMORY;
    char n[200] = ""; if (nombre) de_u(n, sizeof n, nombre);
    uint16_t t16 = 3, tam = 0x150; uint32_t uno = 1, marcas = 0x80 /* se está preparando */;
    memcpy(d, &t16, 2); memcpy(d + 2, &tam, 2); memcpy(d + 4, &uno, 4);
    memcpy(d + 8, &driver, 8); memcpy(d + 0x30, &marcas, 4); memcpy(d + 0x34, &rasgos, 4);
    PVOID ext = n_ext ? d + 0x150 : NULL; memcpy(d + 0x40, &ext, 8); memcpy(d + 0x48, &tipo, 4);
    d[0x4C] = 1;                                                                        /* StackSize */
    PVOID oext = d + 0x150 + ((size_t)n_ext + 15) / 16 * 16; memcpy(d + 0x138, &oext, 8);
    wd_traza("nt: IoCreateDevice(%s, extensión de %u octetos) = %p", *n ? n : "sin nombre", n_ext, (void *)d);
    if (n_creados < 16) creados[n_creados++] = d;
    *aparato = d; return STATUS_SUCCESS;
}
static MS void IoDeleteDevice(PVOID a) { }
static MS PVOID IoAttachDeviceToDeviceStack(unsigned char *de, unsigned char *a) { if (de && a) de[0x4C] = (unsigned char)(a[0x4C] + 1); return a; }
static MS void IoDetachDevice(PVOID a) { }
static MS PVOID IoGetAttachedDeviceReference(PVOID a)                                    /* el de más arriba de la pila */
{ if (wd_charla >= 2) wd_di("nt: IoGetAttachedDeviceReference(%s)", nt_cual(a)); struct otro_pci *o = otro_de(a); return a == (PVOID)dx_pdo ? (PVOID)dx_fdo : o ? (PVOID)o->encima : a; }
static MS PVOID IoGetDeviceAttachmentBaseRef(PVOID a)                                    /* el de más abajo: el del bus */
{ if (wd_charla >= 2) wd_di("nt: IoGetDeviceAttachmentBaseRef(%s)", nt_cual(a)); struct otro_pci *o = otro_de(a); return a == (PVOID)dx_fdo ? (PVOID)dx_pdo : o ? (PVOID)o->obj : a; }
static MS NTSTATUS IoCreateSymbolicLink(UNICODE_STRING *enlace, UNICODE_STRING *destino)
{ char a[200], b[200]; de_u(a, sizeof a, enlace); de_u(b, sizeof b, destino); wd_traza("nt: enlace %s -> %s", a, b); return STATUS_SUCCESS; }
static MS NTSTATUS IoDeleteSymbolicLink(UNICODE_STRING *enlace) { return STATUS_SUCCESS; }
static MS KEVENT *IoCreateSynchronizationEvent(UNICODE_STRING *u, HANDLE *h)
{ KEVENT *e = calloc(1, sizeof *e); if (!e) return NULL; KeInitializeEvent(e, T_SINC, 1); *h = e; return e; }
/* los aparatos de un driver: del nuestro, los que ha creado; del «del bus», el de la tarjeta; del «de función», el suyo */
static MS NTSTATUS IoEnumerateDeviceObjectList(PVOID driver, PVOID *lista, ULONG cabe, ULONG *n)
{
    PVOID d[80]; ULONG k = 0;
    if (driver == (PVOID)dx_bus_driver) { d[k++] = dx_pdo; for (int i = 0; i < n_otros; i++) d[k++] = otros[i]; }
    else if (driver == (PVOID)dx_dxg_driver) d[k++] = dx_fdo;
    else if (driver == (PVOID)dx_objeto_driver) for (int i = 0; i < n_creados; i++) d[k++] = creados[i];
    wd_traza("nt: el driver pide la lista de aparatos de %s: %u", driver == (PVOID)dx_bus_driver ? "el driver del bus" : driver == (PVOID)dx_dxg_driver ? "dxgkrnl" : driver == (PVOID)dx_objeto_driver ? "sí mismo" : "otro driver", k);
    *n = k;
    if (cabe / 8 < k) return STATUS_BUFFER_TOO_SMALL;
    for (ULONG i = 0; i < k; i++) lista[i] = d[i];
    return STATUS_SUCCESS;
}
static size_t a_ancho(WCHAR *d, size_t cabe, const char *s) { size_t n = 0; for (; s[n] && n + 1 < cabe; n++) d[n] = (unsigned char)s[n]; d[n] = 0; return n; }
static MS NTSTATUS IoGetDeviceProperty(PVOID pdo, int cual, ULONG cabe, PVOID b, ULONG *hace_falta)
{
    struct otro_pci *otro = otro_de(pdo);
    if (otro) {                                                                           /* de otro aparato del bus: dónde está, y poco más */
        ULONG v;
        if (cual == 14) v = otro->bus; else if (cual == 16) v = (otro->df >> 3) << 16 | (otro->df & 7); else if (cual == 13) v = 5;
        else { if (hace_falta) *hace_falta = 0; return STATUS_OBJECT_NAME_NOT_FOUND; }
        if (hace_falta) *hace_falta = 4;
        if (cabe < 4) return STATUS_BUFFER_TOO_SMALL;
        memcpy(b, &v, 4); return STATUS_SUCCESS;
    }
    WCHAR w[300]; size_t n = 0; ULONG v = 0; int es_num = 0; char t[200];
    static const unsigned char guid_pci[16] = { 0xB0, 0xDF, 0xEB, 0xC8, 0x10, 0xB5, 0xD0, 0x11, 0x80, 0xE5, 0x00, 0xA0, 0xC9, 0x25, 0x42, 0xE3 };
    switch (cual) {
    case 1:  /* los identificadores de hardware: varias cadenas, y un cero más al final */
        snprintf(t, sizeof t, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%08X&REV_%02X", pci.fab, pci.apa, pci.subsis, pci.rev); n = a_ancho(w, 290, t) + 1;
        snprintf(t, sizeof t, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%08X", pci.fab, pci.apa, pci.subsis); n += a_ancho(w + n, 290 - n, t) + 1;
        w[n++] = 0; break;
    case 5: n = a_ancho(w, 290, "Display") + 1; break;
    case 6: n = a_ancho(w, 290, "{4d36e968-e325-11ce-bfc1-08002be10318}") + 1; break;
    case 7: n = a_ancho(w, 290, "{4d36e968-e325-11ce-bfc1-08002be10318}\\0000") + 1; break;
    case 10: snprintf(t, sizeof t, "PCI bus %u, device %u, function %u", pci.bus, pci.df >> 3, pci.df & 7); n = a_ancho(w, 290, t) + 1; break;
    case 12: if (hace_falta) *hace_falta = 16; if (cabe < 16) return STATUS_BUFFER_TOO_SMALL; memcpy(b, guid_pci, 16); return STATUS_SUCCESS;
    case 13: v = 5; es_num = 1; break;                                                   /* PCIBus */
    case 14: v = pci.bus; es_num = 1; break;
    case 15: n = a_ancho(w, 290, "PCI") + 1; break;
    case 16: v = (pci.df >> 3) << 16 | (pci.df & 7); es_num = 1; break;
    case 17: v = 0xFFFFFFFF; es_num = 1; break;
    default:
        wd_traza("nt: IoGetDeviceProperty(%d): no se sabe", cual);
        if (hace_falta) *hace_falta = 0;
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    ULONG total = es_num ? 4 : (ULONG)n * 2;
    if (hace_falta) *hace_falta = total;
    if (cabe < total) return STATUS_BUFFER_TOO_SMALL;
    if (es_num) memcpy(b, &v, 4); else memcpy(b, w, total);
    return STATUS_SUCCESS;
}
static MS NTSTATUS IoGetDeviceInterfaces(const unsigned char *g, PVOID pdo, ULONG fl, WCHAR **lista)
{
    if (g) wd_di("nt: el driver pregunta qué aparatos ofrecen la interfaz {%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x}: aquí, ninguno",
                 g[3], g[2], g[1], g[0], g[5], g[4], g[7], g[6], g[8], g[9], g[10], g[11], g[12], g[13], g[14], g[15]);
    *lista = ar_pide(8, 16, 0); return *lista ? STATUS_SUCCESS : STATUS_NO_MEMORY;       /* ninguna: una lista vacía */
}
static MS NTSTATUS IoRegisterDeviceInterface(PVOID pdo, const unsigned char *g, UNICODE_STRING *ref, UNICODE_STRING *enlace)
{
    char t[200]; snprintf(t, sizeof t, "\\??\\PCI#VEN_%04X&DEV_%04X#0#{%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x}", pci.fab, pci.apa,
                          g[3], g[2], g[1], g[0], g[5], g[4], g[7], g[6], g[8], g[9], g[10], g[11], g[12], g[13], g[14], g[15]);
    size_t n = strlen(t); enlace->Buffer = ar_pide(n * 2 + 2, 16, 0); if (!enlace->Buffer) return STATUS_NO_MEMORY;
    a_ancho(enlace->Buffer, n + 1, t); enlace->Length = (USHORT)(n * 2); enlace->MaximumLength = (USHORT)(n * 2 + 2);
    return STATUS_SUCCESS;
}
static MS NTSTATUS IoQueryFullDriverPath(PVOID driver, UNICODE_STRING *u)
{
    static const char t[] = "\\SystemRoot\\System32\\DriverStore\\FileRepository\\driver.inf_amd64_0000000000000000\\driver.sys";
    u->Buffer = ar_pide(sizeof t * 2, 16, 0); if (!u->Buffer) return STATUS_NO_MEMORY;
    a_ancho(u->Buffer, sizeof t, t); u->Length = (USHORT)((sizeof t - 1) * 2); u->MaximumLength = (USHORT)(sizeof t * 2);
    return STATUS_SUCCESS;
}

/* ---- la configuración PCI por el HAL: leer, la de cualquiera; escribir, solo la de la tarjeta ---- */
static MS ULONG HalGetBusDataByOffset(int clase, ULONG bus, ULONG ranura, unsigned char *b, ULONG despl, ULONG n)
{
    if (clase != 4 || !n) return 0;                                                      /* 4: la configuración PCI */
    unsigned df = (ranura & 31) << 3 | ((ranura >> 5) & 7); uint16_t fab = 0xFFFF;
    if (maq_pci_lee(bus, df, 0, &fab, 2) || fab == 0xFFFF) {                             /* no hay aparato: FFFFh, y «2 octetos» */
        if (despl == 0 && n >= 2) { b[0] = b[1] = 0xFF; return 2; }
        return 0;
    }
    if (maq_pci_lee(bus, df, despl, b, n)) return 0;
    return n;
}
static MS ULONG HalSetBusDataByOffset(int clase, ULONG bus, ULONG ranura, unsigned char *b, ULONG despl, ULONG n)
{
    unsigned df = (ranura & 31) << 3 | ((ranura >> 5) & 7);
    if (clase != 4 || !pci.hay || bus != pci.bus || df != pci.df) {
        wd_di("nt: el driver quiere escribir en la configuración PCI de %02X:%02X.%X (registro %Xh), que no es su tarjeta: no se le deja", bus, df >> 3, df & 7, despl);
        return 0;
    }
    return maq->conf_pon(despl, b, n) ? 0 : n;
}

/* ---- los archivos: solo los que se leyeron antes de enjaularse ---- */
struct archivo { ULONG marca; ULONG r_; const unsigned char *d; size_t n, pos; };
#define MARCA_A 0x48435241u
const unsigned char *wd_octetos_nombre(const char *nombre, size_t *n);
static NTSTATUS abre_archivo(HANDLE *h, ATRIBUTOS *a, IO_STATUS_BLOCK *e)
{
    char r[400] = ""; if (a && a->ObjectName) de_u(r, sizeof r, a->ObjectName);
    const char *base = strrchr(r, '\\'); base = base ? base + 1 : r;
    size_t n; const unsigned char *d = wd_octetos_nombre(base, &n);
    if (!d) {
        wd_di("nt: el driver quiere abrir el archivo «%s»: no está entre los que se le han dado", r);
        if (e) { e->Status = STATUS_OBJECT_NAME_NOT_FOUND; e->Information = 0; }
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    struct archivo *f = calloc(1, sizeof *f); if (!f) return STATUS_NO_MEMORY;
    f->marca = MARCA_A; f->d = d; f->n = n;
    wd_di("nt: el driver abre el archivo «%s» (%zu octetos)", base, n);
    if (e) { e->Status = STATUS_SUCCESS; e->Information = 1; }
    *h = f; return STATUS_SUCCESS;
}
static MS NTSTATUS ZwCreateFile(HANDLE *h, ULONG acceso, ATRIBUTOS *a, IO_STATUS_BLOCK *e, PVOID tam, ULONG atr, ULONG comp, ULONG que, ULONG opc, PVOID ea, ULONG nea)
{ return abre_archivo(h, a, e); }
static MS NTSTATUS ZwOpenFile(HANDLE *h, ULONG acceso, ATRIBUTOS *a, IO_STATUS_BLOCK *e, ULONG comp, ULONG opc) { return abre_archivo(h, a, e); }
static struct archivo *de_asa(HANDLE h) { struct archivo *f = h; return f && ((uintptr_t)f & 7) == 0 && f->marca == MARCA_A ? f : NULL; }
static MS NTSTATUS ZwReadFile(HANDLE h, HANDLE suceso, PVOID apc, PVOID ctx, IO_STATUS_BLOCK *e, PVOID b, ULONG n, LONGLONG *despl, PVOID clave)
{
    struct archivo *f = de_asa(h); if (!f) return (NTSTATUS)0xC0000008;
    size_t d = despl && *despl >= 0 ? (size_t)*despl : f->pos;
    if (d >= f->n) { if (e) { e->Status = (NTSTATUS)0xC0000011; e->Information = 0; } return (NTSTATUS)0xC0000011; }   /* fin del archivo */
    size_t c = f->n - d < n ? f->n - d : n;
    memcpy(b, f->d + d, c); f->pos = d + c;
    if (e) { e->Status = STATUS_SUCCESS; e->Information = c; }
    return STATUS_SUCCESS;
}
static MS NTSTATUS ZwWriteFile(HANDLE h, HANDLE suceso, PVOID apc, PVOID ctx, IO_STATUS_BLOCK *e, PVOID b, ULONG n, LONGLONG *despl, PVOID clave)
{ nt_una_vez("ZwWriteFile"); return (NTSTATUS)0xC0000022; }                               /* acceso denegado */
static MS NTSTATUS ZwQueryInformationFile(HANDLE h, IO_STATUS_BLOCK *e, unsigned char *b, ULONG n, int clase)
{
    struct archivo *f = de_asa(h); if (!f) return (NTSTATUS)0xC0000008;
    if (clase == 5 && n >= 24) {                                                         /* lo que mide */
        memset(b, 0, 24); uint64_t t = f->n, r = (t + 0xFFF) & ~0xFFFull; uint32_t uno = 1;
        memcpy(b, &r, 8); memcpy(b + 8, &t, 8); memcpy(b + 16, &uno, 4);
        if (e) { e->Status = STATUS_SUCCESS; e->Information = 24; }
        return STATUS_SUCCESS;
    }
    if (clase == 14 && n >= 8) { uint64_t p = f->pos; memcpy(b, &p, 8); if (e) { e->Status = STATUS_SUCCESS; e->Information = 8; } return STATUS_SUCCESS; }
    wd_traza("nt: ZwQueryInformationFile, clase %d: no se sabe", clase);
    return (NTSTATUS)0xC0000003;
}

/* ---- el sistema ---- */
static MS NTSTATUS ZwQuerySystemInformation(int clase, unsigned char *b, ULONG n, ULONG *hace_falta)
{
    if (clase == 0) {                                                                    /* lo básico */
        if (hace_falta) *hace_falta = 64;
        if (n < 64) return (NTSTATUS)0xC0000004;
        memset(b, 0, 64); uint32_t v[7] = { 0, 156250, 4096, (uint32_t)((maq->memoria ? maq->memoria : (8ull << 30)) >> 12), 1, 0, 65536 };
        v[5] = v[3]; memcpy(b, v, 28);
        uint64_t q[3] = { 0x10000, 0x00007FFFFFFEFFFFull, 1 }; memcpy(b + 32, q, 24); b[56] = 1;
        return STATUS_SUCCESS;
    }
    if (clase == 227 && n >= 1) { b[0] = 1; if (hace_falta) *hace_falta = 1; return STATUS_SUCCESS; }   /* ¿la memoria se da a ceros? Sí */
    if (clase == 11) {
        /* Los módulos cargados (RTL_PROCESS_MODULES): cuántos y, de cada uno (296 octetos), dónde está, cuánto mide y
         * su nombre con la ruta. Un driver lo pide para saber dónde está él mismo y el núcleo (para poner nombre a las
         * direcciones de sus informes de error). Primero pregunta con sitio para 0 y espera C0000004 con lo que hace
         * falta. Se da el núcleo, la HAL y dxgkrnl (en Windows no son nuestros: aquí, tres trozos de memoria de solo
         * leer, a ceros, por si mira dentro) y el propio driver, con su sitio y su tamaño de verdad. */
        static struct { const char *ruta; unsigned char *base; ULONG tam; } mod[4] = {
            { "\\SystemRoot\\system32\\ntoskrnl.exe", NULL, 0xA00000 }, { "\\SystemRoot\\system32\\hal.dll", NULL, 0x6000 },
            { "\\SystemRoot\\System32\\drivers\\dxgkrnl.sys", NULL, 0x400000 }, { NULL, NULL, 0 } };
        static char ruta_drv[200]; static int hecho, dicho;
        if (!hecho) {
            hecho = 1;
            for (int i = 0; i < 3; i++) { void *v = mmap(NULL, mod[i].tam, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); mod[i].base = v == MAP_FAILED ? NULL : v; }
            size_t t; const char *nom = nt_imagen_donde(&mod[3].base, &t); mod[3].tam = (ULONG)t;
            snprintf(ruta_drv, sizeof ruta_drv, "\\SystemRoot\\System32\\drivers\\%s", nom ? nom : "driver.sys");
            for (char *q = strrchr(ruta_drv, '\\'); q && *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q + 32);
            mod[3].ruta = ruta_drv;
        }
        int cuantos = mod[3].base ? 4 : 3; ULONG hace = 8 + (ULONG)cuantos * 296;
        if (hace_falta) *hace_falta = hace;
        if (!dicho++) wd_di("nt: el driver pide la lista de módulos cargados (la información de la clase 11): se le dan %d (el núcleo, la HAL, dxgkrnl%s; %u octetos)", cuantos, cuantos == 4 ? " y él mismo, con su sitio de verdad" : "", hace);
        if (!b || n < hace) return (NTSTATUS)0xC0000004;                                     /* STATUS_INFO_LENGTH_MISMATCH: con lo que hace falta */
        memset(b, 0, hace); uint32_t c = (uint32_t)cuantos; memcpy(b, &c, 4);
        for (int i = 0; i < cuantos; i++) {
            unsigned char *e = b + 8 + i * 296; uint64_t base = (uint64_t)(uintptr_t)mod[i].base; uint32_t tam = mod[i].tam, fl = 0x08804000;
            const char *ult = strrchr(mod[i].ruta, '\\'); uint16_t orden = (uint16_t)i, carga = 1, nombre = (uint16_t)(ult ? ult + 1 - mod[i].ruta : 0);
            memcpy(e + 16, &base, 8); memcpy(e + 24, &tam, 4); memcpy(e + 28, &fl, 4);
            memcpy(e + 32, &orden, 2); memcpy(e + 34, &orden, 2); memcpy(e + 36, &carga, 2); memcpy(e + 38, &nombre, 2);
            snprintf((char *)e + 40, 256, "%s", mod[i].ruta);
        }
        return STATUS_SUCCESS;
    }
    wd_di("nt: el driver pregunta al sistema una información de la clase %d (sitio para %u octetos): no se sabe (se le dice que no)", clase, n);
    if (hace_falta) *hace_falta = 0;
    return (NTSTATUS)0xC0000003;                                                         /* STATUS_INVALID_INFO_CLASS */
}
/* WMI (los datos de gestión de Windows): aquí no hay quien los dé. Están las funciones, como en Windows, y contestan
 * «ese bloque de datos no lo tiene nadie» (STATUS_WMI_GUID_NOT_FOUND), que es lo que pasa allí cuando falta el que los da */
static MS NTSTATUS IoWMIOpenBlock(PVOID guid, ULONG acceso, PVOID *objeto) { nt_una_vez("IoWMIOpenBlock"); if (objeto) *objeto = NULL; return (NTSTATUS)0xC0000295; }
static MS NTSTATUS IoWMIExecuteMethod(PVOID objeto, PVOID nombre, ULONG metodo, ULONG nent, ULONG *nsal, PVOID b) { nt_una_vez("IoWMIExecuteMethod"); return (NTSTATUS)0xC0000295; }
static MS NTSTATUS IoWMISetNotificationCallback(PVOID objeto, PVOID rutina, PVOID ctx) { nt_una_vez("IoWMISetNotificationCallback"); return (NTSTATUS)0xC0000295; }
static MS NTSTATUS IoWMIQueryAllData(PVOID objeto, ULONG *n, PVOID b) { nt_una_vez("IoWMIQueryAllData"); return (NTSTATUS)0xC0000295; }
static MS HANDLE PsGetCurrentProcessId(void) { return (HANDLE)4; }                      /* el del proceso «System» */
static MS HANDLE PsGetCurrentThreadId(void) { return (HANDLE)(uintptr_t)(syscall(SYS_gettid) * 4); }
static MS PVOID IoGetCurrentProcess(void) { return nt_proceso; }
static MS HANDLE PsGetProcessId(PVOID p) { return (HANDLE)4; }
static LONGLONG hora_arranque;
static MS LONGLONG PsGetProcessCreateTimeQuadPart(PVOID p) { return hora_arranque; }
static MS NTSTATUS PsLookupProcessByProcessId(HANDLE id, PVOID *p)
{ if ((uintptr_t)id != 4) return (NTSTATUS)0xC000000B; *p = nt_proceso; return STATUS_SUCCESS; }
static MS LONG KeQueryPriorityThread(PVOID h) { return 8; }
static MS NTSTATUS ObOpenObjectByPointer(PVOID o, ULONG atr, PVOID est, ULONG acceso, PVOID tipo, int modo, HANDLE *h) { *h = o; return STATUS_SUCCESS; }
static MS void ObDereferenceObjectDeferDelete(PVOID o) { }

/* ---- las interrupciones que conecta el propio driver (lo normal en WDDM
 * es que las conecte dxgkrnl: dxgk.c). No hay línea de verdad: las de
 * línea se sondean cada milisegundo, como las de dxgk.c; las de mensaje
 * (MSI) se niegan, y el driver pasa a las de línea ---- */
static struct { MS BOOLEAN (*rutina)(PVOID, PVOID); PVOID ctx; char objeto[64]; } ints[4]; static int n_ints, ints_va;
static void *ints_hilo(void *x)
{
    nt_hilo_prepara(); nt_hilo_clase("el de las interrupciones conectadas por el driver (IoConnectInterrupt)");
    for (;;) {
        usleep(1000);
        for (int i = 0; i < n_ints; i++) if (ints[i].rutina) { KIRQL a = irql_; nt_pon_irql(5); ints[i].rutina(ints[i].objeto, ints[i].ctx); nt_pon_irql(a); }
    }
    return NULL;
}
static MS NTSTATUS IoConnectInterruptEx(ULONG *p)
{
    PVOID *q = (PVOID *)p;                                  /* versión; PDO; dónde dejar el objeto; la rutina; su contexto */
    wd_di("nt: el driver conecta él mismo una interrupción (IoConnectInterruptEx, clase %u)", p[0]);
    if (p[0] == 3) return STATUS_NOT_SUPPORTED;             /* de mensaje (MSI): no hay */
    if (n_ints >= 4) return STATUS_NO_MEMORY;
    ints[n_ints].ctx = q[4]; ints[n_ints].rutina = q[3];
    if (q[2]) *(PVOID *)q[2] = ints[n_ints].objeto;
    n_ints++;
    if (!ints_va) { ints_va = 1; pthread_t t; pthread_create(&t, NULL, ints_hilo, NULL); }
    return STATUS_SUCCESS;
}
static MS void IoDisconnectInterruptEx(ULONG *p)
{
    PVOID *q = (PVOID *)p;
    for (int i = 0; i < n_ints; i++) if (q[1] == ints[i].objeto) ints[i].rutina = NULL;
}


/* ---- los pedidos de E/S (IRP), con su forma pública de x64: el pedido
 * (D0h octetos) y, detrás, sus «pisos» (48h cada uno), uno por driver de
 * la pila. El driver los pide hechos (IoBuildSynchronousFsdRequest,
 * IoBuildDeviceIoControlRequest), rellena el piso siguiente y los manda
 * con IoCallDriver. Aquí llegan a dos sitios: a \Device\DxgKrnl (el
 * arranque de la biblioteca displib) y al aparato del bus (lo que en
 * Windows atiende pci.sys: las preguntas del PnP sobre la tarjeta). ---- */
#define IRP_TAM 0xD0
#define PISO 0x48
#define PISOS 4
static unsigned char *irp_nuevo(UCHAR mayor, IO_STATUS_BLOCK *e, KEVENT *suceso)
{
    unsigned char *i = ar_pide(IRP_TAM + PISOS * PISO, 16, 0); if (!i) return NULL;
    uint16_t t = 6, tam = IRP_TAM + PISOS * PISO; memcpy(i, &t, 2); memcpy(i + 2, &tam, 2);
    i[0x42] = PISOS; i[0x43] = PISOS + 1;
    memcpy(i + 0x48, &e, 8); memcpy(i + 0x50, &suceso, 8);
    PVOID h = nt_hilo_actual(); memcpy(i + 0x98, &h, 8);
    unsigned char *actual = i + IRP_TAM + PISOS * PISO; memcpy(i + 0xB8, &actual, 8);
    NTSTATUS no = STATUS_NOT_SUPPORTED; memcpy(i + 0x30, &no, 4);
    (actual - PISO)[0] = mayor;                                                          /* el piso siguiente: para qué es */
    return i;
}
static MS PVOID IoBuildSynchronousFsdRequest(ULONG mayor, PVOID aparato, PVOID b, ULONG n, LONGLONG *despl, KEVENT *suceso, IO_STATUS_BLOCK *e)
{
    unsigned char *i = irp_nuevo((UCHAR)mayor, e, suceso); if (!i) return NULL;
    memcpy(i + 0x70, &b, 8);
    return i;
}
static MS PVOID IoBuildDeviceIoControlRequest(ULONG codigo, PVOID aparato, PVOID ent, ULONG nent, PVOID sal, ULONG nsal, BOOLEAN interno, KEVENT *suceso, IO_STATUS_BLOCK *e)
{
    unsigned char *i = irp_nuevo(interno ? 0x0F : 0x0E, e, suceso); if (!i) return NULL;
    unsigned char *p = i + IRP_TAM + (PISOS - 1) * PISO;
    memcpy(p + 8, &nsal, 4); memcpy(p + 0x10, &nent, 4); memcpy(p + 0x18, &codigo, 4); memcpy(p + 0x20, &ent, 8);
    memcpy(i + 0x18, &ent, 8); memcpy(i + 0x70, &sal, 8);                                /* la entrada y la salida, donde las espera cada modo */
    return i;
}
/* la interfaz del bus que da pci.sys (BUS_INTERFACE_STANDARD): leer y escribir la configuración PCI de la tarjeta */
static MS void bus_ref(PVOID c) { }
static MS BOOLEAN bus_traduce(PVOID c, FISICA f, ULONG n, ULONG *espacio, FISICA *traducida) { *traducida = f; return 1; }
static MS PVOID bus_dma(PVOID c, PVOID desc, ULONG *n) { wd_di("nt: el driver pide el adaptador de DMA del bus: no lo hay"); return NULL; }
/* (el «contexto» de la interfaz es el aparato del bus al que se le pidió: nulo o el de la tarjeta, la tarjeta; si no, uno de los otros) */
static MS ULONG bus_pon(PVOID c, ULONG clase, PVOID b, ULONG despl, ULONG n)
{
    if (otro_de(c)) { wd_di("nt: el driver quiere escribir en la configuración PCI de otro aparato del bus (registro %Xh): no se le deja", despl); return 0; }
    return clase == 0 && !maq->conf_pon(despl, b, n) ? n : 0;
}
static MS ULONG bus_lee(PVOID c, ULONG clase, PVOID b, ULONG despl, ULONG n)
{
    struct otro_pci *o = otro_de(c);
    if (wd_charla >= 2) wd_di("nt: el driver lee por la interfaz del bus la configuración de %s (clase %u, registro %Xh, %u octetos)", o ? "otro aparato" : "su tarjeta", clase, despl, n);
    if (o) return clase == 0 && !maq_pci_lee(o->bus, o->df, despl, b, n) ? n : 0;
    return clase == 0 && !maq->conf_lee(despl, b, n) ? n : 0;
}
static NTSTATUS pnp(PVOID aparato, unsigned char *irp, unsigned char *piso)
{
    unsigned abus, adf; donde_pci(aparato, &abus, &adf); struct otro_pci *otro = otro_de(aparato);
    UCHAR menor = piso[1]; PVOID a1, a3; memcpy(&a1, piso + 8, 8); memcpy(&a3, piso + 0x18, 8);
    ULONG_PTR info = 0; NTSTATUS r;
    switch (menor) {
    case 0x08: {                                                                          /* ¿tiene esta interfaz? (QUERY_INTERFACE) */
        static const unsigned char bus_estandar[16] = { 0x80, 0x82, 0x6B, 0x49, 0x25, 0x6F, 0xD0, 0x11, 0xBE, 0xAF, 0x08, 0x00, 0x2B, 0xE2, 0x09, 0x2F };
        const unsigned char *g = a1; USHORT tam; memcpy(&tam, piso + 0x10, 2);
        if (g && !memcmp(g, bus_estandar, 16) && a3 && tam >= 0x40) {
            unsigned char *o = a3; USHORT t = 0x40, v = 1; PVOID f[6] = { (PVOID)bus_ref, (PVOID)bus_ref, (PVOID)bus_traduce, (PVOID)bus_dma, (PVOID)bus_pon, (PVOID)bus_lee };
            memset(o, 0, 0x40); memcpy(o, &t, 2); memcpy(o + 2, &v, 2); memcpy(o + 0x10, f, sizeof f);
            PVOID ctx = otro ? (PVOID)otro : (PVOID)dx_pdo; memcpy(o + 8, &ctx, 8);        /* el contexto: el aparato del bus al que se le pidió */
            wd_traza("nt: el driver pide al bus su interfaz de siempre (leer y escribir la configuración PCI): se le da");
            r = STATUS_SUCCESS; break;
        }
        if (g) wd_di("nt: el driver pide al bus la interfaz {%02x%02x%02x%02x-%02x%02x-%02x%02x-...}: no la hay", g[3], g[2], g[1], g[0], g[5], g[4], g[7], g[6]);
        return STATUS_NOT_SUPPORTED; }
    case 0x09: {                                                                          /* lo que sabe hacer el aparato (QUERY_CAPABILITIES) */
        unsigned char *c = a1; if (!c) return STATUS_INVALID_PARAMETER;
        ULONG dir = 0, uno = 1, cuatro = 4, sin = 0xFFFFFFFF;                             /* (la dirección: aparato << 16 | función; lo pone ntio_pci) */
        dir = (adf >> 3) << 16 | (adf & 7);
        memcpy(c + 8, &dir, 4); memcpy(c + 0xC, &sin, 4);
        for (int k = 0; k < 7; k++) memcpy(c + 0x10 + 4 * k, k == 1 ? &uno : &cuatro, 4); /* encendido: D0; lo demás: D3 */
        r = STATUS_SUCCESS; break; }
    case 0x0F: case 0x10: {                                                               /* leer o escribir la configuración (READ_CONFIG, WRITE_CONFIG) */
        ULONG cual, despl, n; PVOID b; memcpy(&cual, piso + 8, 4); memcpy(&b, piso + 0x10, 8); memcpy(&despl, piso + 0x18, 4); memcpy(&n, piso + 0x20, 4);
        if (cual != 0 || !b) return STATUS_NOT_SUPPORTED;
        if (otro) { if (menor != 0x0F || maq_pci_lee(abus, adf, despl, b, n)) return STATUS_UNSUCCESSFUL; }
        else if (menor == 0x0F ? maq->conf_lee(despl, b, n) : maq->conf_pon(despl, b, n)) return STATUS_UNSUCCESSFUL;
        info = n; r = STATUS_SUCCESS; break; }
    case 0x15: {                                                                          /* en qué bus está (QUERY_BUS_INFORMATION) */
        static const unsigned char guid_pci[16] = { 0xB0, 0xDF, 0xEB, 0xC8, 0x10, 0xB5, 0xD0, 0x11, 0x80, 0xE5, 0x00, 0xA0, 0xC9, 0x25, 0x42, 0xE3 };
        unsigned char *o = ar_pide(24, 16, 0); if (!o) return STATUS_NO_MEMORY;
        ULONG cinco = 5; memcpy(o, guid_pci, 16); memcpy(o + 16, &cinco, 4); memcpy(o + 20, &abus, 4);
        info = (ULONG_PTR)o; r = STATUS_SUCCESS; break; }
    default:
        wd_di("nt: el driver manda al bus un pedido del PnP (el n.º %Xh) que no se atiende todavía", menor);
        return STATUS_NOT_SUPPORTED;
    }
    memcpy(irp + 0x38, &info, 8);
    return r;
}
static MS NTSTATUS IofCallDriver(PVOID aparato, unsigned char *irp)
{
    /* un piso más abajo, y para este aparato */
    unsigned char *piso; memcpy(&piso, irp + 0xB8, 8); piso -= PISO; memcpy(irp + 0xB8, &piso, 8); irp[0x43]--;
    memcpy(piso + 0x28, &aparato, 8);
    UCHAR mayor = piso[0]; NTSTATUS r = STATUS_NOT_SUPPORTED; ULONG_PTR puesto = 0;
    if (aparato == (PVOID)dx_fdo) aparato = dx_pdo;                                     /* lo del aparato de función baja al del bus */
    if (aparato == dxg_aparato && (mayor == 0x0E || mayor == 0x0F)) {
        ULONG codigo, cabe; PVOID sal; memcpy(&codigo, piso + 0x18, 4); memcpy(&cabe, piso + 8, 4); memcpy(&sal, irp + 0x70, 8);
        r = dx_control(codigo, sal, cabe, &puesto); memcpy(irp + 0x38, &puesto, 8);
    } else if ((aparato == dx_pdo || otro_de(aparato)) && mayor == 0x1B) r = pnp(aparato, irp, piso);
    else if ((aparato == dx_pdo || otro_de(aparato) || !aparato) && (mayor == 0x0E || mayor == 0x0F)) {
        unsigned abus = 0xFF, adf = 0xFF; if (aparato) donde_pci(aparato, &abus, &adf);
        /* un pedido de control al bus: lo normal, un método de ACPI de la tarjeta (IOCTL_ACPI_EVAL_METHOD y los
         * suyos: la firma «AeiB», el nombre del método en 4 letras y sus argumentos) o sus hijos: a ntacpi.c */
        ULONG codigo, nent; unsigned char *ent; memcpy(&codigo, piso + 0x18, 4); memcpy(&nent, piso + 0x10, 4); memcpy(&ent, irp + 0x18, 8);
        if ((codigo >> 16) == 0x32 && ent && nent >= 8) {
            /* a ACPI (ntacpi.c): si el pedido es para la tarjeta, por el núcleo; para otro aparato, «no está» */
            ULONG cabe; memcpy(&cabe, piso + 8, 4);
            if (aparato && aparato != dx_pdo) {
                static int dicho;
                if (!dicho++) wd_di("nt: el driver pide a ACPI algo de otro aparato (%02X:%02X.%X, pedido %Xh): se le dice que no está", abus, adf >> 3, adf & 7, codigo);
                r = STATUS_OBJECT_NAME_NOT_FOUND;
            } else {
                /* (pedidos «con búfer»: la respuesta va a la SALIDA del driver, irp+70h, no a su entrada; un pedido
                 * hecho a mano, sin salida aparte, lleva las dos cosas en la misma memoria) */
                unsigned char *sal; memcpy(&sal, irp + 0x70, 8);
                char por[96]; snprintf(por, sizeof por, "IoCallDriver a %s", !aparato ? "un aparato NULO" : nt_cual(aparato));
                r = nt_acpi_pedido(codigo, ent, nent, sal ? sal : ent, cabe, &puesto, por); memcpy(irp + 0x38, &puesto, 8);
            }
        } else { wd_di("nt: el driver manda al bus el pedido de control %Xh (%u octetos): no se atiende", codigo, nent); r = STATUS_NOT_SUPPORTED; }
    }
    else if (aparato == dx_pdo && mayor == 0x16) { wd_di("nt: el driver manda al bus un pedido de energía (el n.º %Xh): se le da por hecho", piso[1]); r = STATUS_SUCCESS; }
    else {
        ULONG codigo = 0; memcpy(&codigo, piso + 0x18, 4); USHORT tipo = 0; if (aparato) memcpy(&tipo, aparato, 2);
        PVOID suyo = NULL; if (aparato && tipo == 3) memcpy(&suyo, (unsigned char *)aparato + 8, 8);
        wd_di("nt: el driver manda un pedido de E/S de la clase %Xh (n.º %Xh, código %Xh) a un aparato que no lo atiende (%s)", mayor, piso[1], codigo,
              !aparato ? "ninguno" : tipo != 3 ? "no es un aparato" : suyo == (PVOID)dx_objeto_driver ? "uno de los suyos" : "de otro driver");
    }
    if (r != STATUS_NOT_SUPPORTED || mayor != 0x1B) memcpy(irp + 0x30, &r, 4); else memcpy(&r, irp + 0x30, 4);   /* (lo que no se atiende del PnP: se queda con lo que traía) */
    /* acabado: la rutina del driver, si la puso para este caso; luego, su resultado y su suceso */
    MS NTSTATUS (*al_acabar)(PVOID, PVOID, PVOID); PVOID ctx; memcpy(&al_acabar, piso + 0x38, 8); memcpy(&ctx, piso + 0x40, 8);
    UCHAR control = piso[3];
    if (al_acabar && ((NT_BIEN(r) && (control & 0x40)) || (!NT_BIEN(r) && (control & 0x80)))) {
        if (al_acabar(aparato, irp, ctx) == (NTSTATUS)0xC0000016) return r;              /* «aún no he acabado con él»: se lo queda el driver */
    }
    IO_STATUS_BLOCK *e; KEVENT *suceso; memcpy(&e, irp + 0x48, 8); memcpy(&suceso, irp + 0x50, 8);
    if (e) { e->Status = r; memcpy(&e->Information, irp + 0x38, 8); }
    if (suceso) KeSetEvent(suceso, 0, 0);
    ar_suelta(irp);
    return r;
}

/* ---- las de compromiso ---- */
#define BIEN(n) static MS NTSTATUS n(void) { nt_una_vez(#n); return STATUS_SUCCESS; }
#define NADA(n) static MS void n(void) { nt_una_vez(#n); }
#define DA(n, tipo, v) static MS tipo n(void) { nt_una_vez(#n); return v; }
/* el aviso de sucesos de Windows (ETW) y los avisos del registro: no hay quien los oiga */
static MS NTSTATUS EtwRegister(PVOID g, PVOID f, PVOID ctx, ULONGLONG *asa) { *asa = 1; return STATUS_SUCCESS; }
BIEN(EtwSetInformation) BIEN(EtwUnregister)
/* lo que el driver manda al registro de sucesos de Windows: no hay quien lo guarde, pero con «charla=2» se dice lo
 * que lleve de texto (es lo que el driver cuenta de sí mismo: sus avisos y sus errores) */
struct etw_dato { const unsigned char *p; ULONG n; ULONG r_; };
static void etw_dice(const unsigned char *desc, ULONG cuantos, const struct etw_dato *d)
{
    if (wd_charla < 2 || !d) return;
    char l[700]; size_t k = 0; unsigned id = desc ? desc[0] | desc[1] << 8 : 0, nivel = desc ? desc[4] : 0;
    for (ULONG i = 0; i < cuantos && i < 24 && k < 600; i++) {
        const unsigned char *p = d[i].p; ULONG n = d[i].n;
        if (!p || !n || n > 4096) continue;
        ULONG a = 0; while (a < n && p[a] >= 0x20 && p[a] < 0x7F) a++;                 /* ¿texto estrecho? */
        ULONG w = 0; while (w + 1 < n && p[w] >= 0x20 && p[w] < 0x7F && p[w + 1] == 0) w += 2;   /* ¿o ancho? */
        if (a >= 4 && (a == n || p[a] == 0)) k += (size_t)snprintf(l + k, sizeof l - k, " «%.*s»", (int)(a > 200 ? 200 : a), (const char *)p);
        else if (w >= 8) { k += (size_t)snprintf(l + k, sizeof l - k, " «"); for (ULONG q = 0; q < w && q < 400 && k < 640; q += 2) l[k++] = (char)p[q]; k += (size_t)snprintf(l + k, sizeof l - k, "»"); }
        else if (n == 4) { ULONG v; memcpy(&v, p, 4); k += (size_t)snprintf(l + k, sizeof l - k, " %Xh", v); }
        else if (n == 8) { unsigned long long v; memcpy(&v, p, 8); k += (size_t)snprintf(l + k, sizeof l - k, " %llXh", v); }
        else if (n <= 2) k += (size_t)snprintf(l + k, sizeof l - k, " %u", n == 1 ? p[0] : p[0] | p[1] << 8);
        else k += (size_t)snprintf(l + k, sizeof l - k, " (%u octetos)", n);
    }
    l[k] = 0;
    wd_di("  [driver, suceso %u de nivel %u]%s", id, nivel, l);
}
static MS NTSTATUS EtwWrite(ULONGLONG asa, const unsigned char *desc, PVOID actividad, ULONG cuantos, const struct etw_dato *d)
{ nt_una_vez("EtwWrite"); etw_dice(desc, cuantos, d); return STATUS_SUCCESS; }
static MS NTSTATUS EtwWriteTransfer(ULONGLONG asa, const unsigned char *desc, PVOID actividad, PVOID otra, ULONG cuantos, const struct etw_dato *d)
{ nt_una_vez("EtwWriteTransfer"); etw_dice(desc, cuantos, d); return STATUS_SUCCESS; }
static MS NTSTATUS CmRegisterCallbackEx(PVOID f, PVOID altura, PVOID driver, PVOID ctx, LONGLONG *galleta, PVOID r) { nt_una_vez("CmRegisterCallbackEx"); *galleta = 1; return STATUS_SUCCESS; }
BIEN(CmUnRegisterCallback)
/* los objetos «de aviso» entre drivers (\Callback\...): no hay otros drivers */
static char aviso_objeto[64];
static MS NTSTATUS ExCreateCallback(PVOID *o, PVOID a, BOOLEAN crea, BOOLEAN varios) { nt_una_vez("ExCreateCallback"); *o = aviso_objeto; return STATUS_SUCCESS; }
DA(ExRegisterCallback, PVOID, aviso_objeto) NADA(ExUnregisterCallback)
BIEN(FsRtlRegisterFileSystemFilterCallbacks)
/* el «cerrojo de quitar» y el registro de errores */
static MS void IoInitializeRemoveLockEx(PVOID c, ULONG marca, ULONG minutos, ULONG tope, ULONG n) { memset(c, 0, n < 0x20 ? n : 0x20); }
static MS NTSTATUS IoAcquireRemoveLockEx(PVOID c, PVOID marca, const char *arch, ULONG linea, ULONG n) { return STATUS_SUCCESS; }
static MS void IoReleaseRemoveLockEx(PVOID c, PVOID marca, ULONG n) { }
static MS void IoReleaseRemoveLockAndWaitEx(PVOID c, PVOID marca, ULONG n) { }
DA(IoAllocateErrorLogEntry, PVOID, NULL) NADA(IoWriteErrorLogEntry)
DA(IoForwardIrpSynchronously, BOOLEAN, 0) NADA(IofCompleteRequest)
NADA(IoInvalidateDeviceRelations) NADA(IoRequestDeviceEject)
BIEN(IoSetDeviceInterfaceState)
static char pnp_aviso[64];
static MS NTSTATUS IoRegisterPlugPlayNotification(int clase, ULONG fl, PVOID d, PVOID driver, PVOID f, PVOID ctx, PVOID *asa) { nt_una_vez("IoRegisterPlugPlayNotification"); *asa = pnp_aviso; return STATUS_SUCCESS; }
BIEN(IoUnregisterPlugPlayNotification) BIEN(IoUnregisterPlugPlayNotificationEx)
DA(KdRefreshDebuggerNotPresent, BOOLEAN, 1) DA(KeRegisterBugCheckReasonCallback, BOOLEAN, 1) DA(KeDeregisterBugCheckReasonCallback, BOOLEAN, 1)
DA(KeInvalidateAllCaches, BOOLEAN, 1) NADA(KeInitializeApc) DA(KeInsertQueueApc, BOOLEAN, 0) NADA(KeStackAttachProcess) NADA(KeUnstackDetachProcess)
/* la energía: se le dice que sí a todo; el pedido de cambiar de estado se da por cumplido */
static char po_asa[64];
static MS NTSTATUS PoRegisterPowerSettingCallback(PVOID a, PVOID guid, PVOID f, PVOID ctx, PVOID *asa) { nt_una_vez("PoRegisterPowerSettingCallback"); if (asa) *asa = po_asa; return STATUS_SUCCESS; }
BIEN(PoUnregisterPowerSettingCallback)
static MS ULONG PoSetPowerState(PVOID a, int clase, ULONG estado) { return estado; }
static MS NTSTATUS PoRequestPowerIrp(PVOID a, UCHAR menor, ULONG estado, MS void (*al_acabar)(PVOID, UCHAR, ULONG, PVOID, IO_STATUS_BLOCK *), PVOID ctx, PVOID *irp)
{
    nt_una_vez("PoRequestPowerIrp");
    IO_STATUS_BLOCK e = { { STATUS_SUCCESS }, 0 };
    if (irp) *irp = NULL;
    if (al_acabar) al_acabar(a, menor, estado, ctx, &e);
    return STATUS_PENDING;
}
static MS NTSTATUS ZwPowerInformation(int nivel, PVOID ent, ULONG nent, PVOID sal, ULONG nsal) { wd_traza("nt: ZwPowerInformation(%d): no se sabe", nivel); return STATUS_NOT_SUPPORTED; }
/* los procesos y sus avisos: aquí no hay más proceso que el de mentira */
BIEN(PsSetCreateProcessNotifyRoutineEx) BIEN(PsSetCreateThreadNotifyRoutine) BIEN(PsRemoveCreateThreadNotifyRoutine)
BIEN(PsSetLoadImageNotifyRoutine) BIEN(PsRemoveLoadImageNotifyRoutine)
BIEN(PsChargePoolQuota) NADA(PsReturnPoolQuota)
static char ficha[64];
DA(PsReferencePrimaryToken, PVOID, ficha) NADA(PsDereferencePrimaryToken) NADA(PsDereferenceImpersonationToken)
static MS PVOID PsReferenceImpersonationToken(PVOID h, BOOLEAN *copia, BOOLEAN *solo, int *nivel) { return NULL; }
DA(ZwOpenProcess, NTSTATUS, (NTSTATUS)0xC0000022) DA(ZwOpenProcessTokenEx, NTSTATUS, (NTSTATUS)0xC0000022)
DA(ZwQueryInformationProcess, NTSTATUS, (NTSTATUS)0xC0000022) DA(ZwQueryInformationToken, NTSTATUS, (NTSTATUS)0xC0000022)
BIEN(ZwSetSecurityObject)
/* (por su nombre) las pide el driver con MmGetSystemRoutineAddress: IoCreateDeviceSecure es IoCreateDevice con quién puede
 * abrir el aparato (aquí no lo abre nadie más que nosotros: se apunta y ya); IoValidateDeviceIoControlAccess mira si quien manda
 * un pedido de control tiene permiso (los nuestros, sí) */
static MS NTSTATUS IoCreateDeviceSecure(PVOID driver, ULONG n_ext, UNICODE_STRING *nombre, ULONG tipo, ULONG rasgos, BOOLEAN exclusivo, UNICODE_STRING *sddl, const void *clase, PVOID *aparato)
{
    char q[120] = ""; if (sddl) de_u(q, sizeof q, sddl);
    wd_traza("nt: IoCreateDeviceSecure (permisos «%s»)", q);
    return IoCreateDevice(driver, n_ext, nombre, tipo, rasgos, exclusivo, aparato);
}
static MS NTSTATUS IoValidateDeviceIoControlAccess(PVOID irp, ULONG acceso) { return STATUS_SUCCESS; }
/* la memoria física por un «archivo» (\Device\PhysicalMemory), los enlaces y los pedidos a otros aparatos: no */
static MS NTSTATUS ZwOpenSection(HANDLE *h, ULONG acceso, ATRIBUTOS *a)
{ char r[200] = ""; if (a && a->ObjectName) de_u(r, sizeof r, a->ObjectName); wd_di("nt: el driver quiere abrir la sección «%s»: no se le deja", r); return (NTSTATUS)0xC0000022; }
DA(ZwCreateSection, NTSTATUS, (NTSTATUS)0xC0000022) DA(ZwMapViewOfSection, NTSTATUS, (NTSTATUS)0xC0000022) BIEN(ZwUnmapViewOfSection)
static MS NTSTATUS ZwOpenSymbolicLinkObject(HANDLE *h, ULONG acceso, ATRIBUTOS *a)
{ char r[200] = ""; if (a && a->ObjectName) de_u(r, sizeof r, a->ObjectName); wd_traza("nt: enlace «%s»: no está", r); return STATUS_OBJECT_NAME_NOT_FOUND; }
DA(ZwQuerySymbolicLinkObject, NTSTATUS, STATUS_OBJECT_NAME_NOT_FOUND) DA(ZwDeviceIoControlFile, NTSTATUS, STATUS_NOT_SUPPORTED)
DA(RtlVolumeDeviceToDosName, NTSTATUS, STATUS_NOT_SUPPORTED)
/* el registro de módulos de red de Windows (NETIO.SYS): no hay red para el driver */
static char nmr_asa[64];
static MS NTSTATUS NmrRegisterProvider(PVOID rasgos, PVOID ctx, PVOID *asa) { nt_una_vez("NmrRegisterProvider"); *asa = nmr_asa; return STATUS_SUCCESS; }
BIEN(NmrDeregisterProvider) BIEN(NmrWaitForProviderDeregisterComplete) NADA(NmrProviderDetachClientComplete)

#define F(x) { #x, (void *)x, 0, NULL }
#define K(x) { #x, (void *)x, 1, NULL }
#define N(x) { #x, (void *)x, 1, "netio.sys" }
const struct exporta ntio_tabla[] = {
    F(ExAllocatePoolWithQuotaTag), F(MmAllocateContiguousMemorySpecifyCache), F(MmFreeContiguousMemorySpecifyCache), F(MmAllocateNonCachedMemory),
    F(MmFreeNonCachedMemory), F(MmMapIoSpaceEx), F(MmAllocatePagesForMdlEx), F(MmFreePagesFromMdl), F(MmMapLockedPagesSpecifyCache),
    K(MmMapLockedPagesWithReservedMapping), F(MmUnmapLockedPages), F(MmUnmapReservedMapping), K(MmAllocateMappingAddress), F(MmFreeMappingAddress),
    F(MmGetPhysicalMemoryRanges), F(MmLockPagableDataSection), F(MmLockPagableSectionByHandle), F(MmUnlockPagableImageSection),
    F(ProbeForRead), F(ProbeForWrite), { "MmHighestUserAddress", &mm_tope_usuario, 0, NULL }, { "MmUserProbeAddress", &mm_tope_sonda, 0, NULL },
    F(ZwAllocateVirtualMemory), F(ZwFreeVirtualMemory),
    F(IoCreateDevice), F(IoDeleteDevice), F(IoAttachDeviceToDeviceStack), F(IoDetachDevice), F(IoGetAttachedDeviceReference), F(IoGetDeviceAttachmentBaseRef),
    F(IoCreateSymbolicLink), F(IoDeleteSymbolicLink), F(IoCreateSynchronizationEvent), F(IoEnumerateDeviceObjectList), F(IoGetDeviceProperty),
    F(IoGetDeviceInterfaces), F(IoRegisterDeviceInterface), F(IoQueryFullDriverPath),
    { "ExEventObjectType", &tipo_suceso, 1, NULL }, { "IoDeviceObjectType", &tipo_aparato, 1, NULL }, { "PsThreadType", &tipo_hilo, 1, NULL },
    F(HalGetBusDataByOffset), F(HalSetBusDataByOffset),
    F(ZwCreateFile), F(ZwOpenFile), F(ZwReadFile), K(ZwWriteFile), F(ZwQueryInformationFile),
    F(ZwQuerySystemInformation), K(IoWMIOpenBlock), K(IoWMIExecuteMethod), K(IoWMISetNotificationCallback), K(IoWMIQueryAllData), F(PsGetCurrentProcessId), F(PsGetCurrentThreadId), F(IoGetCurrentProcess), F(PsGetProcessId),
    F(PsGetProcessCreateTimeQuadPart), F(PsLookupProcessByProcessId), F(KeQueryPriorityThread), F(ObOpenObjectByPointer), F(ObDereferenceObjectDeferDelete),
    F(IoConnectInterruptEx), F(IoDisconnectInterruptEx),
    K(EtwRegister), K(EtwSetInformation), K(EtwUnregister), K(EtwWrite), K(EtwWriteTransfer), K(CmRegisterCallbackEx), K(CmUnRegisterCallback),
    K(ExCreateCallback), K(ExRegisterCallback), K(ExUnregisterCallback), K(FsRtlRegisterFileSystemFilterCallbacks),
    K(IoInitializeRemoveLockEx), K(IoAcquireRemoveLockEx), K(IoReleaseRemoveLockEx), K(IoReleaseRemoveLockAndWaitEx),
    K(IoAllocateErrorLogEntry), K(IoWriteErrorLogEntry), K(IoForwardIrpSynchronously), K(IofCompleteRequest),
    F(IoBuildSynchronousFsdRequest), F(IoBuildDeviceIoControlRequest), F(IofCallDriver),
    K(IoInvalidateDeviceRelations), K(IoRequestDeviceEject), K(IoSetDeviceInterfaceState), K(IoRegisterPlugPlayNotification),
    K(IoUnregisterPlugPlayNotification), K(IoUnregisterPlugPlayNotificationEx),
    K(KdRefreshDebuggerNotPresent), K(KeRegisterBugCheckReasonCallback), K(KeDeregisterBugCheckReasonCallback), K(KeInvalidateAllCaches),
    K(KeInitializeApc), K(KeInsertQueueApc), K(KeStackAttachProcess), K(KeUnstackDetachProcess),
    K(PoRegisterPowerSettingCallback), K(PoUnregisterPowerSettingCallback), K(PoSetPowerState), K(PoRequestPowerIrp), K(ZwPowerInformation),
    K(PsSetCreateProcessNotifyRoutineEx), K(PsSetCreateThreadNotifyRoutine), K(PsRemoveCreateThreadNotifyRoutine), K(PsSetLoadImageNotifyRoutine),
    K(PsRemoveLoadImageNotifyRoutine), K(PsChargePoolQuota), K(PsReturnPoolQuota), K(PsReferencePrimaryToken), K(PsDereferencePrimaryToken),
    K(PsDereferenceImpersonationToken), K(PsReferenceImpersonationToken), K(ZwOpenProcess), K(ZwOpenProcessTokenEx), K(ZwQueryInformationProcess),
    K(ZwQueryInformationToken), K(ZwSetSecurityObject), F(IoCreateDeviceSecure), F(IoValidateDeviceIoControlAccess),
    K(ZwOpenSection), K(ZwCreateSection), K(ZwMapViewOfSection), K(ZwUnmapViewOfSection), K(ZwOpenSymbolicLinkObject), K(ZwQuerySymbolicLinkObject),
    K(ZwDeviceIoControlFile), K(RtlVolumeDeviceToDosName),
    N(NmrRegisterProvider), N(NmrDeregisterProvider), N(NmrWaitForProviderDeregisterComplete), N(NmrProviderDetachClientComplete),
};
const int ntio_n = (int)(sizeof ntio_tabla / sizeof ntio_tabla[0]);
void ntio_inicia(void)
{
    hora_arranque = nt_ahora_1601();
    if (!nt_proceso) { nt_proceso = mmap(NULL, 0x2000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (nt_proceso == MAP_FAILED) nt_proceso = NULL; }
    if (nt_proceso) { nt_proceso[0] = 3; nt_proceso[2] = 0x50; nt_vigila(nt_proceso, 0x2000, "el proceso (EPROCESS)"); }   /* la cabecera de un objeto «proceso» */
}
