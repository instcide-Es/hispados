/* pentium.h - ACPI.BIN, el servicio de ACPI de Hispa-Pentium: las llamadas al
 * núcleo y lo que se le da (la misma estructura que Energía en
 * castel/nucleo32/energia.cas: si cambia una, la otra).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef PENTIUM_ACPI_H
#define PENTIUM_ACPI_H
#include "nucleo.h"

/* ---- las llamadas al sistema (int 0x80) ---- */
#define SC_ESCRIBIR 1
#define SC_DORMIR 3
#define SC_TICS 4
#define SC_ABRIR 7
#define SC_CERRAR 9
#define SC_ARGUMENTOS 14
#define SC_MAS_MEMORIA 17
#define SC_ESCRIBIR_ARCHIVO 18
#define SC_CREAR_CARPETA 23	/* (TERMO) \\TERMO\\EQUIPO */
#define SC_CORTE 29		/* Ctrl+C: lo atiende el programa (no se le acaba) */
#define SC_SERIE 61		/* solo al puerto serie */
#define SC_PUERTO 150		/* EBX puerto, ECX valor, EDX octetos | ES_ESCRIBE -> lo leído */
#define SC_MEMORIA 151		/* EBX física, ECX octetos -> dónde se ve en el programa (0: no se puede) */
#define SC_PCI 152		/* EBX dirección (como en CF8h; bits 0-1: el octeto), ECX valor, EDX octetos | ES_ESCRIBE */
#define SC_SERVICIO 153		/* EBX struct pe_energia (o 0), ECX tics que esperar como mucho -> la orden */
#define SC_DISPOSITIVO 156	/* (dispositivos) EBX struct pe_dispositivo, ECX 0 apuntar / 1 olvidar los suyos */
#define SC_I2CHID 159		/* (I2CHID) EBX struct pe_i2chid; 0: ya están todas */
#define SC_SDHCI 160		/* (SDHCI) EBX struct pe_sdhci; 0: ya están todas */
#define SC_AVISO 161		/* (TÁCTIL 2) EBX un texto (página 437; «\n» parte las líneas, hasta 4 y 199 letras): en grande en la pantalla. ECX = 1: es el de «aprendido, apague y encienda»: en un portátil con ACPI en marcha no hace falta y no se pinta (da 2) */
#define SC_ACPITEXTO 162	/* (INFORME-TODO) EBX 0, ECX el texto de todo lo de ACPI, EDX su largo: el núcleo lo guarda para DISPOSIT.BIN */
#define ES_ESCRIBE 0x100
#define ES_CMOS 0x200		/* (0.8.29) SC_PUERTO: EBX el índice de la CMOS; se lee o escribe su dato de una vez */
#define ES_ERROR(r) ((r) >= 0xFFFFFFF0u)

void mq_pon_rsdp(u32 d);
void mq_pon_smbios(u32 d);	/* (UEFI) el SMBIOS que dice el núcleo («smbios=») */
u32 mq_smbios(void);		/* (UEFI) su punto de entrada: el dicho o el de F0000h-FFFFFh (0: no hay) */	/* (UEFI) la RSDP que dice el núcleo («rsdp=»): maquina.c */

/* las órdenes del núcleo (SC_SERVICIO) */
#define ORDEN_NADA 0
#define ORDEN_APAGAR 1
#define ORDEN_REINICIAR 2
#define ORDEN_SIN_ARCHIVOS 3	/* no escribir más en el disco (el núcleo lo va a vaciar para apagar) */

/* lo que el servicio responde (pe_energia.respuesta) */
#define RESP_NADA 0
#define RESP_PARADO 1		/* (reiniciar) el controlador embebido avisado; ya no se toca ACPI */
#define RESP_FALLO 2		/* (apagar) se ha pedido S5 y el equipo sigue encendido */

int nucleo_llamada(u32 f, u32 dir_pet);

