/* =============================================================================
 *  descarga.c - NAVEGA.BIN, el Navegador de Hispa-Pentium: las descargas
 *  (gui_download_table de NetSurf). Lo que no se puede enseñar (un .ZIP, un
 *  .PDF, lo que el servidor manda como «attachment») va a la carpeta de las
 *  descargas (la del usuario, Mis documentos\Descargas; sin usuarios,
 *  C:\DESCARGA; o la de «Descargas=» en NAVEGA.INI), y lo de «Guardar enlace
 *  como...», adonde se haya elegido. (MENÚ-IMAGEN, 22/12/2026) Con su nombre
 *  largo saneado (dsc_nombre_seguro del motor de las descargas: sin carpetas,
 *  sin letras que no valen, sin los nombres del DOS): «Informe anual
 *  2026.zip», y si ya hay uno, «Informe anual 2026 (2).zip». Antes, 8+3 (el
 *  disco no hacía nombres largos hasta la 0.8.18).
 *  (MOTOR) Lo grande (más de «MotorDesde=» MB, 16 de serie) se deja al motor
 *  de las descargas (descargas/motor.c y DESCARGA.BIN /TRABAJO=): sigue
 *  aunque se cierre el Navegador, se puede pausar y reanudar, y se reintenta
 *  si se corta la red. La línea de estado dice lo que lleva y, al acabar,
 *  dónde está. Nada de lo bajado se ejecuta nunca.
 *  (GESTOR, 22/12/2026) Si está Descargas, el gestor de descargas
 *  (GESTDESC.BIN), lo grande va a su lista en vez de al motor suelto
 *  (dsc_al_gestor: si el gestor no está abierto, se abre); sin él, como antes.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "utils/errors.h"
#include "utils/nsurl.h"
#include "utils/utf8.h"
#include "netsurf/download.h"
#include "desktop/download.h"

#include "pentium.h"
#include "../hispac/letra_sistema.h"    /* (AUDITORÍA 0.8.28) la letra del sistema, la 43 */
#include "frontal.h"
#include "../descargas/motor.h"
char *http_galleta_de_url(const char *url);   /* (MOTOR) w32/navega/http.c */
int frontal_pregunta;
unsigned frontal_pregunta_t;
unsigned frontal_motor_desde = 16;

int __attribute__((stdcall)) CreateDirectoryA(const char *, void *);
uint32_t __attribute__((stdcall)) GetFileAttributesA(const char *);
int __attribute__((stdcall)) DeleteFileA(const char *);

struct gui_download_window {
  FILE *f;
  char ruta[300];
  char nombre[220];
  unsigned long long total, hecho;
  uint32_t t_ult;
};

static void kb(char *d, size_t cabe, unsigned long long n)
{
  if (n < 1024 * 1024) snprintf(d, cabe, "%u KB", (unsigned)((n + 1023) / 1024));
  else snprintf(d, cabe, "%u,%u MB", (unsigned)(n >> 20), (unsigned)((n & 0xFFFFF) * 10 >> 20));
}

