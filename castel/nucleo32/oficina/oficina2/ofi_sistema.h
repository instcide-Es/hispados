/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/ofi_sistema.h - cómo se llama el sistema y su oficina en
 * lo que se lee (los «Acerca de», el productor de los PDF, los mensajes):
 * los mismos fuentes hacen la Oficina 64 de Hispa-64 y la oficina 2 de
 * Hispa-Pentium (con OFI_CLASICA: oficina2/hacer.sh). */
#ifndef OFI_SISTEMA_H
#define OFI_SISTEMA_H
#ifdef OFI_CLASICA
#define OFI_SISTEMA "Hispa-Pentium"
#define OFI_OFICINA "la oficina de Hispa-Pentium"
#else
#define OFI_SISTEMA "Hispa-64"
#define OFI_OFICINA "la Oficina 64"
#endif
#endif
