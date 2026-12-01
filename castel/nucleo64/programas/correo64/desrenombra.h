/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/desrenombra.h - Correo 64: deshace los nombres
 * de renombra.h (después de incluir lo del motor, antes de la oficina). Las
 * llamadas al sistema del Correo, ya declaradas como cso_*, se usan con ese
 * nombre. */
#undef so_abre
#undef so_ahora
#undef so_al_portapapeles
#undef so_apunta
#undef so_argumentos
#undef so_azar
#undef so_barra
#undef so_borra
#undef so_carpeta
#undef so_carpeta_datos
#undef so_carpeta_documentos
#undef so_carpeta_paso
#undef so_cierra
#undef so_cierra_con
#undef so_cifrado
#undef so_conecta
#undef so_del_portapapeles
#undef so_dice
#undef so_dns
#undef so_duerme
#undef so_envia
#undef so_escribe
#undef so_existe
#undef so_hay_red
#undef so_haz_carpeta
#undef so_hz
#undef so_lanza
#undef so_lanza_espera
#undef so_largo
#undef so_lee
#undef so_lee_archivo
#undef so_memoria_usada
#undef so_pide
#undef so_posicion
#undef so_programa
#undef so_recibe
#undef so_renombra
#undef so_repide
#undef so_suelta
#undef so_tics
#undef so_zona
#undef so_puntero_zona
/* [0.14] las formas del puntero de Pentium 0.8.16 (correo/so.h, #define): la
 * oficina las tiene en un enum con los mismos nombres y valores */
#undef SO_P_FLECHA
#undef SO_P_TEXTO
#undef utf8_pon
#undef utf8_cuenta
#undef utf8_a_437