/* (MOTOR) lo grande, al motor de las descargas: 1 si se lo ha quedado */
static int al_motor(struct download_context *ctx, const char *ruta437, unsigned long long total)
{
  nsurl *u = download_context_get_url(ctx);
  char r8[600], t[700], *gal;
  unsigned max;
  int k;
  if (!u || !frontal_motor_desde || total <= (unsigned long long)frontal_motor_desde << 20) return 0;
  /* lo que se deja bajar: lo que dice el servidor y un poco más (no más de 4 GB) */
  max = total >= 0xF0000000ull ? 0xFFFFFFFFu : (unsigned)(total + (total >> 4) + 65536);
  dsc_437_a_utf8(ruta437, r8, sizeof r8);
  gal = http_galleta_de_url(nsurl_access(u));
  /* (GESTOR) con el gestor de descargas instalado, a su lista (si no está
   * abierto, se abre): allí se ve, se pausa, se reintenta y sigue al volver
   * a abrirlo. Sin él (o si no se puede), al motor, suelta, como antes */
  k = dsc_al_gestor(nsurl_access(u), r8, NULL, max, gal, NULL, NULL);
  if (k >= 0) {
    free(gal);
    snprintf(t, sizeof t, "Es grande: la descarga de %s va al gestor de descargas (Descargas).", r8);
    frontal_aviso_estado(t);
    pent_serie("navega: descarga: al gestor %s -> %s (%u octetos)", nsurl_access(u), ruta437, (unsigned)total);
    return 1;
  }
  k = dsc_nueva(nsurl_access(u), r8, max, gal, DSC_ESCUDO);
  free(gal);
  if (k < 0 || dsc_suelta(k) != 0) {
    pent_serie("navega: descarga: el motor no la quiere (%s): la sigue el Navegador", k < 0 ? dsc_ultimo_error() : "no arranca");
    if (k >= 0) dsc_olvida(k);
    return 0;
  }
  dsc_olvida(k);                /* (la sigue DESCARGA suelta: su trabajo se queda en la carpeta del motor) */
  snprintf(t, sizeof t, "Es grande: la descarga de %s la sigue el motor de las descargas (aunque se cierre el Navegador).", r8);
  frontal_aviso_estado(t);
  pent_serie("navega: descarga: al motor %s -> %s (%u octetos)", nsurl_access(u), ruta437, (unsigned)total);
  return 1;
}
static struct gui_download_window *d_crea(struct download_context *ctx, struct gui_window *padre)
{
  struct gui_download_window *d = calloc(1, sizeof *d);
  const char *n = download_context_get_filename(ctx);
  char t[700], n8[260], r8[600], *b;
  (void)padre;
  if (!d) return NULL;
  if (frontal_pregunta && (int)(pent_tics() - frontal_pregunta_t) < 30 * (int)pent_hz()) {
    /* (MENÚ-IMAGEN) «Guardar enlace como...»: dónde, con el nombre que da el
     * servidor (Content-Disposition) o el de la dirección (NetSurf). Mientras
     * se elige, no se baja nada (la red espera) */
    char p8[260];
    const char *ext;
    frontal_pregunta = 0;
    snprintf(p8, sizeof p8, "%s", n && n[0] ? n : "descarga");
    if (!strchr(p8, '.') && (ext = dsc_ext_de_tipo(download_context_get_mime_type(ctx))))
      snprintf(p8 + strlen(p8), sizeof p8 - strlen(p8), ".%s", ext);
    if (!frontal_guardar_como("Guardar enlace como", p8, d->ruta, sizeof d->ruta)) {
      frontal_aviso_estado("No se ha guardado el enlace.");
      free(d);
      return NULL;                      /* (NetSurf deja de bajarlo) */
    }
  } else {
    frontal_pregunta = 0;
    /* a la carpeta de las descargas, con su nombre (saneado) y sin pisar otro */
    const char *ext;
    dsc_nombre_seguro(n && n[0] ? n : "descarga", n8, sizeof n8);
    if (!strchr(n8, '.') && (ext = dsc_ext_de_tipo(download_context_get_mime_type(ctx))))
      snprintf(n8 + strlen(n8), sizeof n8 - strlen(n8), ".%s", ext);
    CreateDirectoryA(frontal_descargas, NULL);
    dsc_437_a_utf8(frontal_descargas, r8, sizeof r8);
    snprintf(r8 + strlen(r8), sizeof r8 - strlen(r8), "\\%s", n8);
    if (dsc_unico(r8, sizeof r8) != 0 || dsc_utf8_a_437(r8, d->ruta, sizeof d->ruta) < 0) {
      frontal_aviso_estado("No se puede guardar la descarga: ya hay demasiados archivos con ese nombre.");
      free(d);
      return NULL;
    }
  }
  b = strrchr(d->ruta, '\\');
  dsc_437_a_utf8(b ? b + 1 : d->ruta, d->nombre, sizeof d->nombre);
  d->total = download_context_get_total_length(ctx);
  if (al_motor(ctx, d->ruta, d->total)) { free(d); return NULL; }   /* (NetSurf deja de bajarla) */
  d->f = fopen(d->ruta, "wb");
  if (!d->f) {
    dsc_437_a_utf8(d->ruta, r8, sizeof r8);
    snprintf(t, sizeof t, "No se puede guardar la descarga en %s.", r8);
    frontal_aviso_estado(t);
    pent_serie("navega: descarga: no se puede crear %s", d->ruta);
    free(d);
    return NULL;
  }
  d->t_ult = pent_tics();
  snprintf(t, sizeof t, "Descargando %s\xe2\x80\xa6", d->nombre);
  frontal_aviso_estado(t);
  {
    char n4[256];                     /* (pent_serie escribe en la 437: el nombre de NetSurf es UTF-8) */
    dsc_utf8_a_437(n ? n : "", n4, sizeof n4);
    pent_serie("navega: descarga: %s -> %s", n4, d->ruta);
  }
  return d;
}
static nserror d_datos(struct gui_download_window *d, const char *datos, unsigned int n)
{
  if (fwrite(datos, 1, n, d->f) != n) return NSERROR_SAVE_FAILED;
  d->hecho += n;
  if ((int)(pent_tics() - d->t_ult) > (int)pent_hz() / 2) {
    char t[300], a[32], b[32];
    d->t_ult = pent_tics();
    kb(a, sizeof a, d->hecho);
    if (d->total) { kb(b, sizeof b, d->total); snprintf(t, sizeof t, "Descargando %s: %s de %s", d->nombre, a, b); }
    else snprintf(t, sizeof t, "Descargando %s: %s", d->nombre, a);
    frontal_aviso_estado(t);
  }
  return NSERROR_OK;
}
static void d_error(struct gui_download_window *d, const char *m)
{
  char t[400];
  if (d->f) fclose(d->f);
  d->f = NULL;
  DeleteFileA(d->ruta);
  snprintf(t, sizeof t, "No se ha podido descargar %s: %s", d->nombre, m ? m : "");
  frontal_aviso_estado(t);
  pent_serie("navega: descarga: error %s", m ? m : "");
}
/* (ESCUDO) lo descargado, al antivirus (ESCUDO.BIN /DESCARGA: solo dice
 * algo si encuentra un virus; docs/PENTIUM.md, «Escudo»).
 * (AUDITORÍA 0.8.28, N1) SIEMPRE el Escudo del SISTEMA: antes se buscaba en
 * la unidad de la carpeta de descargas (una memoria USB podía traer su
 * propio ESCUDO.BIN, y se ejecutaba); y si no está o no se puede lanzar, se
 * dice (antes la descarga quedaba sin analizar en silencio). 1 si se le ha
 * dado; 0 si no */
