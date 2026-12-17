/* hispa.h - lo común del núcleo de Hispa-ARM (etapa 0): direcciones de la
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

#define HISPA_ARM_VERSION "0.0.1"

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

static inline void escribe32(usize dir, u32 v) { *(volatile u32 *)dir = v; }
static inline u32  lee32(usize dir) { return *(volatile u32 *)dir; }
static inline void barrera(void) { __asm__ volatile("dsb sy" ::: "memory"); }

/* cadena.c */
void *memset(void *d, int c, usize n);
void *memcpy(void *d, const void *s, usize n);
usize largo(const char *s);
/* formato: %s %d %u %x %X %02u ... (ancho con ceros o espacios), %c, %%.
 * Escribe en b (de n octetos) y devuelve lo escrito. */
int formato(char *b, int n, const char *f, ...);
typedef __builtin_va_list va_list;
int formato_v(char *b, int n, const char *f, va_list a);

/* serie.c */
void serie_inicia(u32 reloj_core, u32 reloj_uart);
void serie_letra(char c);
void serie_texto(const char *s);
void serie_dice(const char *f, ...);     /* formato + «\r\n» */
const char *serie_patas(void);           /* qué UART está en GPIO 14/15 */

/* buzon.c: el buzón de la GPU (propiedades del firmware) */
int buzon_llama(volatile u32 *msg);        /* 1 si la GPU contestó bien */
int buzon_etiqueta(u32 etiqueta, u32 *datos, int n_ent, int n_sal);
void buzon_gpio_expansor(u32 pata, u32 estado);

/* pantalla.c */
typedef struct {
	u32 *pix; u32 ancho, alto, paso;  /* paso en píxeles */
	int rgb;                           /* 1: R en el octeto bajo */
} Pantalla;
extern Pantalla pant;
int  pantalla_inicia(void);            /* 1 si hay framebuffer */
u32  color(u32 r, u32 g, u32 b);
void rect(int x, int y, int w, int h, u32 c);
/* pinta texto UTF-8 con la letra 8x16 a escala e; devuelve la x final */
int  texto(int x, int y, const char *s, int e, u32 tinta, u32 fondo);
int  texto_ancho(const char *s, int e);

/* tiempo.c */
extern volatile u64 tics;              /* interrupciones del temporizador */
u64  reloj_frecuencia(void);
u64  reloj_cuenta(void);
void reloj_interrupciones(int por_segundo);
void led_inicia(int directo);          /* directo: GPIO 29 (3B+) */
void led_pon(int encendido);
void irq_atiende(void);
void espera_us(u32 us);

/* excepcion.c */
void excepcion(u64 tipo, u64 esr, u64 elr, u64 far, u64 spsr);
extern int pantalla_lista;

static inline void irq_abre(void)   { __asm__ volatile("msr daifclr, #2" ::: "memory"); }
static inline void irq_cierra(void) { __asm__ volatile("msr daifset, #2" ::: "memory"); }

#endif
