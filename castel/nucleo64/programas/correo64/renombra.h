/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/renombra.h - Correo 64: el motor del Correo de
 * Hispa-Pentium (castel/nucleo32/correo: IMAP, SMTP, POP3, MIME, HTML, el
 * almacén, las cuentas) pide al sistema lo de su so.h con los mismos nombres
 * que la biblioteca de la oficina (oficina/comun/so.h) pero con otros
 * argumentos (so_lee_archivo, so_ahora, so_duerme...). Para tener los dos en
 * el mismo programa, los del Correo pasan a llamarse cso_*: el motor se
 * compila con «-include renombra.h» (sin tocar nada de Hispa-Pentium) y
 * so_correo64.c los da con esos nombres. La ventana de hoy (ventana.c...)
 * incluye este archivo, el so.h del Correo y luego deshace los nombres
 * (desrenombra.h) antes de la oficina.
 */
#ifndef CORREO64_RENOMBRA_H
#define CORREO64_RENOMBRA_H
#define so_abre cso_abre
#define so_ahora cso_ahora
#define so_al_portapapeles cso_al_portapapeles
#define so_apunta cso_apunta
#define so_argumentos cso_argumentos
#define so_azar cso_azar
#define so_barra cso_barra
#define so_borra cso_borra
#define so_carpeta cso_carpeta
#define so_carpeta_datos cso_carpeta_datos
#define so_carpeta_documentos cso_carpeta_documentos
#define so_carpeta_paso cso_carpeta_paso
#define so_cierra cso_cierra
#define so_cierra_con cso_cierra_con
#define so_cifrado cso_cifrado
#define so_conecta cso_conecta
#define so_del_portapapeles cso_del_portapapeles
#define so_dice cso_dice
#define so_dns cso_dns
#define so_duerme cso_duerme
#define so_envia cso_envia
#define so_escribe cso_escribe
#define so_existe cso_existe
#define so_hay_red cso_hay_red
#define so_haz_carpeta cso_haz_carpeta
#define so_hz cso_hz
#define so_lanza cso_lanza
#define so_lanza_espera cso_lanza_espera
#define so_largo cso_largo
#define so_lee cso_lee
#define so_lee_archivo cso_lee_archivo
#define so_memoria_usada cso_memoria_usada
#define so_pide cso_pide
#define so_posicion cso_posicion
#define so_programa cso_programa
#define so_recibe cso_recibe
#define so_renombra cso_renombra
#define so_repide cso_repide
#define so_suelta cso_suelta
#define so_tics cso_tics
#define so_zona cso_zona
#define so_puntero_zona cso_puntero_zona
/* (y lo de juegos.c que la oficina también tiene, en texto.c) */
#define utf8_pon cutf8_pon
#define utf8_cuenta cutf8_cuenta
#define utf8_a_437 cutf8_a_437
#endif
