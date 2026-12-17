/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/instalar.c - Hispa-64, etapa 12: INSTALAR,
 * instala Hispa-64 en un disco SATA o NVMe del equipo (docs/64/HISPA-64.md,
 * sección 29), desde la memoria USB o el CD con el que se ha arrancado: lo
 * copia de la unidad en memoria (los programas que ha cargado GRUB) y de
 * HISPA64.INS (el núcleo y GRUB).
 *
 *  - Un disco **vacío** (o que se borra entero): GPT con la partición de
 *    arranque de la BIOS (1 MB, el core.img de GRUB), la EFI (100 MB, FAT32:
 *    \EFI\HISPA64 y \EFI\BOOT\BOOTX64.EFI), la del sistema (HISPA64, FAT32:
 *    las dos copias, A y B, los paquetes, grub.cfg y grubenv) y la casa
 *    (CASA, FAT32 con el diario de Casa64, el resto): arranca por UEFI y por
 *    la BIOS.
 *  - **Junto a Windows** (o lo que haya), en el espacio libre que ya tiene
 *    el disco (no se redimensiona nada): en GPT, la del sistema y la casa
 *    nuevas, y \EFI\HISPA64 en la partición EFI de Windows (al lado de
 *    \EFI\Microsoft; \EFI\BOOT no se toca); en MBR, dos primarias nuevas y
 *    GRUB en la MBR (con la tabla de siempre) y detrás de ella, para la
 *    BIOS. El núcleo no deja escribir dentro de las particiones de antes.
 *  - En UEFI, la entrada «Hispa-64» en el firmware, la primera del orden de
 *    arranque (Boot####, BootOrder). El menú de GRUB tiene «Windows».
 *  - Antes de escribir nada: qué disco, qué hay en él, qué se pierde y qué
 *    queda, y una confirmación escrita («BORRAR» o «INSTALAR»).
 *  - El primer usuario: su nombre en la casa (/casa/.config/usuario.txt), o
 *    la casa de siempre. [etapa 13] (docs/64/HISPA-64.md, sección 31) Con
 *    un nombre, la primera vez que arranque el escritorio la casa pasa a ser
 *    suya (el núcleo: /casa/NOMBRE, administrador) y pone su contraseña en
 *    la pantalla de entrada; con --clave, ya instalada así (la base con su
 *    Argon2id y su casa).
 *
 *  - [etapa 13] Si la imagen va firmada (Secure Boot sin shim: en la unidad,
 *    FIRMAS.TAR; docs/64/HISPA-64.md, sección 32), con cada archivo que lee
 *    GRUB su .sig (las de FIRMAS.TAR: el núcleo, HISPA64.SIM, los programas),
 *    el GRUB firmado de HISPA64.INS y los grub.cfg fijos y firmados:
 *    \EFI\HISPA64\grub.cfg (efi.cfg; el número de serie de la partición del
 *    sistema, en \EFI\HISPA64\grubenv), /boot/grub/firmado.cfg (el id y si
 *    hay Windows, en /boot/grub/id.env) y /boot/A/modulos-firmado.cfg. El
 *    grub.cfg de siempre también (el de la BIOS).
 *
 *  - [Hispa-Servidor, fase 3] La edición servidor (docs/64/SERVIDOR.md,
 *    apartado 16): si la unidad trae EDICION.TXT con «servidor» (el CD de
 *    Hispa-Servidor), si se ha arrancado con «servidor» o con
 *    --edicion servidor. Entonces el grub.cfg arranca por omisión con
 *    «servidor» (el escritorio, como entrada aparte); los paquetes del CD
 *    (*.H64P, con PAQUETES.TXT en la unidad) van a /sistema/paquetes-cd (no
 *    a la unidad: los instala la primera entrada, con ACTUALIZAR instala-cd)
 *    y los .servicio de la unidad (los del Panel), a /sistema/servicios con
 *    «arranque=no» (los pone en marcha la primera entrada). No pregunta el
 *    primer usuario: la cuenta la crea la consola del servidor. Las dos
 *    copias (A y B) y ACTUALIZAR, igual que siempre.
 *
 *   INSTALAR                       (pregunta todo)
 *   INSTALAR --ventana             (lo mismo, en una ventana del escritorio)
 *   INSTALAR --disco D --modo todo|libre --confirma PALABRA [--usuario N [--clave C]] [--edicion servidor]
 *                                  (sin preguntar: las pruebas)
 *   INSTALAR --lista               (los discos y lo que tienen)
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/random.h>
#include <sys/statfs.h>
#include "so.h"
#include "disco.h"
#include "ui.h"
#include "cuentas.h"

#define MAX_DISCOS 16
#define MAX_ARCH 512
#define MB (1024ull * 1024)

static h_disco discos[MAX_DISCOS];
static int n_discos;
static h_tabla tabla;
static uint8_t *ins;
static size_t ins_n;
static uint8_t *fir;	/* [etapa 13] FIRMAS.TAR, si la imagen va firmada */
static size_t fir_n;
static char version[32] = "?";
static struct {
	char nombre[128];
	uint64_t tam;
} arch[MAX_ARCH];
static int n_arch;
static uint64_t sis_oct;	/* lo que ocupa una copia del sistema */
/* [fase 3] la edición servidor: los paquetes del CD y los .servicio de la unidad */
static int ed_servidor;
static struct {
	char nombre[128];
	uint64_t tam;
} paq_cd[32], serv_u[16];
static int n_paq_cd, n_serv_u;
static uint64_t paq_oct;
static char uefi[8], nvram[8];
/* lo pedido por la línea */
static char a_disco[32], a_modo[16], a_confirma[32], a_usuario[64], a_clave[128], a_edicion[16];
static int cuenta_ya(const char *C, const char *usuario);
static int con_args, con_usuario;

static const char *que_disco(const h_disco *d)
{
	switch (d->clase) {
	case 1: return "NVMe";
	case 2: return "SATA";
	case 4: return "memoria USB";
	}
	return "disco";
}

/* lo que hay en la unidad en memoria: los archivos de «/» */
static int lee_unidad(void)
{
	DIR *d = opendir("/");
	struct dirent *e;

	n_arch = 0;
	sis_oct = 0;
	n_paq_cd = n_serv_u = 0;
	paq_oct = 0;
	if (!d)
		return -1;
	while ((e = readdir(d)) && n_arch < MAX_ARCH) {
		char r[200];
		struct stat st;

		snprintf(r, sizeof r, "/%s", e->d_name);
		if (e->d_name[0] == '.' || stat(r, &st) || !S_ISREG(st.st_mode))
			continue;
		/* (las firmas no se copian como programa: van con cada archivo) */
		if (!strcmp(e->d_name, "FIRMAS.TAR"))
			continue;
		/* [fase 3] los paquetes del CD y los .servicio: aparte (no son programas) */
		{
			size_t l = strlen(e->d_name);

			if (l > 5 && !strcmp(e->d_name + l - 5, ".H64P")) {
				if (n_paq_cd < (int)(sizeof paq_cd / sizeof paq_cd[0])) {
					snprintf(paq_cd[n_paq_cd].nombre, sizeof paq_cd[0].nombre, "%s", e->d_name);
					paq_cd[n_paq_cd++].tam = (uint64_t)st.st_size;
					paq_oct += (uint64_t)st.st_size;
				}
				continue;
			}
			if (l > 9 && !strcmp(e->d_name + l - 9, ".servicio")) {
				if (n_serv_u < (int)(sizeof serv_u / sizeof serv_u[0])) {
					snprintf(serv_u[n_serv_u].nombre, sizeof serv_u[0].nombre, "%s", e->d_name);
					serv_u[n_serv_u++].tam = (uint64_t)st.st_size;
				}
				continue;
			}
		}
		snprintf(arch[n_arch].nombre, sizeof arch[0].nombre, "%s", e->d_name);
		arch[n_arch].tam = (uint64_t)st.st_size;
		sis_oct += (uint64_t)st.st_size;
		n_arch++;
	}
	closedir(d);
	return n_arch;
}

static uint64_t sectores_de(uint64_t oct, uint32_t sector)
{
	return (oct + sector - 1) / sector;
}

/* el tamaño de la partición del sistema: dos copias, los paquetes y lo que
 * se baja (como poco 1 GB; con sitio de sobra, 4 veces el sistema y 256 MB) */
static uint64_t tam_sistema(uint64_t cabe)
{
	uint64_t s = sis_oct * 4 + 256 * MB, m = sis_oct * 2 + 128 * MB;

	/* [fase 3] y los paquetes del CD: su copia en /sistema/paquetes-cd y lo
	 * instalado (dos veces lo que pesan, y una más para lo que se baje) */
	if (ed_servidor) {
		s += paq_oct * 3;
		m += paq_oct * 2;
	}

	if (s < 1024 * MB)
		s = 1024 * MB;
	if (s > 16384 * MB)
		s = 16384 * MB;
	if (s + 512 * MB > cabe)
		s = cabe > 512 * MB ? cabe - 512 * MB : 0;
	return s >= m ? s : 0;
}

static void ruta_parte(char *d, int cabe, const char *disco, int num)
{
	snprintf(d, cabe, "/%sp%d", disco, num);
}

/* la descripción de una partición, para las pantallas */
static void di_parte(const h_parte *p, char *d, int cabe)
{
	char t[32];

	tam_legible(p->n * tabla.sector, t, sizeof t);
	if (p->nombre[0])
		snprintf(d, cabe, "%d: %s, %s, «%s»", p->num, t, p->que, p->nombre);
	else
		snprintf(d, cabe, "%d: %s, %s", p->num, t, p->que);
}

static int nueva_num(void)	/* (GPT o MBR) el primer número de entrada libre */
{
	int k, i, max = tabla.tabla == 1 ? 4 : 128;

	for (k = 1; k <= max; k++) {
		for (i = 0; i < tabla.n; i++)
			if (tabla.p[i].num == k)
				break;
		if (i == tabla.n)
			return k;
	}
	return -1;
}

static h_parte *anade(uint64_t ini, uint64_t n, const uint8_t *tipo, int tipo_mbr, const char *nombre)
{
	h_parte *p = &tabla.p[tabla.n];

	memset(p, 0, sizeof *p);
	p->num = nueva_num();
	if (p->num < 0)
		return NULL;
	p->ini = ini;
	p->n = n;
	if (tipo)
		memcpy(p->tipo, tipo, 16);
	p->tipo_mbr = tipo_mbr;
	guid_azar(p->unica);
	snprintf(p->nombre, sizeof p->nombre, "%s", nombre);
	p->es_efi = tipo == TIPO_EFI;
	tabla.n++;
	return p;
}

/* [0.13.0] ¿va el archivo k en HISPA64.PAQ? (sin firmas, de menos de 1 MB) */
static int es_pequeno(int k)
{
	return !fir && arch[k].tam < 1024 * 1024 && strlen(arch[k].nombre) <= 47 && strcmp(arch[k].nombre, "HISPA64.SIM")
	       && strcmp(arch[k].nombre, "HISPA64.PAQ");
}

/* [etapa 13] lo de FIRMAS.TAR: NOMBRE en RUTA (si la imagen va firmada) */
static int de_firmas(const char *nombre, const char *ruta)
{
	uint64_t n;
	const uint8_t *d;

	if (!fir)
		return 0;
	d = tar_busca(fir, fir_n, nombre, &n);
	if (!d) {
		ui_dice("MAL: a FIRMAS.TAR le falta %s", nombre);
		return -1;
	}
	return escribe_todo(ruta, d, n);
}

/* [etapa 13] RUTA.sig, la firma de NOMBRE (sig/NOMBRE.sig de FIRMAS.TAR) */
static int pon_firma(const char *nombre, const char *ruta)
{
	char a[200], b[720];

	if (!fir)
		return 0;
	snprintf(a, sizeof a, "sig/%s.sig", nombre);
	snprintf(b, sizeof b, "%s.sig", ruta);
	return de_firmas(a, b);
}

/* el grub.cfg de la partición del sistema */
static void haz_grubcfg(char *b, size_t cabe, const char *id, int windows_efi, int windows_bios)
{
	size_t l = 0;
	/* [fase 3] la edición servidor: primero el servidor; el escritorio, aparte */
	static const char *ent_srv[][2] = {
		{ "Hispa-Servidor $ver", "servidor rapido" },
		{ "Hispa-Servidor: el escritorio (opcional)", "escritorio rapido" },
		{ "Hispa-Servidor: sin la red (si se queda al poner en marcha la tarjeta de red)", "servidor rapido sinred" },
		{ "Hispa-Servidor: con un solo procesador (si se queda al encender los demás)", "servidor rapido sinsmp" },
		{ "Hispa-Servidor: la hora del CMOS en UTC (si la hora sale cambiada)", "servidor rapido cmos=utc" },
		{ "Hispa-Servidor: con las pruebas del arranque (para el taller)", "servidor" },
	};
	const char *ent[][2] = {
		/* ([estable] «rapido»: sin las pruebas del arranque; con ellas, la última) */
		{ "Hispa-64 $ver: el escritorio", "escritorio rapido" },
		{ "Hispa-64: el intérprete de órdenes (sin el escritorio; «VENTANAS» lo abre)", "" },
		{ "Hispa-64: sin la red (si se queda al poner en marcha la tarjeta de red)", "escritorio rapido sinred" },
		{ "Hispa-64: con un solo procesador (si se queda al encender los demás)", "escritorio rapido sinsmp" },
		{ "Hispa-64: la hora del CMOS en UTC (si la hora sale cambiada)", "escritorio rapido cmos=utc" },
		{ "Hispa-64: el escritorio con las pruebas del arranque (para el taller)", "escritorio" },
	};
	int k, n_ent = (int)(sizeof ent / sizeof ent[0]);
	const char *(*E)[2] = ent;

	if (ed_servidor) {
		E = ent_srv;
		n_ent = (int)(sizeof ent_srv / sizeof ent_srv[0]);
	}
#define PON(...) (l += (size_t)snprintf(b + l, cabe - l, __VA_ARGS__))
	PON("# %s %s, instalado con INSTALAR. Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\n", ed_servidor ? "Hispa-Servidor (Hispa-64)" : "Hispa-64", version);
	PON("# Las dos copias del sistema (/boot/A y /boot/B) y cuál se arranca: /boot/grubenv\n");
	PON("# (actual; y, al actualizar, nueva y probar: la nueva se prueba una vez; si no\n");
	PON("# arranca bien, se vuelve sola a la de antes). Lo de este equipo: /boot/grub/local.cfg\n");
	PON("set timeout=5\nset default=0\n");
	/* [etapa 13, U6] la consola de GRUB y la edición del menú, cerradas (un
	 * superusuario sin contraseña: nadie): sin eso, con «e» se ponía
	 * «sincasa» y se entraba como uid 0 sin contraseña; las entradas, con
	 * --unrestricted */
	PON("set superusers=\"\"\n");
	PON("serial --unit=0 --speed=115200\nterminal_input console serial\nterminal_output console serial\n");
	PON("set gfxpayload=keep\n");
	PON("set actual=A\nset probar=\nset nueva=\nset vuelta=\nset extra=\nset local_args=\n");
	PON("load_env --file /boot/grubenv\n");
	PON("set ranura=$actual\n");
	PON("if [ \"$probar\" = 1 ]; then\n  set probar=2\n  save_env --file /boot/grubenv probar\n  set ranura=$nueva\n  set extra=probando\n");
	PON("elif [ \"$probar\" = 2 ]; then\n  set probar=0\n  set vuelta=$nueva\n  set nueva=\n  save_env --file /boot/grubenv probar nueva vuelta\n  set extra=vuelta=$vuelta\nfi\n");
	PON("if [ \"$ranura\" != A -a \"$ranura\" != B ]; then set ranura=A; fi\n");
	PON("if [ ! -f /boot/$ranura/HISPA64.BIN ]; then set ranura=A; set extra=; fi\n");
	PON("if [ \"$ranura\" = A ]; then set otra=B; else set otra=A; fi\n");
	PON("set ver=\nif [ -f /boot/$ranura/version.cfg ]; then source /boot/$ranura/version.cfg; fi\n");
	PON("if [ -f /boot/grub/local.cfg ]; then source /boot/grub/local.cfg; fi\n");
	PON("export ranura otra extra local_args ver\n");
	for (k = 0; k < n_ent; k++) {
		PON("menuentry \"%s\" --unrestricted {\n", E[k][0]);
		PON("  multiboot2 /boot/$ranura/HISPA64.BIN %s sistema=%s ranura=$ranura $extra $local_args\n", E[k][1], id);
		PON("  module2 /boot/$ranura/HISPA64.SIM HISPA64.SIM\n");
		PON("  source /boot/$ranura/modulos.cfg\n");
		PON("  if [ -f /paquetes/modulos.cfg ]; then source /paquetes/modulos.cfg; fi\n");
		PON("  boot\n}\n");
	}
	PON("if [ -f /boot/$otra/HISPA64.BIN ]; then\n");
	PON("menuentry \"Hispa-64: la otra copia del sistema ($otra: la de antes de actualizar)\" --unrestricted {\n");
	PON("  multiboot2 /boot/$otra/HISPA64.BIN %s sistema=%s ranura=$otra $local_args\n", ed_servidor ? "servidor" : "escritorio", id);
	PON("  module2 /boot/$otra/HISPA64.SIM HISPA64.SIM\n");
	PON("  source /boot/$otra/modulos.cfg\n");
	PON("  if [ -f /paquetes/modulos.cfg ]; then source /paquetes/modulos.cfg; fi\n");
	PON("  boot\n}\nfi\n");
	if (windows_efi)
		PON("if [ \"$grub_platform\" = efi ]; then\nmenuentry \"Windows\" --unrestricted {\n  search --no-floppy --file --set=root /EFI/Microsoft/Boot/bootmgfw.efi\n  chainloader /EFI/Microsoft/Boot/bootmgfw.efi\n}\nfi\n");
	if (windows_bios)
		PON("if [ \"$grub_platform\" = pc ]; then\nmenuentry \"Windows\" --unrestricted {\n  set root=(hd0,msdos%d)\n  search --no-floppy --file --set=root /bootmgr\n  chainloader +1\n}\nfi\n", windows_bios);
	PON("if [ \"$grub_platform\" = efi ]; then\nmenuentry \"Entrar en la configuración del firmware (UEFI)\" --unrestricted {\n  fwsetup\n}\nfi\n");
	PON("menuentry \"Apagar\" --unrestricted {\n  halt\n}\n");
#undef PON
}

/* ---- la instalación ---- */
static int mal(const char *f, const char *x)
{
	char t[300];

	snprintf(t, sizeof t, f, x);
	ui_aviso("%s", t);
	ui_dice("MAL: %s", t);
	if (!con_args)
		ui_espera("No se ha instalado. Pulse Intro para salir.");
	return 1;
}

static void hex(char *d, int n)
{
	uint8_t b[32];
	int i;

	if (getrandom(b, (size_t)n, 0) != n)
		for (i = 0; i < n; i++)
			b[i] = (uint8_t)(rand() + time(NULL) * i);
	for (i = 0; i < n; i++)
		sprintf(d + i * 2, "%02X", b[i]);
}

static int escribe_texto(const char *ruta, const char *t)
{
	return escribe_todo(ruta, t, strlen(t));
}

static int instala(const h_disco *dk, int modo, const char *usuario)
{
	char S[64], E[64], C[64], r[700], r2[700], t[700], id[40], msj[300];
	static char cfg[16384];
	static char mods[64 * 1024];
	uint8_t boot[512], *core = NULL;
	const uint8_t *efi, *nucleo, *bootimg, *coreimg;
	uint64_t efi_n, nucleo_n, boot_n, core_n, sec = dk->sector, al = MB / sec, hecho = 0, total;
	h_parte *ps, *pc, *pe = NULL;
	int k, gpt, propia_esp = 0, windows_bios = 0, windows_efi = 0;
	uint32_t serie_s, serie_c, serie_e;
	uint64_t core_lba = 0, core_sect;
	long x;

	efi = tar_busca(ins, ins_n, "GRUBX64.EFI", &efi_n);
	nucleo = tar_busca(ins, ins_n, "HISPA64.BIN", &nucleo_n);
	bootimg = tar_busca(ins, ins_n, "BOOT.IMG", &boot_n);
	coreimg = tar_busca(ins, ins_n, "CORE.IMG", &core_n);
	if (!efi || !nucleo || !bootimg || !coreimg || boot_n != 512)
		return mal("%s", "a HISPA64.INS le falta algo (GRUBX64.EFI, HISPA64.BIN, BOOT.IMG o CORE.IMG)");
	core_sect = (core_n + 511) / 512;
	getrandom(&serie_s, 4, 0);
	getrandom(&serie_c, 4, 0);
	getrandom(&serie_e, 4, 0);
	hex(id, 8);
	ui_pantalla("Instalando Hispa-64");
	ui_texto("En %s («%s»). No apague el equipo ni quite la memoria hasta que acabe.", dk->nombre, dk->modelo);
	ui_progreso(0, "preparando el disco");
	/* ---- las particiones ---- */
	if (modo == 1) {
		uint64_t ult, ini, s;

		memset(&tabla, 0, sizeof tabla);
		snprintf(tabla.disco, sizeof tabla.disco, "%s", dk->nombre);
		tabla.sectores = dk->sectores;
		tabla.sector = dk->sector;
		tabla.tabla = 2;
		guid_azar(tabla.guid);
		ult = (dk->sectores - 34) / al * al;	/* (lo último utilizable, alineado) */
		ini = al;
		anade(ini, al, TIPO_BIOS, 0, "BIOS");
		core_lba = ini;
		ini += al;
		pe = anade(ini, 100 * al, TIPO_EFI, 0, "EFI");
		propia_esp = 1;
		ini += 100 * al;
		s = sectores_de(tam_sistema((ult - ini) * sec), dk->sector) / al * al;
		if (!s)
			return mal("%s", "el disco es pequeño para Hispa-64");
		ps = anade(ini, s, TIPO_DATOS, 0, "HISPA64");
		ini += s;
		pc = anade(ini, ult - ini, TIPO_DATOS, 0, "CASA");
	} else {
		uint64_t ini = tabla.libre_ini, fin_ = tabla.libre_ini + tabla.libre_n, s;

		if (tabla.tabla == 2) {
			for (k = 0; k < tabla.n; k++)
				if (tabla.p[k].es_efi && !pe)
					pe = &tabla.p[k];
			if (!pe) {
				pe = anade(ini, 100 * al, TIPO_EFI, 0, "EFI");
				propia_esp = 1;
				ini += 100 * al;
			}
		} else {
			if (tabla.hueco_mbr < core_sect + 1)
				return mal("%s", "detrás de la MBR no cabe GRUB para la BIOS (hace falta 1 MB antes de la primera partición)");
			core_lba = 1;
			for (k = 0; k < tabla.n; k++)
				if (tabla.p[k].es_ntfs && (tabla.p[k].activa || !windows_bios))
					windows_bios = tabla.p[k].num;
		}
		if (fin_ <= ini)
			return mal("%s", "no queda espacio libre");
		s = sectores_de(tam_sistema((fin_ - ini) * sec), dk->sector) / al * al;
		if (!s)
			return mal("%s", "el espacio libre es pequeño para Hispa-64");
		ps = anade(ini, s, tabla.tabla == 2 ? TIPO_DATOS : NULL, 0x0C, "HISPA64");
		ini += s;
		pc = anade(ini, fin_ - ini, tabla.tabla == 2 ? TIPO_DATOS : NULL, 0x0C, "CASA");
		if (!ps || !pc)
			return mal("%s", "no quedan entradas libres en la tabla de particiones");
		windows_efi = tabla.tabla == 2 && tabla.con_windows;
	}
	gpt = tabla.tabla == 2;
	/* [0.17] junto a Windows: GRUB va a la partición EFI que ya hay. Antes de
	 * tocar nada, que quepa (la de Windows suele ser de 100 MB, y hay equipos
	 * que la llenan con sus cosas): si no, se para con el disco como estaba */
	if (pe && !propia_esp) {
		char Ep[48], l1[32], l2[32];
		struct statfs sf;
		uint64_t falta = (uint64_t)efi_n + MB;	/* (GRUBX64.EFI, grub.cfg, grubenv y las firmas) */

		ruta_parte(Ep, sizeof Ep, dk->nombre, pe->num);
		if (!statfs(Ep, &sf)) {
			uint64_t hay = (uint64_t)sf.f_bavail * (uint64_t)sf.f_bsize;

			tam_legible(hay, l1, sizeof l1);
			tam_legible(falta, l2, sizeof l2);
			if (hay < falta) {
				char m[200];

				snprintf(m, sizeof m, "la partición EFI que ya hay (la de Windows, %s) tiene %s libres y GRUB necesita %s: no se ha tocado nada", Ep, l1, l2);
				return mal("%s", m);
			}
			ui_dice("la partición EFI de antes (%s): %s libres; GRUB necesita %s", Ep, l1, l2);
		} else {
			/* [0.17, revisión de Claude 1] sin saberlo, no se sigue: aún no se ha tocado nada */
			char m[200];

			snprintf(m, sizeof m, "no se puede saber lo libre de la partición EFI que ya hay (%s: %s): no se ha tocado nada", Ep, strerror(errno));
			return mal("%s", m);
		}
	}
	ui_dice("las particiones: sistema %d (%llu sectores desde %llu), casa %d (%llu desde %llu)%s", ps->num,
		(unsigned long long)ps->n, (unsigned long long)ps->ini, pc->num, (unsigned long long)pc->n, (unsigned long long)pc->ini,
		gpt ? (propia_esp ? ", EFI nueva" : ", la EFI de antes") : ", en la MBR");
	/* ---- abrir el disco ---- */
	{
		char n16[16];

		memset(n16, 0, sizeof n16);
		snprintf(n16, sizeof n16, "%s", dk->nombre);
		x = hi(H_ABRE, (long)n16, modo, 0, 0);
		if (x < 0)
			return mal("el núcleo no deja abrir el disco para instalar (%s)", strerror((int)-x));
	}
	/* el sector de arranque y el core.img de GRUB para la BIOS */
	memcpy(boot, bootimg, 512);
	core = calloc(1, core_sect * 512);
	if (!core)
		return mal("%s", "sin memoria");
	memcpy(core, coreimg, core_n);
	if (core_lba) {
		uint64_t c = core_lba * (sec / 512);

		boot[0x5C] = (uint8_t)c;
		boot[0x5D] = (uint8_t)(c >> 8);
		boot[0x5E] = (uint8_t)(c >> 16);
		boot[0x5F] = (uint8_t)(c >> 24);
		memset(boot + 0x60, 0, 4);
		boot[0x66] = 0x90;
		boot[0x67] = 0x90;
		c++;
		for (k = 0; k < 8; k++)
			core[512 - 12 + k] = (uint8_t)(c >> (8 * k));
		core[512 - 4] = (uint8_t)(core_sect - 1);
		core[512 - 3] = (uint8_t)((core_sect - 1) >> 8);
		core[512 - 2] = 0x20;
		core[512 - 1] = 0x08;
	}
	if (modo == 1 && (ceros_sectores(0, 2048) || ceros_sectores(dk->sectores - 2048, 2048)))
		return mal("no se puede escribir en el disco (%s)", strerror(errno));
	ui_progreso(3, "la tabla de particiones");
	if (gpt ? escribe_gpt(&tabla, modo == 1 ? boot : NULL) : escribe_mbr(&tabla, boot))
		return mal("no se puede escribir la tabla de particiones (%s)", strerror(errno));
	if (core_lba && sec == 512 && escribe_sectores(core_lba, (uint32_t)core_sect, core))
		return mal("no se puede escribir GRUB para la BIOS (%s)", strerror(errno));
	ui_dice("la tabla, escrita (%s)%s", gpt ? "GPT" : "MBR", core_lba ? "; GRUB para la BIOS, en la MBR y detrás" : "");
	/* ---- los sistemas de archivos ---- */
	ui_progreso(6, "formateando");
	if (propia_esp && formatea_fat32(pe->ini, pe->n, 1, 32, 0, "EFI", serie_e, 0))
		return mal("no se puede formatear la partición EFI (%s)", strerror(errno));
	if (formatea_fat32(ps->ini, ps->n, 8, 32, 0, "HISPA64", serie_s, 0))
		return mal("no se puede formatear la partición del sistema (%s)", strerror(errno));
	{
		uint64_t oct = pc->n * sec;
		int spc = oct <= 32768 * MB ? 8 : oct <= 65536 * MB ? 16 : oct <= 131072 * MB ? 32 : 64;

		if (formatea_fat32(pc->ini, pc->n, spc, 32832, 0, "CASA", serie_c, 1))
			return mal("no se puede formatear la casa (%s)", strerror(errno));
	}
	ui_progreso(10, "las particiones nuevas, montadas");
	x = hi(H_RELEE, 0, 0, 0, 0);
	if (x < 0)
		return mal("el núcleo no ha podido leer la tabla nueva (%s)", strerror((int)-x));
	ruta_parte(S, sizeof S, dk->nombre, ps->num);
	ruta_parte(C, sizeof C, dk->nombre, pc->num);
	ruta_parte(E, sizeof E, dk->nombre, pe ? pe->num : 0);
	if (pe && !propia_esp) {
		char n16[16];

		memset(n16, 0, sizeof n16);
		snprintf(n16, sizeof n16, "%sp%d", dk->nombre, pe->num);
		x = hi(H_ESCRIBIBLE, (long)n16, 0, 0, 0);
		if (x < 0)
			return mal("el núcleo no deja escribir en la partición EFI de antes (%s)", strerror((int)-x));
	}
	/* ---- el sistema ---- */
	total = sis_oct + nucleo_n + efi_n + (ed_servidor ? paq_oct : 0);
	snprintf(r, sizeof r, "%s/boot/A/prog", S);
	if (haz_carpetas(r))
		return mal("no se puede crear %s", r);
	snprintf(r, sizeof r, "%s/boot/grub", S);
	haz_carpetas(r);
	snprintf(r, sizeof r, "%s/paquetes", S);
	haz_carpetas(r);
	snprintf(r, sizeof r, "%s/HISPA64.ID", S);
	snprintf(t, sizeof t, "%s\r\n", id);
	if (escribe_texto(r, t))
		return mal("no se puede escribir en %s", S);
	snprintf(r, sizeof r, "%s/boot/A/HISPA64.BIN", S);
	if (escribe_todo(r, nucleo, nucleo_n) || pon_firma("HISPA64.BIN", r))
		return mal("no se puede escribir %s", r);
	hecho += nucleo_n;
	{
		uint64_t sim_n;
		const uint8_t *sim = tar_busca(ins, ins_n, "HISPA64.SIM", &sim_n);

		snprintf(r, sizeof r, "%s/boot/A/HISPA64.SIM", S);
		if (sim && (escribe_todo(r, sim, sim_n) || pon_firma("HISPA64.SIM", r)))
			return mal("no se puede escribir %s", r);
	}
	snprintf(r, sizeof r, "%s/boot/A/VERSION", S);
	snprintf(t, sizeof t, "%s\n", version);
	escribe_texto(r, t);
	snprintf(r, sizeof r, "%s/boot/A/version.cfg", S);
	snprintf(t, sizeof t, "set ver=\"%s\"\n", version);
	escribe_texto(r, t);
	mods[0] = 0;
	/* [0.13.0] sin firmas, los de menos de 1 MB juntos en HISPA64.PAQ (como
	 * imagen.sh, paquete.py: GRUB 2.12 pone los módulos de multiboot2 desde
	 * la dirección 0 y, con muchos pequeños, se pisaba su trampolín: lo
	 * instalado podía no arrancar por UEFI). Con firmas, sueltos: cada uno
	 * lleva su .sig (FIRMAS.TAR) */
	{
		uint64_t paq_tam = 0;
		int n_peq = 0;

		for (k = 0; k < n_arch; k++)
			if (es_pequeno(k)) {
				n_peq++;
				paq_tam += (arch[k].tam + 4095) & ~(uint64_t)4095;
			}
		if (n_peq) {
			uint64_t cab = (16 + 64 * (uint64_t)n_peq + 4095) & ~(uint64_t)4095, pos = cab;
			size_t tam = (size_t)(cab + paq_tam);
			uint8_t *paq;
			int i = 0;

			if (tam < 1024 * 1024 + 4096)
				tam = 1024 * 1024 + 4096;
			paq = calloc(1, tam);
			if (!paq)
				return mal("%s", "sin memoria para HISPA64.PAQ");
			memcpy(paq, "H64PAQ1\n", 8);
			memcpy(paq + 8, &n_peq, 4);
			for (k = 0; k < n_arch; k++) {
				FILE *f;
				uint8_t *e = paq + 16 + 64 * i;

				if (!es_pequeno(k))
					continue;
				snprintf(r, sizeof r, "/%s", arch[k].nombre);
				f = fopen(r, "rb");
				if (!f || fread(paq + pos, 1, (size_t)arch[k].tam, f) != (size_t)arch[k].tam) {
					if (f)
						fclose(f);
					free(paq);
					return mal("no se puede leer %s", arch[k].nombre);
				}
				fclose(f);
				memcpy(e, arch[k].nombre, strlen(arch[k].nombre));
				memcpy(e + 48, &pos, 8);
				memcpy(e + 56, &arch[k].tam, 8);
				pos += (arch[k].tam + 4095) & ~(uint64_t)4095;
				hecho += arch[k].tam;
				i++;
			}
			snprintf(r2, sizeof r2, "%s/boot/A/prog/HISPA64.PAQ", S);
			ui_progreso(12 + (int)(hecho * 80 / total), "copiando HISPA64.PAQ (%d programas)", n_peq);
			if (escribe_todo(r2, paq, tam)) {
				free(paq);
				return mal("no se puede escribir %s", r2);
			}
			free(paq);
			snprintf(mods, sizeof mods, "module2 /boot/A/prog/HISPA64.PAQ HISPA64.PAQ\n");
			ui_dice("%d programas pequeños, juntos en /boot/A/prog/HISPA64.PAQ", n_peq);
		}
	}
	for (k = 0; k < n_arch; k++) {
		size_t l = strlen(mods);

		if (es_pequeno(k))
			continue;
		snprintf(r, sizeof r, "/%s", arch[k].nombre);
		if (!strcmp(arch[k].nombre, "HISPA64.SIM")) {
			snprintf(r2, sizeof r2, "%s/boot/A/HISPA64.SIM", S);
		} else {
			snprintf(r2, sizeof r2, "%s/boot/A/prog/%s", S, arch[k].nombre);
			snprintf(mods + l, sizeof mods - l, "module2 /boot/A/prog/%s %s\n", arch[k].nombre, arch[k].nombre);
		}
		ui_progreso(12 + (int)(hecho * 80 / total), "copiando %s", arch[k].nombre);
		if (copia_archivo(r, r2, &hecho) || pon_firma(arch[k].nombre, r2))
			return mal("no se puede copiar %s", arch[k].nombre);
	}
	snprintf(r, sizeof r, "%s/boot/A/modulos.cfg", S);
	if (escribe_texto(r, mods))
		return mal("no se puede escribir %s", r);
	haz_grubcfg(cfg, sizeof cfg, id, windows_efi, windows_bios);
	snprintf(r, sizeof r, "%s/boot/grub/grub.cfg", S);
	if (escribe_texto(r, cfg))
		return mal("no se puede escribir %s", r);
	{
		const char *c[] = { "actual" }, *v[] = { "A" };

		snprintf(r, sizeof r, "%s/boot/grubenv", S);
		if (grubenv_pon(r, c, v, 1))
			return mal("no se puede escribir %s", r);
	}
	if (fir) {
		/* [etapa 13] lo que lee el GRUB firmado: fijo y firmado; lo de este
		 * equipo (el id, si hay Windows), en id.env, que se lee sin firmar */
		const char *c[] = { "id", "windows" }, *v[] = { id, windows_efi ? "1" : "0" };

		snprintf(r, sizeof r, "%s/boot/grub/firmado.cfg", S);
		snprintf(r2, sizeof r2, "%s/boot/grub/firmado.cfg.sig", S);
		if (de_firmas("firmado.cfg", r) || de_firmas("firmado.cfg.sig", r2))
			return mal("no se puede escribir %s", r);
		snprintf(r, sizeof r, "%s/boot/A/modulos-firmado.cfg", S);
		snprintf(r2, sizeof r2, "%s/boot/A/modulos-firmado.cfg.sig", S);
		if (de_firmas("modulos-firmado.cfg", r) || de_firmas("modulos-firmado.cfg.sig", r2))
			return mal("no se puede escribir %s", r);
		snprintf(r, sizeof r, "%s/boot/grub/id.env", S);
		if (grubenv_pon(r, c, v, 2))
			return mal("no se puede escribir %s", r);
		ui_dice("con Secure Boot: las firmas de los %d archivos, firmado.cfg y modulos-firmado.cfg (FIRMAS.TAR)", n_arch + 1);
	}
	snprintf(r, sizeof r, "%s/LEEME.TXT", S);
	escribe_texto(r, "Esta es la partición del sistema de Hispa-64: las dos copias del sistema\r\n"
		     "(boot\\A y boot\\B: una actualización se escribe en la otra y se prueba;\r\n"
		     "si no arranca, GRUB vuelve sola a la de antes), los paquetes y lo que\r\n"
		     "arranca GRUB (boot\\grub\\grub.cfg, boot\\grubenv). No borre nada de aquí.\r\n");
	/* [fase 3] la edición servidor: los paquetes del CD (para la primera
	 * entrada: ACTUALIZAR instala-cd) y los .servicio, sin arrancar */
	if (ed_servidor) {
		snprintf(r, sizeof r, "%s/EDICION.TXT", S);
		escribe_texto(r, "servidor\n");
		snprintf(r, sizeof r, "%s/paquetes-cd", S);
		haz_carpetas(r);
		for (k = 0; k < n_paq_cd; k++) {
			snprintf(r, sizeof r, "/%s", paq_cd[k].nombre);
			snprintf(r2, sizeof r2, "%s/paquetes-cd/%s", S, paq_cd[k].nombre);
			ui_progreso(92, "copiando el paquete %s", paq_cd[k].nombre);
			if (copia_archivo(r, r2, &hecho))
				return mal("no se puede copiar el paquete %s", paq_cd[k].nombre);
		}
		snprintf(r, sizeof r, "%s/servicios", S);
		haz_carpetas(r);
		for (k = 0; k < n_serv_u; k++) {
			size_t n;
			uint8_t *d;
			char *x;

			snprintf(r, sizeof r, "/%s", serv_u[k].nombre);
			d = lee_todo(r, &n);
			if (!d)
				return mal("no se puede leer %s", serv_u[k].nombre);
			x = malloc(n + 200);
			if (!x) {
				free(d);
				return mal("%s", "sin memoria");
			}
			memcpy(x, d, n);
			free(d);
			/* (sin arrancar hasta la primera entrada: SERVICIO activa lo pone en marcha) */
			n += (size_t)snprintf(x + n, 200, "%s# [Hispa-Servidor] sin arrancar hasta la primera entrada (luego, SERVICIO activa|desactiva)\narranque=no\n",
					      n && x[n - 1] != '\n' ? "\n" : "");
			snprintf(r2, sizeof r2, "%s/servicios/%s", S, serv_u[k].nombre);
			if (escribe_todo(r2, x, n)) {
				free(x);
				return mal("no se puede escribir %s", r2);
			}
			free(x);
		}
		ui_dice("edición servidor: %d paquetes en %s/paquetes-cd (%llu octetos), %d servicios en %s/servicios (sin arrancar)", n_paq_cd, S,
			(unsigned long long)paq_oct, n_serv_u, S);
	}
	/* ---- el arranque: la partición EFI ---- */
	if (pe) {
		snprintf(r, sizeof r, "%s/EFI/HISPA64", E);
		if (haz_carpetas(r))
			return mal("no se puede crear %s", r);
		snprintf(r, sizeof r, "%s/EFI/HISPA64/GRUBX64.EFI", E);
		if (escribe_todo(r, efi, efi_n))
			return mal("no se puede escribir %s", r);
		snprintf(r, sizeof r, "%s/EFI/HISPA64/grub.cfg", E);
		if (fir) {
			/* [etapa 13] el fijo y firmado; el número de serie, en el grubenv de al lado */
			const char *c[] = { "serie" }, *v[] = { t };

			snprintf(r2, sizeof r2, "%s/EFI/HISPA64/grub.cfg.sig", E);
			if (de_firmas("efi.cfg", r) || de_firmas("efi.cfg.sig", r2))
				return mal("no se puede escribir %s", r);
			snprintf(t, sizeof t, "%04X-%04X", serie_s >> 16, serie_s & 0xFFFF);
			snprintf(r, sizeof r, "%s/EFI/HISPA64/grubenv", E);
			if (grubenv_pon(r, c, v, 1))
				return mal("no se puede escribir %s", r);
		} else {
			snprintf(t, sizeof t, "# Hispa-64 (INSTALAR): la partición del sistema, por su número de serie\n"
				 "search --no-floppy --fs-uuid --set=root %04X-%04X\nset prefix=($root)/boot/grub\nconfigfile ($root)/boot/grub/grub.cfg\n",
				 serie_s >> 16, serie_s & 0xFFFF);
			if (escribe_texto(r, t))
				return mal("no se puede escribir %s", r);
		}
		if (propia_esp) {
			/* (en un disco solo de Hispa-64, también el de siempre: arranca sin la entrada del firmware) */
			snprintf(r, sizeof r, "%s/EFI/BOOT", E);
			haz_carpetas(r);
			snprintf(r, sizeof r, "%s/EFI/BOOT/BOOTX64.EFI", E);
			if (escribe_todo(r, efi, efi_n))
				return mal("no se puede escribir %s", r);
		}
		ui_dice("GRUB%s, en %s/EFI/HISPA64%s", fir ? " (firmado: Secure Boot)" : "", E, propia_esp ? " y en \\EFI\\BOOT\\BOOTX64.EFI" : " (al lado de lo que había; \\EFI\\BOOT, sin tocar)");
	}
	hecho += efi_n;
	/* ---- la casa ---- */
	ui_progreso(94, "la casa");
	snprintf(r, sizeof r, "%s/Documentos", C);
	haz_carpetas(r);
	snprintf(r, sizeof r, "%s/Descargas", C);
	haz_carpetas(r);
	snprintf(r, sizeof r, "%s/.config", C);
	haz_carpetas(r);
	if (ed_servidor) {
		/* [fase 3] /casa/.hispa ya desde el principio: sin ella, el gestor de
		 * servicios guarda su estado (activos.txt), su control y sus registros
		 * en /tmp (y no duran) */
		snprintf(r, sizeof r, "%s/.hispa/servicios", C);
		haz_carpetas(r);
		snprintf(r, sizeof r, "%s/.hispa/registro", C);
		haz_carpetas(r);
	}
	snprintf(r, sizeof r, "%s/LEEME.TXT", C);
	escribe_texto(r, "Esta es la casa de Hispa-64: lo que se guarda en /casa (Documentos,\r\n"
		     "Descargas, lo del navegador...) queda aquí, en esta partición.\r\n");
	if (usuario && usuario[0]) {
		snprintf(r, sizeof r, "%s/.config/usuario.txt", C);
		snprintf(t, sizeof t, "nombre=%s\n", usuario);
		if (escribe_texto(r, t))
			return mal("no se puede escribir %s", r);
		ui_dice("el primer usuario: «%s» (%s/.config/usuario.txt)", usuario, C);
		if (a_clave[0] && cuenta_ya(C, usuario))
			return mal("no se puede hacer la cuenta de «%s»", usuario);
	} else {
		ui_dice("sin nombre de usuario: la casa de siempre");
	}
	sync();
	x = hi(H_CIERRA, 0, 0, 0, 0);
	if (x < 0)
		return mal("no se ha podido escribir todo en el disco (%s)", strerror((int)-x));
	ui_progreso(97, "la entrada en el firmware");
	/* ---- la entrada de UEFI ---- */
	msj[0] = 0;
	if (gpt && pe && !strcmp(uefi, "64")) {
		if (!strcmp(nvram, "1") && entrada_uefi(pe, "Hispa-64", "\\EFI\\HISPA64\\GRUBX64.EFI", msj, sizeof msj) >= 0)
			ui_dice("la entrada de UEFI: %s", msj);
		else
			ui_dice("sin la entrada de UEFI: %s", msj[0] ? msj : "el firmware no lo deja (sin sus servicios)");
	}
	ui_progreso(100, "hecho");
	free(core);
	ui_pantalla(ed_servidor ? "Hispa-Servidor está instalado" : "Hispa-64 está instalado");
	ui_texto("%s %s está instalado en %s («%s»): el sistema en la partición %d y la casa en la %d.", ed_servidor ? "Hispa-Servidor" : "Hispa-64", version, dk->nombre,
		 dk->modelo, ps->num, pc->num);
	if (ed_servidor)
		ui_texto("Al arrancar desde el disco, la consola le guiará paso a paso: la cuenta del administrador, el 2FA del Panel, la llave SSH, el dominio, los paquetes y el Panel.");
	if (gpt && pe && !strcmp(uefi, "64")) {
		if (msj[0] && strncmp(msj, "no ", 3) && strncmp(msj, "el firmware", 11))
			ui_texto("En el firmware (UEFI): %s. El equipo arrancará Hispa-64 solo; GRUB tiene el menú con las demás opciones%s.", msj,
				 windows_efi ? " y «Windows»" : "");
		else if (propia_esp)
			ui_texto("El firmware no ha dejado poner la entrada (%s), pero el disco arranca igual: lleva \\EFI\\BOOT\\BOOTX64.EFI.", msj[0] ? msj : "sin sus servicios");
		else
			ui_aviso("El firmware no ha dejado poner la entrada (%s): para arrancar Hispa-64, elíjalo en el menú de arranque del equipo (F12, F8 o Esc al encender) o póngalo primero en su configuración.",
				 msj[0] ? msj : "sin sus servicios");
	}
	if (fir && pe)
		ui_texto("GRUB va firmado: con Secure Boot encendido, arranca si la clave de esta imagen está inscrita en el firmware (en su «db»: castel/nucleo64/firma/LEEME.TXT)%s.",
			 windows_efi ? "; Windows, desde el menú de arranque del firmware" : "");
	if (core_lba)
		ui_texto("Por la BIOS (o el modo «Legacy»/CSM), GRUB está en el principio del disco%s.", windows_bios ? "; su menú tiene «Windows»" : "");
	ui_texto("Apague el equipo (Inicio › Apagar, o «salir» en el intérprete), quite la memoria USB o el CD y vuelva a encenderlo.");
	ui_dice("instalado en %s: sistema %s, casa %s, id %s, edición %s", dk->nombre, S, C, id, ed_servidor ? "servidor" : "escritorio");
	if (!con_args)
		ui_espera("Pulse Intro para acabar.");
	return 0;
}

/* ---- las pantallas ---- */
static void lista(void)
{
	int k, i;

	for (k = 0; k < n_discos; k++) {
		char t[32];
		h_tabla tb;

		tam_legible(discos[k].sectores * discos[k].sector, t, sizeof t);
		printf("%s: «%s», %s (%s), marcas %u\n", discos[k].nombre, discos[k].modelo, t, que_disco(&discos[k]), discos[k].marcas);
		if (!lee_tabla(discos[k].nombre, discos[k].sectores, discos[k].sector, &tb)) {
			char l[32];

			memcpy(&tabla, &tb, sizeof tb);
			for (i = 0; i < tb.n; i++) {
				char d[200];

				di_parte(&tb.p[i], d, sizeof d);
				printf("  %s\n", d);
			}
			tam_legible(tb.libre_n * tb.sector, l, sizeof l);
			printf("  tabla %s, libre: %s%s\n", tb.tabla == 2 ? "GPT" : tb.tabla == 1 ? "MBR" : "ninguna", l, tb.con_windows ? ", con Windows" : "");
		}
	}
}

/* [etapa 13] con --clave: la casa ya de varios usuarios, con el primero
 * (administrador, con su contraseña en Argon2id): lo de la casa, a la suya
 * (C/CUENTA), y la base (C/.hispa/usuarios), como la deja el núcleo al
 * pasar una casa de antes (Casa64.casa_migra); 0 bien */
static int cuenta_ya(const char *C, const char *usuario)
{
	static const char *dentro[] = { "Documentos", "Descargas", ".config" };
	cu_usuario u;
	char r[300], r2[300];
	FILE *f;
	unsigned k;

	memset(&u, 0, sizeof u);
	cu_cuenta_de(usuario, u.nombre);
	if (!u.nombre[0])
		snprintf(u.nombre, sizeof u.nombre, "usuario");
	snprintf(u.visible, sizeof u.visible, "%s", usuario);
	for (k = 0; u.visible[k]; k++)
		if (u.visible[k] == ':')
			u.visible[k] = ' ';
	u.uid = CU_PRIMER_UID;
	u.admin = 1;
	if (cu_hash(a_clave, u.clave, sizeof u.clave))
		return -1;
	cu_borra(a_clave, sizeof a_clave);
	snprintf(r, sizeof r, "%s/%s", C, u.nombre);
	if (mkdir(r, 0700) && errno != EEXIST)
		return -1;
	for (k = 0; k < sizeof dentro / sizeof dentro[0]; k++) {
		snprintf(r, sizeof r, "%s/%s", C, dentro[k]);
		snprintf(r2, sizeof r2, "%s/%s/%s", C, u.nombre, dentro[k]);
		if (rename(r, r2))
			return -1;
	}
	snprintf(r, sizeof r, "%s/.hispa", C);
	mkdir(r, 0700);
	snprintf(r, sizeof r, "%s/.hispa/usuarios", C);
	f = fopen(r, "w");
	if (!f)
		return -1;
	fprintf(f, "# Hispa-64: las cuentas (nombre:uid:administrador:nombre visible:contraseña, en Argon2id). Con USUARIOS, no a mano.\n");
	fprintf(f, "%s:%u:1:%s:%s\n", u.nombre, u.uid, u.visible, u.clave);
	if (fclose(f))
		return -1;
	ui_dice("la cuenta del primer usuario: «%s» (uid %u, administrador, con su contraseña en Argon2id), su casa %s/%s", u.nombre, u.uid, C, u.nombre);
	cu_borra(&u, sizeof u);
	return 0;
}

static int args_(const char *a, const char *nombre, char *d, int cabe)
{
	const char *p = strstr(a, nombre);
	int k = 0;

	if (!p)
		return 0;
	p += strlen(nombre);
	while (*p == ' ')
		p++;
	if (*p == '"') {
		p++;
		while (*p && *p != '"' && k < cabe - 1)
			d[k++] = *p++;
	} else {
		while (*p && *p != ' ' && k < cabe - 1)
			d[k++] = *p++;
	}
	d[k] = 0;
	return 1;
}

int ofi_principal(const char *args)
{
	const char *op[MAX_DISCOS + 1];
	char etiq[MAX_DISCOS][200], t[300], conf[64], usuario[64];
	int bien[MAX_DISCOS], n_bien = 0, k, i, e, modo;
	int ventana = args && strstr(args, "--ventana") != NULL;
	h_disco *dk;
	uint64_t minimo;

	srand((unsigned)time(NULL));
	if (args) {
		con_args = args_(args, "--disco", a_disco, sizeof a_disco);
		args_(args, "--modo", a_modo, sizeof a_modo);
		args_(args, "--confirma", a_confirma, sizeof a_confirma);
		con_usuario = args_(args, "--usuario", a_usuario, sizeof a_usuario);
		args_(args, "--clave", a_clave, sizeof a_clave);
		args_(args, "--edicion", a_edicion, sizeof a_edicion);
	}
	n_discos = lista_discos(discos, MAX_DISCOS);
	/* [etapa 13] con cuentas, solo uid 0 (la llamada 600 da EPERM a los demás): con ADMIN */
	if (n_discos < 0 && geteuid() != 0) {
		printf("INSTALAR: hace falta ser administrador: «ADMIN INSTALAR%s%s» (o, en el escritorio, «Instalar…» del menú Inicio)\n", args && args[0] ? " " : "", args ? args : "");
		return 1;
	}
	if (args && strstr(args, "--lista")) {
		if (n_discos < 0) {
			printf("INSTALAR: el núcleo no da la lista de los discos\n");
			return 1;
		}
		lista();
		return 0;
	}
	ui_inicia("INSTALAR", "Instalar Hispa-64 en un disco", ventana);
	ui_pantalla("Instalar Hispa-64 en un disco");
	ins = lee_todo("/HISPA64.INS", &ins_n);
	if (!ins)
		return mal("%s", "no está HISPA64.INS en la unidad (lo que hace falta para instalar: el núcleo y GRUB)");
	{
		uint64_t n;
		const uint8_t *v = tar_busca(ins, ins_n, "VERSION", &n);

		if (v && n < sizeof version) {
			memcpy(version, v, n);
			version[n] = 0;
			version[strcspn(version, "\r\n")] = 0;
		}
	}
	fir = lee_todo("/FIRMAS.TAR", &fir_n);
	if (lee_unidad() <= 0)
		return mal("%s", "no se puede leer la unidad en memoria");
	/* [fase 3] la edición: la del CD (EDICION.TXT), la de la línea o la del arranque («servidor») */
	{
		size_t n;
		uint8_t *d = lee_todo("/EDICION.TXT", &n);
		char ed[16] = "";

		if (d) {
			snprintf(ed, sizeof ed, "%.*s", (int)(n < 15 ? n : 15), (char *)d);
			free(d);
		}
		if (!strncmp(ed, "servidor", 8) || !strcmp(a_edicion, "servidor"))
			ed_servidor = 1;
		else if (!a_edicion[0]) {
			d = lee_todo("/etc/hispa-edicion", &n);
			if (d) {
				ed_servidor = n >= 8 && !memcmp(d, "servidor", 8);
				free(d);
			}
		}
		if (ed_servidor)
			ui_dice("la edición: Hispa-Servidor (%d paquetes del CD, %d servicios)", n_paq_cd, n_serv_u);
	}
	estado_de("uefi", uefi, sizeof uefi);
	estado_de("nvram", nvram, sizeof nvram);
	ui_dice("Hispa-64 %s: %d archivos en la unidad (%llu octetos); %s", version, n_arch, (unsigned long long)sis_oct,
		!strcmp(uefi, "64") ? (!strcmp(nvram, "1") ? "arrancado por UEFI (con sus variables)" : "arrancado por UEFI (sin sus variables)") : "arrancado por la BIOS");
	if (n_discos < 0)
		return mal("%s", "el núcleo no da la lista de los discos");
	ui_texto("Este programa copia Hispa-64 %s en un disco de este equipo, para que arranque solo, sin la memoria USB ni el CD.", version);
	minimo = sis_oct * 2 + 128 * MB + 512 * MB + (ed_servidor ? paq_oct * 2 : 0);
	for (k = 0; k < n_discos; k++) {
		char tm[32];

		dk = &discos[k];
		tam_legible(dk->sectores * dk->sector, tm, sizeof tm);
		if (dk->marcas & (DM_ARRANQUE | DM_CASA | DM_SISTEMA)) {
			ui_texto("No se instala en %s («%s», %s): %s.", dk->nombre, dk->modelo, tm,
				 dk->marcas & DM_SISTEMA ? "es donde está Hispa-64 instalado y en marcha" : "es el disco o la memoria con la que se ha arrancado");
			continue;
		}
		if (dk->sectores * dk->sector < minimo) {
			ui_texto("No se instala en %s («%s», %s): es pequeño.", dk->nombre, dk->modelo, tm);
			continue;
		}
		{
			h_tabla tb;
			char l[32];

			if (lee_tabla(dk->nombre, dk->sectores, dk->sector, &tb)) {
				snprintf(etiq[n_bien], sizeof etiq[0], "%s: %s «%s», %s (no se entiende lo que tiene)", dk->nombre, que_disco(dk), dk->modelo, tm);
			} else if (tb.n == 0) {
				snprintf(etiq[n_bien], sizeof etiq[0], "%s: %s «%s», %s, vacío", dk->nombre, que_disco(dk), dk->modelo, tm);
			} else {
				tam_legible(tb.libre_n * tb.sector, l, sizeof l);
				snprintf(etiq[n_bien], sizeof etiq[0], "%s: %s «%s», %s, %d particiones%s; libre: %s", dk->nombre, que_disco(dk), dk->modelo, tm,
					 tb.n, tb.con_windows ? " (con Windows)" : "", l);
			}
		}
		bien[n_bien] = k;
		op[n_bien] = etiq[n_bien];
		n_bien++;
	}
	if (!n_bien)
		return mal("%s", "no hay ningún disco donde instalar");
	/* ---- el disco ---- */
	if (con_args) {
		for (i = 0; i < n_bien; i++)
			if (!strcmp(discos[bien[i]].nombre, a_disco))
				break;
		if (i == n_bien)
			return mal("no se puede instalar en «%s» (no está o no vale)", a_disco);
		e = i;
		ui_dice("elegido por la línea: %s", a_disco);
	} else {
		e = ui_elige("¿En qué disco se instala?", op, n_bien);
		if (e < 0) {
			ui_fin();
			return 2;
		}
	}
	dk = &discos[bien[e]];
	if (lee_tabla(dk->nombre, dk->sectores, dk->sector, &tabla))
		memset(&tabla, 0, sizeof tabla);
	/* ---- qué hacer ---- */
	ui_pantalla("Lo que hay en el disco");
	{
		char tm[32], l[32];
		int opciones[3], n_op = 0, puede_libre;
		const char *op2[3];
		uint64_t libre = tabla.libre_n * dk->sector;

		tam_legible(dk->sectores * dk->sector, tm, sizeof tm);
		tam_legible(libre, l, sizeof l);
		ui_texto("%s: %s «%s», %s; tabla de particiones %s.", dk->nombre, que_disco(dk), dk->modelo, tm,
			 tabla.tabla == 2 ? "GPT" : tabla.tabla == 1 ? "MBR" : "ninguna");
		if (tabla.n == 0)
			ui_texto("Está vacío.");
		for (i = 0; i < tabla.n; i++) {
			di_parte(&tabla.p[i], t, sizeof t);
			ui_texto("Partición %s", t);
		}
		if (tabla.n)
			ui_texto("Espacio libre sin usar: %s.", l);
		puede_libre = tabla.n > 0 && tabla.tabla && libre >= minimo + (tabla.tabla == 2 ? 100 * MB : 0);
		if (puede_libre && tabla.tabla == 1 && (tabla.entradas_libres < 2 || tabla.hueco_mbr < 400))
			puede_libre = 0;
		if (puede_libre && tabla.tabla == 2 && tabla.entradas_libres < 3)
			puede_libre = 0;
		if (puede_libre) {
			op2[n_op] = "Instalar en el espacio libre, sin tocar lo que hay (las particiones de antes quedan como están)";
			opciones[n_op++] = 2;
		}
		op2[n_op] = tabla.n ? "Borrar el disco entero e instalar Hispa-64 (se pierde TODO lo que tiene)" : "Usar el disco entero (está vacío)";
		opciones[n_op++] = 1;
		op2[n_op] = "No instalar (salir)";
		opciones[n_op++] = 0;
		if (tabla.n && !puede_libre)
			ui_texto("(No se puede instalar en el espacio libre: %s.)", libre < minimo ? "no hay bastante (no se redimensiona nada)" : "la tabla no tiene entradas libres o no hay sitio para GRUB");
		if (tabla.tabla == 1 && puede_libre && !strcmp(uefi, "64"))
			ui_aviso("Este equipo ha arrancado por UEFI, pero el disco es MBR: en el espacio libre, Hispa-64 arrancará solo por la BIOS («Legacy» o CSM).");
		if (con_args) {
			modo = !strcmp(a_modo, "libre") ? 2 : !strcmp(a_modo, "todo") ? 1 : 0;
			for (i = 0; i < n_op && opciones[i] != modo; i++)
				;
			if (i == n_op || !modo)
				return mal("con este disco no se puede «--modo %s»", a_modo);
		} else {
			i = ui_elige("¿Qué se hace?", op2, n_op);
			if (i < 0 || !opciones[i]) {
				ui_fin();
				return 2;
			}
			modo = opciones[i];
		}
	}
	/* ---- la confirmación ---- */
	ui_pantalla("Antes de escribir nada");
	{
		char tm[32];
		const char *palabra = modo == 1 ? "BORRAR" : "INSTALAR";

		tam_legible(dk->sectores * dk->sector, tm, sizeof tm);
		ui_texto("El disco: %s, %s «%s», %s.", dk->nombre, que_disco(dk), dk->modelo, tm);
		if (modo == 1) {
			if (tabla.n) {
				ui_aviso("SE PIERDE TODO LO QUE HAY EN ESTE DISCO:");
				for (i = 0; i < tabla.n; i++) {
					di_parte(&tabla.p[i], t, sizeof t);
					ui_aviso("la partición %s", t);
				}
			}
			ui_texto("Se hacen cuatro particiones nuevas: la de arranque de la BIOS (1 MB), la EFI (100 MB), la del sistema y la casa (lo que quede).");
		} else {
			char l[32];

			tam_legible(tabla.libre_n * dk->sector, l, sizeof l);
			ui_texto("No se pierde nada: las %d particiones de antes quedan intactas (el núcleo no deja escribir dentro de ellas).", tabla.n);
			ui_texto("En el espacio libre (%s) se hacen la partición del sistema y la casa%s.", l,
				 tabla.tabla == 2 ? "; GRUB va a la partición EFI que ya hay (\\EFI\\HISPA64, al lado de lo de Windows)" : "; GRUB, en el principio del disco (para la BIOS), con «Windows» en su menú");
		}
		snprintf(t, sizeof t, "Para seguir, escriba %s (en mayúsculas) y pulse Intro; cualquier otra cosa, no se hace nada:", palabra);
		if (con_args) {
			snprintf(conf, sizeof conf, "%s", a_confirma);
			ui_dice("la confirmación, por la línea: «%s»", conf);
		} else if (ui_pide(t, conf, sizeof conf)) {
			ui_fin();
			return 2;
		}
		if (strcmp(conf, palabra)) {
			ui_pantalla("No se ha instalado");
			ui_texto("No se ha escrito «%s»: no se ha tocado nada del disco.", palabra);
			ui_dice("sin confirmar («%s»): nada tocado", conf);
			if (!con_args)
				ui_espera("Pulse Intro para salir.");
			ui_fin();
			return 2;
		}
		/* [0.13.0, U2] como uid 0 en una ventana del escritorio con cuentas
		 * (VENTANAS lo ha arrancado así): lo escrito en la ventana lo puede
		 * haber puesto otro programa de la sesión (la memoria compartida);
		 * otra vez la contraseña, en la pantalla de VENTANAS */
		{
			char q[160];

			snprintf(q, sizeof q, "%s %s (%s, «%s», %s)", modo == 1 ? "borrar todo el disco" : "instalar en lo libre de",
				 dk->nombre, que_disco(dk), dk->modelo, tm);
			if (ui_confirma_admin(q) == 0) {
				ui_pantalla("No se ha instalado");
				ui_texto("Sin la contraseña de un administrador: no se ha tocado nada del disco.");
				ui_dice("sin la contraseña de un administrador: nada tocado");
				if (!con_args)
					ui_espera("Pulse Intro para salir.");
				ui_fin();
				return 2;
			}
		}
		ui_dice("confirmado: «%s» (%s, %s)", conf, dk->nombre, modo == 1 ? "todo el disco" : "solo lo libre");
	}
	/* ---- el primer usuario ---- */
	usuario[0] = 0;
	if (ed_servidor) {
		/* [fase 3] la cuenta la crea la consola del servidor (la primera entrada) */
		if (con_args && con_usuario)
			snprintf(usuario, sizeof usuario, "%s", a_usuario);
	} else if (con_args) {
		if (con_usuario)
			snprintf(usuario, sizeof usuario, "%s", a_usuario);
	} else {
		ui_pantalla("El primer usuario");
		ui_texto("La casa (/casa) es donde se guarda lo de cada uno: Documentos, Descargas, lo del navegador.");
		ui_texto("Con un nombre, será quien administra el equipo: al arrancar el escritorio la primera vez, pondrá su contraseña (luego se crean más cuentas con USUARIOS).");
		if (ui_pide("¿Cómo se llama quien va a usar el equipo? (Intro, sin nada: la casa de siempre, sin nombre)", usuario, sizeof usuario)) {
			ui_fin();
			return 2;
		}
	}
	k = instala(dk, modo, usuario);
	ui_fin();
	free(ins);
	return k;
}