static inline u32 sc(u32 n, u32 a, u32 b, u32 c)
{
	u32 r;

	__asm__ __volatile__("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}

/* la batería y lo que hace falta para apagar y reiniciar, para el núcleo */
#define PE_VERSION 4		/* (PANEL) la 2 lleva «boton»; (ADMIN-TAREAS) la 3, «mw» y «bat_estado»; (TAPA) la 4, «tapa» */
struct pe_energia {
	u32 version;		/* PE_VERSION */
	u32 fase;		/* FASE_... de llamadas.h */
	u32 nbat;		/* baterías puestas */
	u32 pct;		/* 0..100; FFh no se sabe */
	u32 ca;			/* 0 sin cable, 1 con cable, FFh no se sabe */
	u32 cargando;		/* 1 cargando */
	u32 minutos;		/* lo que queda; FFFFh no se sabe */
	u32 estado;		/* 0 alta, 1 baja, 2 crítica, 3 cargando, FFh */
	u32 lecturas;		/* cuántas lecturas completas van (para ver que cambia) */
	u32 salud_pct;		/* guarda llena / guardaba nueva, en %; FFh no se sabe */
	u32 salud_n;		/* baterías con salud */
	u32 unidad;		/* 0 mWh, 1 mAh */
	u32 diseno, llena;	/* las de todas las baterías con salud, sumadas */
	u32 ciclos1, ciclos2;	/* ciclos de carga de la primera y la segunda; FFFFh no se sabe */
	u32 s5;			/* 1: se sabe apagar (lo de abajo vale) */
	u32 pm1a_cnt, pm1b_cnt;	/* puertos de PM1a_CNT y PM1b_CNT (0: no hay) */
	u32 slp_typa, slp_typb;	/* lo de \_S5 */
	u32 smi_cmd, acpi_enable;	/* para pasar a modo ACPI (0: no hace falta) */
	u32 reset_esp;		/* el registro de reinicio de la FADT: 0 memoria, 1 E/S, 2 PCI, FFh no hay */
	u32 reset_dir;		/* (PCI: bus << 16 | disp << 11 | func << 8 | registro) */
	u32 reset_valor;
	u32 respuesta;		/* RESP_... */
	u32 sin_archivos;	/* 1: ya no se escribe en el disco (ORDEN_SIN_ARCHIVOS) */
	u32 boton;		/* (PANEL) las veces que se ha pulsado el botón de encendido (PWRBTN_STS de PM1) */
	/* (ADMIN-TAREAS, versión 3) lo que gasta o carga la batería ahora (de
	 * _BST: el ritmo; con mAh, por el voltaje), para el Administrador de
	 * tareas; el núcleo lo lee solo si version >= 3 */
	u32 mw;			/* mW; FFFFFFFFh no se sabe */
	u32 bat_estado;		/* los bits 0 (se descarga) y 1 (carga) de _BST de todas */
	/* (TAPA, versión 4) la tapa del portátil (PNP0C0D, _LID), mirada por
	 * sondeo: 0 abierta, 1 cerrada, FFh no hay o no se sabe */
	u32 tapa;
};

/* (dispositivos) lo que el servicio ha hallado en el espacio de nombres de
 * ACPI, para el Administrador de dispositivos (la llamada 156). La misma
 * ficha que Dispositivo de castel/nucleo32/dispositivos.cas (320 octetos):
 * si cambia una, la otra. */
#define DISP_BUS_ACPI 3
#define DISP_SIN_CONTROLADOR 0
#define DISP_FUNCIONA 1
#define DISP_NO_HACE_FALTA 4
#define DISP_PUERTOS 1
#define DISP_MEMORIA 2
struct pe_recurso {
	u32 clase, base, largo;
};
struct pe_dispositivo {
	u32 bus, direccion, padre, fabricante, producto, clase, subsistema, revision;
	u32 estado, irq, n_recursos, dato1, dato2, dato3;
	struct pe_recurso recursos[6];
	char pnp[16], controlador[16], nombre[48], marca[32], detalle[80];
};

/* (I2CHID) un dispositivo HID sobre I2C (PNP0C50) que ha hallado el servicio
 * (acpi/pentium/i2chid.c), para el núcleo (la llamada 159). La misma ficha
 * que Ficha_i2c de castel/nucleo32/i2chid.cas (196 octetos): si cambia una,
 * la otra. */
#define PE_I2CHID_VERSION 2	/* (TÁCTIL) la 2 lleva la controladora de modo ACPI (224 octetos) */
#define I2CHID_MAX 8
struct pe_i2chid {
	u32 version;		/* PE_I2CHID_VERSION */
	u32 sta;		/* su _STA (0x0F si no lo tiene) */
	u32 pci;		/* la controladora: bus << 16 | disp << 11 | func << 8; FFFFFFFFh no se sabe */
	u32 adr;		/* el _ADR de la controladora */
	u32 esclavo, velocidad, diez;	/* del I2cSerialBus */
	u32 registro;		/* el del descriptor HID (_DSM, función 1); FFFFFFFFh no lo dice */
	u32 ss[3], fm[3];	/* SSCN y FMCN de la controladora: alto, bajo, retención (0: no hay) */
	u32 gpio_pin, gpio_modo;	/* su GpioInt (FFFFFFFFh: no tiene); modo: disparo | polaridad << 8 */
	u32 origen;		/* bit 0: el I2cSerialBus no viene del _CRS sino de un ResourceTemplate suyo; bit 1: «pci» por el nombre; bit 2: la controladora es su padre (la de su I2cSerialBus no existe: «NULL») */
	char ruta[48], hid[16], cid[16], fuente[48];
	/* (TÁCTIL) la controladora de modo ACPI (Bay Trail: 80860F41), si lo es */
	u32 base, base1;	/* sus zonas: los registros y la copia de su configuración PCI (0: es del PCI) */
	u32 irq, uid, khz;	/* su interrupción, su _UID (I2C1 a I2C7) y el reloj del bloque (kHz) */
	u32 sem;		/* su _SEM: 1, comparte el bus con la PUNIT */
	u32 gpio_reg;		/* el registro de la patilla de su GpioInt (PAD_VAL de Bay Trail; 0: no se sabe) */
};
int i2chid_busca(struct pe_i2chid *f, int cabe);

/* (TÁCTIL) las I2C de LPSS en modo ACPI (acpi/pentium/lpss.c): Bay Trail
 * (80860F41) y Cherry Trail (808622C1) */
#define LPSS_MAX 8
struct pe_lpss {
	u32 uid, sta, base, base1, irq, khz, sem;
	u32 ss[3], fm[3];
	u32 privado, reinicio;	/* lo que decían sus registros 800h y 804h */
	int ps0;		/* 0 sin _PS0; 1 hecho; -1 falla */
	char ruta[48];
	void *h;
};
/* ¿es «h» una I2C de modo ACPI? La pone en marcha (su _PS0, el reinicio de
 * LPSS) la primera vez. NULL si no */
struct pe_lpss *lpss_de(void *h);
void lpss_ps0(void *h);	/* el _PS0 de uno de sus aparatos, con las patillas apuntadas */
/* \I2C.TXT: lo que hace falta para la pantalla táctil sin ACPI (y los
 * demás aparatos de esas I2C). lpss_texto lo deja en «t» (da su largo) */
int lpss_texto(char *t, int cabe, const struct pe_i2chid *f, int n);
int lpss_aprende(const struct pe_i2chid *f, int n);	/* 1: \\I2C.TXT escrito entero */
/* (la batería del Acer One 10) las OperationRegion GenericSerialBus por
 * esas I2C */
void lpss_gsb(void);
/* (sdio.c) las regiones GeneralPurposeIo, grabar lo escrito y el registro de una patilla */
void gpio_manejador(void);
void gpio_graba(void);
int gpio_grabado(const u32 **dir, const u32 **val, const u32 **ms);
u32 gpio_registro(const char *ruta, u32 pin);
/* (0.8.12) «fichaequipo»: en el registro (ACPI.TXT), los aparatos de las I2C y
 * los de pantalla táctil y acelerómetro conocidos, con _HID, _CID, _STA y _CRS;
 * solo leer (acpi/pentium/i2chid.c) */
void i2c_lista(void);

/* (SDHCI) una controladora SD/eMMC de «modo ACPI» que ha hallado el
 * servicio (acpi/pentium/sdhci.c), para el núcleo (la llamada 160). La misma
 * ficha que Ficha_sdhci de castel/nucleo32/usuario.cas (108 octetos): si
 * cambia una, la otra. */
#define PE_SDHCI_VERSION 1
#define SDHCI_MAX 6
#define SDHCI_NOSE 0
#define SDHCI_EMMC 1
#define SDHCI_SDIO 2
#define SDHCI_SD 3
struct pe_sdhci {
	u32 version;		/* PE_SDHCI_VERSION */
	u32 sta;		/* su _STA (0x0F si no lo tiene) */
	u32 base, largo;	/* la memoria de su _CRS (0: no la dice) */
	u32 irq;		/* la de su _CRS (FFFFFFFFh: no la dice) */
	u32 clase;		/* SDHCI_... (por el _HID y el _UID) */
	u32 ps0;		/* 0 sin _PS0; 1 ejecutado; 2 falla */
	char ruta[48], hid[16], uid[16];
};
int sdhci_busca(struct pe_sdhci *f, int cabe);
/* (RTL8723BS) la SDIO del Wi-Fi: su _PS0 y el de su hijo (con las patillas
 * GPIO de Bay Trail) y lo aprendido, a \SDIO.TXT (acpi/pentium/sdio.c);
 * con «sinsdio», no se toca */
void sdio_aprende(void *h, struct pe_sdhci *f);
/* (BT-UART) las UART de LPSS en modo ACPI (80860F0A) y su Bluetooth (OBDA8723:
 * la Realtek RTL8723BS), a \\UART.TXT (acpi/pentium/uart.c) */
int uart_texto(char *t, int cabe);
int uart_aprende(void);	/* 1: \\UART.TXT escrito entero */
extern int sdhci_sin_sdio;
/* (INFORME-TODO) todo lo que dice ACPI del equipo, en texto (acpi/pentium/todos.c):
 * las tablas (solo sus nombres) y todos los dispositivos, con su _CRS */
int todos_texto(char *t, int cabe, int equipo);
void todos_al_nucleo(void);	/* al núcleo (la 162), para el informe de DISPOSIT.BIN */
int todos_aprende(void);	/* aprendiendo: a \\ACPIDISP.TXT (1: escrito entero) */
/* (SONIDO-BT) el sonido LPE de Bay Trail y su códec por I2C, a \\LPE.TXT (acpi/pentium/lpe.c) */
int lpe_texto(char *t, int cabe);
int lpe_aprende(void);

#endif
