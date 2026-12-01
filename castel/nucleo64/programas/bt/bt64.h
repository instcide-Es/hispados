/* bt64.h - El Bluetooth de Hispa-64 (docs/64/HISPA-64.md, sección 51): las
 * llamadas 620 a 629 del núcleo (castel/nucleo64/usbbt64.cas), que usan el
 * servicio (BTD, servicio64.c), la orden BT (bt.c) y la ventana BLUETOOTH
 * (ventana64.c). Lo que se dicen el servicio y los programas (struct
 * bt_pedido, struct bt_estado...) es lo de Hispa-Pentium, tal cual
 * (castel/nucleo32/bt/bt.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA64_BT64_H
#define HISPA64_BT64_H

#define SYS_BT_APUNTA 620	/* (BTD) soy el servicio -> 0 */
#define SYS_BT_INFO 621		/* el adaptador, struct bt_info * -> cuántos hay */
#define SYS_BT_ENVIA 622	/* la clase (TR_...), los octetos, cuántos -> los que han ido */
#define SYS_BT_RECIBE 623	/* adónde, cuánto cabe, ms -> n | de << 16; 0 nada */
#define SYS_BT_HID 624		/* op | ranura << 8 | clase << 16, los octetos, cuántos */
#define SYS_BT_ESTADO 625	/* el estado | bits, un texto (80) */
#define SYS_BT_PIDE 626		/* (cualquiera) el pedido, la respuesta, cuánto cabe -> los octetos */
#define SYS_BT_SIGUIENTE 627	/* (BTD) adónde (264), ms -> el largo (0: ninguno) */
#define SYS_BT_CONTESTA 628	/* (BTD) los octetos, cuántos */
#define SYS_BT_NUCLEO 629	/* (cualquiera) 8 de 64 bits, el texto (84) */

static inline long bt_sc(long n, long a, long b, long c)
{
	long r;
	__asm__ __volatile__("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
	return r;
}

/* lo que da la 629: el servicio (su pid o 0), los adaptadores, el estado
 * (BTE_... | bits), los teclados, ratones y mandos Bluetooth, los informes y
 * los trozos perdidos */
struct bt_nucleo {
	unsigned long long servicio, adaptadores, estado, teclados, ratones, mandos, informes, perdidos;
};
#endif
