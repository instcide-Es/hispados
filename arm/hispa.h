/* hispa.h - lo común del núcleo de Hispa-ARM (etapas 0, 1 y la red): direcciones de la
 * Raspberry Pi 3 (BCM2837/BCM2837B0), los registros y las funciones de cada
 * parte.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_ARM_H
#define HISPA_ARM_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef long long          i64;
typedef unsigned long      usize;

#include "version.h"	/* HISPA_ARM_VERSION, la serie y la etapa */
typedef int                i32;

/* ---- Lo que NO es para la placa (K-8, A-1 y A-2 de la auditoría) ----
 * Las claves de pruebas, el vigilante simulado, el apaño para el DWC2 de QEMU
 * y las construcciones de prueba son SOLO de los núcleos de QEMU (make
 * CLAVES=pruebas). Este fichero lo incluyen todos los .c, así que el #error
 * salta en CUALQUIERA que se compile con una de esas cosas sin las claves de
 * pruebas (no solo en actualiza.c), y cada cosa deja en su .o una marca
 * «HISPA-NO-PLACA:…» que las herramientas buscan en kernel8.img
 * (tools/arm_paquete.py: no_vale_para_placa): con ella no hay imagen para la
 * placa ni se prepara nada para firmar, aunque el objeto sea uno viejo que se
 * quedó en la carpeta. */
#if (defined(VIGILANTE_SIMULADO) || defined(DWC2_DE_QEMU) || defined(PRUEBA_CUELGUE) || \
     defined(PRUEBA_SIN_CMDLINE) || defined(PRUEBA_EXCEPCION) || defined(PRUEBA_FIRMA_LENTA) || \
     defined(PRUEBA_USB_FALLOS) || defined(PRUEBA_CORTE)) && \
    !defined(CLAVES_PRUEBAS)
#error "el vigilante simulado, el DWC2 de QEMU y las construcciones de prueba, solo con CLAVES_PRUEBAS (K-8)"
#endif
#define MARCA_NO_PLACA(nombre, que) \
	static const char nombre[] __attribute__((used)) = "HISPA-NO-PLACA:" que

/* Lo que va a la placa: todo lo que depende de la Raspberry Pi 3 está aquí y
 * en serie.c/buzon.c/tiempo.c; el resto (pantalla, letra, formato) no sabe de
 * qué placa es, para llevarlo luego a otras (y a RISC-V). */
#define PERIF_BASE   0x3F000000UL     /* periféricos (en la 4 es 0xFE000000) */
#define LOCAL_BASE   0x40000000UL     /* lo propio de cada núcleo (BCM2836) */

#define GPIO_BASE    (PERIF_BASE + 0x200000)
#define GPFSEL1      (GPIO_BASE + 0x04)
#define GPFSEL2      (GPIO_BASE + 0x08)
#define GPSET0       (GPIO_BASE + 0x1C)
#define GPCLR0       (GPIO_BASE + 0x28)
#define GPPUD        (GPIO_BASE + 0x94)
#define GPPUDCLK0    (GPIO_BASE + 0x98)

/* el controlador de interrupciones de la GPU (las de los periféricos) */
#define IRQ_PEND1    (PERIF_BASE + 0xB204)
#define IRQ_PEND2    (PERIF_BASE + 0xB208)
#define IRQ_ACTIVA1  (PERIF_BASE + 0xB210)
#define IRQ_ACTIVA2  (PERIF_BASE + 0xB214)

static inline void escribe32(usize dir, u32 v) { *(volatile u32 *)dir = v; }
static inline u32  lee32(usize dir) { return *(volatile u32 *)dir; }
static inline void barrera(void) { __asm__ volatile("dsb sy" ::: "memory"); }

/* cadena.c */
void *memset(void *d, int c, usize n);
void *memcpy(void *d, const void *s, usize n);
usize largo(const char *s);
/* formato: %s %d %u %x %X %02u %-20s ... (ancho con ceros o espacios; %s
 * cuenta letras UTF-8), %c, %%.
 * Escribe en b (de n octetos) y devuelve lo escrito. */
int formato(char *b, int n, const char *f, ...);
typedef __builtin_va_list va_list;
int formato_v(char *b, int n, const char *f, va_list a);
/* A-1 (etapa 1): las letras lin[0..n) en UTF-8, en b (de tam octetos), con
 * su cero. Solo letras enteras: si la siguiente no cabe con el cero, se para
 * ahí. Nunca escribe en b[tam] ni más allá (con tam <= 0 no escribe nada).
 * Devuelve los octetos escritos sin el cero. Con tam = n*4 + 1 caben todas. */
int utf8_de_letras(char *b, int tam, const u32 *lin, int n);

