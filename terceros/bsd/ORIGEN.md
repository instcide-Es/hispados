# De dónde sale cada archivo de terceros/bsd

- **Sistema:** OpenBSD (`-current`).
- **Repositorio:** `https://github.com/openbsd/src` (el espejo oficial en
  Git del CVS de OpenBSD).
- **Commit:** `b7eb02e1f9b076087efc378c9965080df11d24ce` (la cabeza de
  `master` el 7 de diciembre de 2026).
- **Cómo se bajó:** cada archivo, de
  `https://raw.githubusercontent.com/openbsd/src/b7eb02e1f9b076087efc378c9965080df11d24ce/<ruta>`.
- **Por qué OpenBSD y no NetBSD:** los dos llevan `autri`, `auich` y
  `ac97`, mantenidos (el `ac97.c` de OpenBSD es de 2024/04, `autri.c` de
  2024/05). El marco de sonido de OpenBSD (`audio_hw_if`) es bastante más
  sencillo que el de NetBSD (sin `audio_format`, filtros ni `kmem`), y el
  `ac97.c` de OpenBSD ocupa la mitad: menos capa que escribir.
- **Cambios:** ninguno. Los archivos son idénticos a los del commit.

| Ruta (bajo `openbsd/b7eb02e1/`) | Versión de OpenBSD (`$OpenBSD$`) | SHA-256 |
|---|---|---|
| `sys/dev/ic/ac97.c` | ac97.c,v 1.85 2024/04/29 00:29:48 | `42600ba14996c83ec5872b2ca2ab41b9a551d0e8d502480f75d4bc08165dd4d0` |
| `sys/dev/ic/ac97.h` | ac97.h,v 1.27 2018/04/11 04:48:31 | `c26665ef884351b32ffce7d0396c400b2687789377ac391a081dcb9431311bfd` |
| `sys/dev/midi_if.h` | midi_if.h,v 1.10 2022/03/21 19:22:40 | `9a03f4df524877ec86a932017272d6adec34639991615fa66c9585f46d637f1f` |
| `sys/dev/pci/auich.c` | auich.c,v 1.120 2024/09/04 07:54:52 | `712c3c8b99fcf07023691a1076f9021959e887e70079edd1bcbd7d358a6d98d1` |
| `sys/dev/pci/autri.c` | autri.c,v 1.51 2024/05/24 06:02:53 | `2a7d82e2b697769aa6c35d9235445c552becd65787c34a7229deb6ce0e8ceb5a` |
| `sys/dev/pci/autrireg.h` | autrireg.h,v 1.2 2002/11/29 04:59:59 | `0866ae2c7de6db228710decbc4019bf74a2f1d227aef97113800be8657c38d7d` |
| `sys/dev/pci/autrivar.h` | autrivar.h,v 1.4 2010/08/27 18:50:56 | `94effe412dc961412411f6d1f99eab2cbfd935a859c7e5cba8a8626090d496e6` |

Para pasar a otra versión de OpenBSD: copiar los mismos archivos a una
carpeta nueva (`openbsd/<commit>/`), cambiar la ruta en
`castel/nucleo32/bsd/hacer.sh`, `sonido/hacer.sh` y `bsd/prueba/hacer.sh`,
y compilar; lo que falte saldrá como error en la capa.
