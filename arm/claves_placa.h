/* claves_placa.h - AQUÍ VAN LAS DOS CLAVES PÚBLICAS DE VERDAD de Hispa-ARM
 * (Ed25519, 32 octetos cada una): la PRINCIPAL (la que firma los núcleos, en
 * la Pi de las firmas, con permiso cada vez) y la de RESERVA (solo para
 * rotar; guardada cifrada y fuera de línea, nunca en la Pi de las firmas).
 *
 * NO SE EDITA A MANO. Lo escribe:
 *     python3 tools/arm_clave.py incrusta --principal <pública> --reserva <pública>
 * (cada pública: 64 cifras hexadecimales, o un fichero con los 32 octetos, o
 * un .pem «PUBLIC KEY»). Las privadas no están ni estarán en el repositorio.
 *
 * Mientras estén a cero, el núcleo se construye pero SIN carga por red («este
 * núcleo no lleva claves de firma») y «make imagen» se niega a hacer la imagen
 * para la placa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
/* huella 72f66fd9eaa5b51e */
#define CLAVE_PRINCIPAL { \
	0x3d, 0x52, 0xfd, 0xa0, 0x4c, 0xe4, 0x41, 0xe2, 0x7f, 0x96, 0xfe, 0x7c, 0x91, 0x07, 0xd3, 0x01, \
	0xae, 0x73, 0x53, 0x34, 0xde, 0x34, 0x20, 0xad, 0x0d, 0xc6, 0x40, 0x2b, 0x5f, 0x86, 0x2a, 0x7f }
/* huella ad8aee8cbeac8b71 */
#define CLAVE_RESERVA { \
	0x3f, 0x6c, 0xb5, 0x69, 0x6d, 0xcc, 0x8f, 0xea, 0x33, 0x73, 0xf4, 0x70, 0xb4, 0x7e, 0x09, 0x2c, \
	0x01, 0xba, 0x23, 0xf0, 0x3b, 0x63, 0xce, 0x91, 0x70, 0xda, 0x1f, 0x5c, 0xd9, 0x0b, 0x48, 0xf4 }
