# terceros/bsd — controladores traídos de BSD, sin modificar

Lo de esta carpeta **no es de Hispa**: es código de OpenBSD, copiado tal
cual, que la capa BSD (`castel/nucleo32/bsd/`, GPL-2.0 o posterior, nuestra)
compila como módulos de controlador (`.HBD`). Cada archivo conserva su
aviso de copyright y su licencia, enteros, al principio. De dónde sale cada
uno, en `ORIGEN.md`.

| Archivo (`openbsd/b7eb02e1/sys/...`) | Qué es | Copyright | Licencia |
|---|---|---|---|
| `dev/pci/autri.c` | Controlador de Trident 4DWave DX/NX, SiS 7018 y ALi M5451 | (c) 2001 SOMEYA Yoshihiko and KUROSAWA Takahiro | BSD-2-Clause |
| `dev/pci/autrireg.h` | Sus registros | (c) 2001 SOMEYA Yoshihiko and KUROSAWA Takahiro | BSD-2-Clause |
| `dev/pci/autrivar.h` | Sus estructuras | (c) 2001 SOMEYA Yoshihiko and KUROSAWA Takahiro | BSD-2-Clause |
| `dev/pci/auich.c` | Controlador del AC'97 de Intel ICH y compatibles | (c) 2000, 2001 Michael Shalayeff | BSD-2-Clause |
| `dev/ic/ac97.c` | El códec AC'97 | (c) 1999, 2000 Constantine Sapuntzakis; lleva también el aviso de (c) 1999 Cameron Grant (FreeBSD, BSD-2-Clause) | BSD-3-Clause |
| `dev/ic/ac97.h` | Su interfaz | (c) 1999 Constantine Sapuntzakis | BSD-2-Clause |
| `dev/midi_if.h` | La interfaz MIDI (solo se incluye; el MIDI no se compila) | (c) 1998 The NetBSD Foundation, Inc. | BSD-2-Clause |

Las tres licencias (BSD de 2 y de 3 cláusulas) son compatibles con la
GPL-2.0 o posterior. Lo que piden: conservar el aviso en el código fuente
(se conserva: los archivos van enteros) y **reproducirlo con los binarios**:
por eso un módulo `.HBD` se reparte con su `.TXT` (el aviso entero), y el
CD de pruebas lo lleva en su LEEME.

## Lo que NO se ha traído, y por qué

Estas cuatro cabeceras de OpenBSD llevan la licencia BSD de **4 cláusulas**
(la tercera obliga a poner una frase en toda la publicidad), que **no es
compatible con la GPL**. No están aquí; lo que los controladores necesitan
de ellas (nombres de registros, identificadores PCI, la tabla `audio_hw_if`,
los nombres del mezclador) está escrito de nuevo en
`castel/nucleo32/bsd/include/`:

| Cabecera de OpenBSD | Licencia | La nuestra |
|---|---|---|
| `sys/dev/pci/pcireg.h` | BSD-4-Clause ((c) Christopher G. Demetriou, Charles Hannum) | `bsd/include/dev/pci/pcireg.h` |
| `sys/dev/pci/pcidevs.h` | BSD-4-Clause ((c) Christopher G. Demetriou) | `bsd/include/dev/pci/pcidevs.h` (solo los productos que usan los controladores traídos) |
| `sys/dev/audio_if.h` | BSD-4-Clause ((c) Havard Eidnes; Lawrence Berkeley Laboratory) | `bsd/include/dev/audio_if.h` |
| `sys/sys/audioio.h` | BSD-4-Clause en su texto ((c) Regents of the University of California; la Universidad retiró esa cláusula en 1999, pero el archivo la sigue llevando) | `bsd/include/sys/audioio.h` |

Las demás cabeceras del núcleo de BSD (`sys/param.h`, `sys/device.h`,
`machine/bus.h`, `dev/pci/pcivar.h`...) tampoco se han traído: la capa tiene
las suyas, hechas a la medida de Hispa.