/* serie.c */
void serie_inicia(u32 reloj_core, u32 reloj_uart);
void serie_reajusta(u32 reloj_core);     /* el reloj de la GPU ha cambiado */
void serie_letra(char c);
void serie_texto(const char *s);
void serie_dice(const char *f, ...);     /* formato + «\r\n» */
const char *serie_patas(void);           /* qué UART está en GPIO 14/15 */
const char *serie_consola(void);         /* por cuál se escribe (la que lee) */
int  serie_lee(void);                    /* un octeto recibido, o -1 */
int  serie_hay(void);                    /* 1 si hay algo recibido */
u32  serie_perdidos(void);               /* octetos perdidos (cola llena) */
void serie_irq(void);                    /* desde irq_atiende() */
void serie_sondea(void);                 /* desde el bucle, por si acaso */
void serie_espera_vacia(void);           /* que salga lo que queda */
void serie_solo_pl011(const char *s);    /* solo por la PL011 (las marcas del vigilante simulado, en QEMU) */
/* lo que sale por la serie se repite en la pantalla (terminal.c); lo de
 * antes de tener pantalla se guarda y se repite al conectar */
void serie_conecta_eco(void (*eco)(char c));
void serie_desconecta_eco(void);

/* buzon.c: el buzón de la GPU (propiedades del firmware) */
int buzon_llama(volatile u32 *msg);        /* 1 si la GPU contestó bien */
int buzon_etiqueta(u32 etiqueta, u32 *datos, int n_ent, int n_sal);
/* cómo fue la última llamada: el motivo (texto), el código de la respuesta y los ms */
const char *buzon_ultimo(u32 *codigo, u32 *ms);
void buzon_gpio_expansor(u32 pata, u32 estado);

/* placa.c: los datos de la placa, lo que cambia (temperatura, frecuencia,
 * alimentación), el monitor (EDID) y el vigilante (reiniciar) */
typedef struct {
	u32 revision, modelo, firmware;
	u32 rsts;		/* PM_RSTS al arrancar (por qué se reinició) */
	u32 serie_lo, serie_hi;
	u32 arm_base, arm_tam, gpu_base, gpu_tam;
	u32 reloj_core, reloj_uart;
	int tipo;		/* el campo «tipo» del código de revisión, o -1 */
	int nivel_entrada;	/* EL en que entró */
	char nombre[64], detalle[96], cpu[24];
} Placa;
extern Placa placa;
typedef struct {
	u32 temp, temp_max;		/* milésimas de grado */
	u32 arm, arm_max, arm_min, arm_medida;	/* Hz */
	u32 aviso;			/* «get throttled» */
	int hay_aviso;
} Vivo;
extern Vivo vivo;
typedef struct {
	u32 senal_ancho, senal_alto;	/* la señal HDMI (lo que da el firmware) */
	int hay_edid;			/* el firmware ha dado el EDID */
	char fabricante[4], nombre[16];
	u32 ancho, alto, hz;		/* la resolución propia del monitor */
	u32 fb_ancho, fb_alto;		/* lo que se pide de framebuffer */
	const char *origen;		/* de dónde sale ese tamaño */
	int distinta;			/* la señal no es la del monitor */
} Monitor;
extern Monitor monitor;
enum { FREC_MAXIMA, FREC_MINIMA };
#define CALOR_FRENA   80000		/* a 80 °C, a la mínima */
#define CALOR_SUELTA  70000		/* por debajo de 70 °C, a la máxima */
extern int frec_modo, frec_frenada;
u32  placa_pide1(u32 etiqueta, u32 ent);
void placa_lee(int nivel);
void placa_vivo(void);
void monitor_lee(void);
void frecuencia_modo(int modo);		/* pone la máxima o la mínima */
void frecuencia_vigila(void);		/* cada segundo: el calor */
void placa_reinicia(void) __attribute__((noreturn));
/* el vigilante (PM_WDOG/PM_RSTC), para la carga por red (0.0.7). OJO (K-1):
 * vigilante_arma() solo se llama desde refresca() y salta() de actualiza.c */
void vigilante_arma(void);		/* lo arma (o lo refresca) al máximo: ~16 s */
int  vigilante_para(void);		/* lo para; 1 si PM_RSTC queda sin «reinicio» */
int  vigilante_armado_de_verdad(void);	/* lo que dice PM_RSTC */
int  vigilante_particion_cero(void);	/* pone a 0 los bits de partición de PM_RSTS; 1 si quedan a 0 */
u32  vigilante_rsts(void);
void placa_para(void) __attribute__((noreturn));
void grados(char *b, int n, u32 mili);
void megahercios(char *b, int n, u32 hz);
const char *alimentacion(u32 *tinta_mala);

/* pantalla.c */
typedef struct {
	u32 *pix; u32 ancho, alto, paso;  /* paso en píxeles */
	int rgb;                           /* 1: R en el octeto bajo */
} Pantalla;
extern Pantalla pant;
int  pantalla_inicia(u32 ancho, u32 alto);   /* 1 si hay framebuffer */
u32  pantalla_direccion(void);
u32  color(u32 r, u32 g, u32 b);
void rect(int x, int y, int w, int h, u32 c);
/* pinta texto UTF-8 con la letra 8x16 a escala e; devuelve la x final */
int  texto(int x, int y, const char *s, int e, u32 tinta, u32 fondo);
int  texto_ancho(const char *s, int e);
void letra_pinta(int x, int y, u32 unicode, int e, u32 tinta, u32 fondo);