int frontal_escudo(const char *ruta)
{
  static const char *const sitios[] = { "\\HISPA\\ESCUDO.BIN", "\\ESCUDO.BIN" };
  char p[40], a[320];
  int k;
  for (k = 0; k < 2; k++) {
    snprintf(p, sizeof p, "%c:%s", hl_letra_sistema(), sitios[k]);
    if (GetFileAttributesA(p) != 0xFFFFFFFFu) {
      /* (N-1 de Claude 1) entre comillas: con un espacio en la ruta, Escudo
       * recibía solo el primer trozo y no miraba nada */
      if (strchr(ruta, '"') || snprintf(a, sizeof a, "/DESCARGA \"%s\"", ruta) >= (int)sizeof a) {
        pent_serie("navega: descarga: la ruta no se le puede dar a Escudo: sin analizar");
        return 0;
      }
      if (!ES_ERROR(sc(SC_LANZAR_SUELTO, (uint32_t)p, (uint32_t)a, 0))) {
        pent_serie("navega: descarga: a Escudo (%s)", p);
        return 1;
      }
      pent_serie("navega: descarga: Escudo (%s) no se ha podido lanzar: sin analizar", p);
      return 0;
    }
  }
  pent_serie("navega: descarga: sin Escudo en el sistema: sin analizar");
  return 0;
}

static void d_hecha(struct gui_download_window *d)
{
  char t[900], a[32], r8[600];
  if (d->f) {
    fclose(d->f);
    dsc_437_a_utf8(d->ruta, r8, sizeof r8);
    kb(a, sizeof a, d->hecho);
    pent_serie("navega: descarga: hecha %s, %u octetos", d->ruta, (unsigned)d->hecho);
    if (!frontal_escudo(d->ruta))                             /* (ESCUDO) */
      snprintf(t, sizeof t, "Descargado: %s (%s), SIN ANALIZAR: falta Escudo, el antivirus (Programas y actualizaciones)", d->nombre, a);
    else if (dsc_es_programa(d->nombre))                 /* (MENÚ-IMAGEN) se guarda, nunca se ejecuta */
      snprintf(t, sizeof t, "Descargado: %s (%s). Es un programa: no se abre solo; \xc3\xa1" "bralo solo si se f\xc3\xad" "a de quien lo da.", d->nombre, a);
    else
      snprintf(t, sizeof t, "Descargado: %s (%s), en %s", d->nombre, a, r8);
    frontal_aviso_estado(t);
  }
  free(d);
}
static struct gui_download_table tabla = { .create = d_crea, .data = d_datos, .error = d_error, .done = d_hecha };
struct gui_download_table *frontal_tabla_descargas = &tabla;
