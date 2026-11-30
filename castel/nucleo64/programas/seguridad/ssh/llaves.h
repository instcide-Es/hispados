/* llaves.h - Hispa-64: las llaves Ed25519 de SSH y SSHD en los formatos de
 * OpenSSH (así valen con los programas de otros equipos):
 *   - la secreta, «openssh-key-v1» sin cifrar (-----BEGIN OPENSSH PRIVATE KEY-----),
 *     solo de leer y escribir para su dueño (0600), y la pública al lado (.pub);
 *   - authorized_keys y known_hosts, una línea por llave.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef SSH64_LLAVES_H
#define SSH64_LLAVES_H
#include "hispa.h"

/* lee la secreta: 0 bien; -1 no está; -2 no se entiende; -3 cifrada (con frase: no se sabe abrir) */
int llave_lee(const char *ruta, u8 sem[32], u8 pub[32]);
/* la escribe (0600) y la pública en ruta.pub (0644); 0 o -1 */
int llave_escribe(const char *ruta, const u8 sem[32], const u8 pub[32], const char *comentario);
/* la línea pública «ssh-ed25519 BASE64 comentario» (sin salto) */
void llave_linea(const u8 pub[32], const char *comentario, char *t, int cabe);
/* ¿está «blob» (51 octetos, ssh-ed25519) en el authorized_keys «ruta»? */
int llave_autorizada(const char *ruta, const u8 *blob, u32 nb);
/* known_hosts: 1 está y es esa; 0 no está; -1 está y es OTRA (¡ojo!) */
int conocido_mira(const char *ruta, const char *quien, const u8 *blob, u32 nb, int *linea);
int conocido_pon(const char *ruta, const char *quien, const u8 *blob, u32 nb);
/* una carpeta y las de encima (0700) */
void carpetas_de(const char *ruta_archivo);
#endif