/* terminal.c: la zona de la pantalla que repite la consola serie */
void terminal_inicia(int x, int y, int w, int h, int e, u32 tinta, u32 fondo, u32 cursor);
void terminal_letra(char c);
void terminal_refresca(void);		/* lo pendiente (tras desplazar) */
void terminal_limpia(void);
void terminal_tapa(int si);		/* 1: no pintar (otra cosa ocupa su sitio) */

/* consola.c: la línea con edición (varias consolas: la de la serie y la
 * remota, cada una con su línea, su historial y su salida); ordenes.c: el
 * intérprete. Las órdenes escriben con con_letra/con_texto/con_dice, que
 * van a la consola que las está ejecutando (con_actual). */
#define CONSOLA_INDICADOR "Hispa-ARM> "
#define CONSOLA_MAXL  66	/* «Hispa-ARM> » (11) + 66 + cursor < 80 */
#define CONSOLA_NHIST 16
typedef struct Consola {
	void (*sal)(char c);		/* por dónde sale lo escrito */
	void (*ctrl_d)(void);		/* Ctrl+D con la línea vacía (o nada) */
	int remota;			/* 1: la de la red (para «salir») */
	u64 ultima;			/* segundo de la última tecla */
	u32 lin[CONSOLA_MAXL], borrador[CONSOLA_MAXL];
	int n, pos, nborrador;
	u32 hist[CONSOLA_NHIST][CONSOLA_MAXL];
	int hist_n[CONSOLA_NHIST], nh, hb;
	int ansi, ansi_num, ss3;	/* las secuencias de escape a medias */
	u32 cp, minimo;
	int faltan, tras_cr;
} Consola;
extern Consola con_serie, *con_actual;
void con_letra(char c);
void con_texto(const char *s);			/* «\n» sale como «\r\n» */
void con_dice(const char *f, ...);		/* formato + «\r\n» */
void consola_inicia(Consola *k, void (*sal)(char c));
void consola_octeto(Consola *k, int b);
int  consola_ociosa(u64 segundos);	/* la de la serie: vacía y sin teclear hace rato */
void consola_aviso(const char *s);	/* un aviso en la de la serie sin romper la línea */
void consola_aviso_en(Consola *k, const char *s);
/* lo mismo sin apuntarlo en el diario (el «Vive» de cada minuto, los recuadros) */
void consola_aviso_crudo(Consola *k, const char *s);
void ordenes_ejecuta(char *linea);
int  ordenes_completa(const char *prefijo, const char **unica);
extern u64 consola_ultima_tecla;	/* segundo de la última tecla (la serie) */
void pinta_parado(void);		/* principal.c: el aviso de «apaga» */

/* charla.c (0.0.6): los mensajes entre la pantalla y la consola remota, y el
 * diario de la consola de la pantalla (lo escrito y lo contestado) */
extern int diario_captura;		/* 1: lo que sale por la de la pantalla, al diario */
void diario_apunta(const char *s);	/* una o más líneas (\n); se tapa la clave */
void diario_letra(char c);		/* lo que contesta una orden, letra a letra */
void diario_fin(void);			/* acabó la orden: lo que quede de línea */
void charla_mensaje(const char *texto);	/* «mensaje»: con_actual dice de qué lado */
void charla_mensajes(void);
void charla_diario(int narg, char **arg);
int  charla_sin_leer(void);		/* de la pantalla, sin ver por la remota */

/* tiempo.c */
extern volatile u64 tics;              /* interrupciones del temporizador */
u64  reloj_frecuencia(void);
u64  reloj_cuenta(void);
void reloj_interrupciones(int por_segundo);
void led_inicia(int directo);          /* directo: GPIO 29 (3B+) */
void led_pon(int encendido);
enum { LED_PARPADEA, LED_ENCENDIDO, LED_APAGADO };
void led_modo(int modo);
int  led_modo_actual(void);
void led_actualiza(u64 cuenta);        /* desde el bucle (la 3B, por el buzón) */
void reloj_para(void);                 /* sin interrupciones del temporizador */
u64  segundos_encendido(void);
void irq_atiende(void);
void irq_desde_cero(void);             /* todas las fuentes de interrupción, apagadas (S-5) */
void espera_us(u32 us);
void reloj_eventos(void);              /* el flujo de eventos (despierta wfe ~1 ms) */

/* principal.c */
void principal(u64 nivel, u64 dtb, u64 magia, u64 bloque);

/* excepcion.c */
void excepcion(u64 tipo, u64 esr, u64 elr, u64 far, u64 spsr, u64 lr, u64 sp);
extern int pantalla_lista;

static inline void irq_abre(void)   { __asm__ volatile("msr daifclr, #2" ::: "memory"); }
static inline void irq_cierra(void) { __asm__ volatile("msr daifset, #2" ::: "memory"); }
static inline void espera_interrupcion(void) { __asm__ volatile("dsb sy; wfi" ::: "memory"); }
static inline void espera_evento(void) { __asm__ volatile("dsb sy; wfe" ::: "memory"); }

/* los límites del núcleo (enlace.ld) */
extern char _start[], __bss_inicio[], __bss_fin[], __pila_cima[];

#endif
