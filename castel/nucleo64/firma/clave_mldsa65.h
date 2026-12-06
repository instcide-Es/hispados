/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/firma/clave_mldsa65.h - la clave PÚBLICA ML-DSA-65 (FIPS 204) de
 * la familia, la segunda firma (la poscuántica) del catálogo de las
 * actualizaciones de Hispa-64 (ACTUALIZAR; la primera, Ed25519, es la de
 * castel/nucleo32/clave.cas). La hace «firmapq cabecera PRIVADA» (LEEME.TXT,
 * apartado 8); la privada NO está en el repositorio.
 *
 * VACÍA: la familia aún no tiene su clave ML-DSA-65 (la crea Carlos). Así,
 * el ACTUALIZAR de verdad no acepta ningún catálogo (lo dice), e imagen.sh
 * no hace la imagen del usuario (salvo con CLAVE_PQ_PENDIENTE=1). */
#ifndef CLAVE_MLDSA65_H
#define CLAVE_MLDSA65_H
#define CLAVE_PQ_FAMILIA_HUELLA ""
#define CLAVE_PQ_FAMILIA_HEX ""
#endif
