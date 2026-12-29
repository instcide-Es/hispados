# Makefile de Hispa-ARM (etapas 0, 1, la red y la carga por red firmada): hace
# kernel8.img, los núcleos de pruebas y la imagen de micro-SD.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   make                  construido/kernel8.img, con las claves de claves_placa.h
#                         (las de verdad; a cero = sin carga por red)
#   make imagen           construido/Hispa-ARM-<versión>-RPi3.img (descarga el
#                         firmware de la Raspberry, comprobado con su suma).
#                         SE NIEGA si kernel8.img no lleva las dos claves de
#                         verdad o si lleva las de pruebas.
#   make pruebas          los núcleos de QEMU (construido/qemu: CLAVES DE
#                         PRUEBAS y vigilante simulado), las pruebas del
#                         anfitrión y QEMU -M raspi3b (pruebas_qemu.py)
#   make pruebas-anfitrion  firma, paquete, USB y red, en el PC, con
#                         -fsanitize=address,undefined
#   make reproducible     construye en dos copias NUEVAS de las fuentes, en
#                         carpetas distintas, y compara el SHA-256 de
#                         kernel8.img (S-1). Si las tres son iguales deja
#                         construido/para-firmar/kernel8.img (y su .sha256):
#                         ESE, y no otro, es el que se firma (A-2).
#   make para-firmar PUBLICA=<pública principal>
#                         «make reproducible» y, con ese kernel8.img, el
#                         paquete sin firmar y el «.mensaje» para la Pi de las
#                         firmas (tools/arm_paquete.py arma). SE NIEGA con un
#                         núcleo que no vale para la placa.
#   make suma             el compilador y el SHA-256 de construido/kernel8.img
#
# El compilador: CROSS=aarch64-linux-gnu- (gcc-aarch64-linux-gnu de Ubuntu).
# La construcción es REPRODUCIBLE con el mismo compilador (S-1 de la
# auditoría): sin fechas, sin rutas (-ffile-prefix-map), sin «build-id», los
# objetos siempre en el mismo orden. La referencia: aarch64-linux-gnu-gcc
# 15.2.0 de Ubuntu («make suma» dice con cuál se ha hecho).

CROSS   ?= aarch64-linux-gnu-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
OUT     ?= construido
# placa: las claves de claves_placa.h; pruebas: las de QEMU (privadas a la
# vista en pruebas/), el vigilante simulado (QEMU no cuenta PM_WDOG) y el
# apaño para el DWC2 de QEMU (dwc2.c). Nunca «pruebas» para la placa.
CLAVES  ?= placa
ifeq ($(CLAVES),pruebas)
DCLAVES := -DCLAVES_PRUEBAS -DVIGILANTE_SIMULADO -DDWC2_DE_QEMU
else ifeq ($(CLAVES),placa)
DCLAVES :=
else
$(error CLAVES tiene que ser «placa» o «pruebas»)
endif

CFLAGS  := -O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -nostartfiles \
	   -fno-stack-protector -fno-pic -fno-common -mgeneral-regs-only -mstrict-align \
	   -mcpu=cortex-a53 -std=gnu11 -ffile-prefix-map=$(CURDIR)=hispa-arm
ASFLAGS := -mcpu=cortex-a53 -ffile-prefix-map=$(CURDIR)=hispa-arm
FUENTES := arranque.S principal.c placa.c serie.c buzon.c pantalla.c terminal.c consola.c ordenes.c tiempo.c excepcion.c cadena.c \
	   cmdline.c dwc2.c usb.c usbpura.c lan9514.c cdcecm.c teclado.c red.c redpura.c dhcp.c tcp.c remoto.c charla.c \
	   actualiza.c claves.c paquete.c firma.c vigilante.c sd.c sdpura.c fat.c ranuras.c copias.c tarjeta.c aviso.c
DEPS    := hispa.h version.h letra.h usb.h red.h actualiza.h firma.h claves_placa.h pruebas/claves_pruebas.h \
	   sd.h fat.h ranuras.h copias.h
# (etapa 2) el PRIMER ESLABÓN: el kernel8.img de la tarjeta con dos copias
# (eslabon.c). Pequeño y sin red ni USB; no se actualiza por la red.
ESLABON := arranque.S eslabon.c cadena.c serie.c buzon.c tiempo.c vigilante.c pantalla.c \
	   sd.c sdpura.c fat.c ranuras.c copias.c paquete.c firma.c

all: $(OUT)/kernel8.img $(OUT)/eslabon.img

# A-2: con qué se compila (el compilador, las banderas, CLAVES y EXTRA) queda
# apuntado en $(OUT)/banderas, que se reescribe SOLO si cambia, y de él
# dependen TODOS los objetos: en una carpeta no se mezclan objetos hechos con
# banderas distintas (un «make» detrás de un «make CLAVES=pruebas» lo rehace
# todo).
BANDERAS := $(shell $(CC) --version 2>/dev/null | head -1) | $(CFLAGS) $(DCLAVES) $(EXTRA) | $(ASFLAGS)
# (N-a) El sello lo escribe make ($(file …)), no un «echo '…'» de la consola:
# así un EXTRA con una comilla simple (-DFRASE="l'hora") no lo rompe.
$(OUT)/banderas: SIEMPRE | $(OUT)
	$(file >$@.nuevo,$(BANDERAS))
	@cmp -s $@.nuevo $@ && rm -f $@.nuevo || mv $@.nuevo $@
SIEMPRE:

$(OUT)/%.o: %.c $(DEPS) $(OUT)/banderas | $(OUT)
	$(CC) $(CFLAGS) $(DCLAVES) $(EXTRA) -c $< -o $@
$(OUT)/%.o: %.S version.h $(OUT)/banderas | $(OUT)
	$(CC) $(ASFLAGS) $(EXTRA) -c $< -o $@
$(OUT):
	mkdir -p $@

OBJS := $(patsubst %.S,$(OUT)/%.o,$(patsubst %.c,$(OUT)/%.o,$(FUENTES)))

OBJS_ESL := $(patsubst %.S,$(OUT)/%.o,$(patsubst %.c,$(OUT)/%.o,$(ESLABON)))
$(OUT)/eslabon.elf: $(OBJS_ESL) enlace.ld
	$(LD) -nostdlib -T enlace.ld --build-id=none --no-warn-rwx-segments -o $@ $(OBJS_ESL)
$(OUT)/eslabon.img: $(OUT)/eslabon.elf
	$(OBJCOPY) -O binary $< $@
	@echo "eslabon.img: $$(stat -c %s $@) octetos, SHA-256 $$(sha256sum $@ | cut -c1-64)"

$(OUT)/kernel8.elf: $(OBJS) enlace.ld
	$(LD) -nostdlib -T enlace.ld --build-id=none --no-warn-rwx-segments -o $@ $(OBJS)
$(OUT)/kernel8.img: $(OUT)/kernel8.elf
	$(OBJCOPY) -O binary $< $@
	@echo "kernel8.img: $$(stat -c %s $@) octetos, SHA-256 $$(sha256sum $@ | cut -c1-64)"

suma: $(OUT)/kernel8.img
	@$(CC) --version | head -1
	@sha256sum $(OUT)/kernel8.img

# S-1: dos copias de las fuentes, cada una en otra carpeta (nuevas cada vez:
# no se borra nada), más la de siempre, tienen que dar el mismo kernel8.img.
# A-2: si es así, el de una copia NUEVA queda en $(OUT)/para-firmar: ese es el
# que se firma y el que va a la imagen (nunca uno de una carpeta con historia).
# (Al empezar se vacía el anterior: si esto falla, no queda nada que firmar.)
PF := $(OUT)/para-firmar
reproducible: | $(OUT)
	@mkdir -p $(PF) && : > $(PF)/kernel8.img.sha256 && : > $(PF)/kernel8.img && : > $(PF)/eslabon.img && \
	 R=$$(mktemp -d $(abspath $(OUT))/repro.XXXXXX) && \
	 mkdir -p $$R/una/arm $$R/otra/mas/honda/arm && \
	 cp *.c *.h *.S *.ld Makefile $$R/una/arm/ && cp -r pruebas $$R/una/arm/ && \
	 cp *.c *.h *.S *.ld Makefile $$R/otra/mas/honda/arm/ && cp -r pruebas $$R/otra/mas/honda/arm/ && \
	 $(MAKE) -s -C $$R/una/arm OUT=construido CLAVES=$(CLAVES) EXTRA="$(EXTRA)" >/dev/null && \
	 $(MAKE) -s -C $$R/otra/mas/honda/arm OUT=sale CLAVES=$(CLAVES) EXTRA="$(EXTRA)" >/dev/null && \
	 $(MAKE) -s OUT=$(OUT) CLAVES=$(CLAVES) EXTRA="$(EXTRA)" >/dev/null && \
	 a=$$(sha256sum < $$R/una/arm/construido/kernel8.img) && \
	 b=$$(sha256sum < $$R/otra/mas/honda/arm/sale/kernel8.img) && \
	 c=$$(sha256sum < $(OUT)/kernel8.img) && \
	 ea=$$(sha256sum < $$R/una/arm/construido/eslabon.img) && \
	 eb=$$(sha256sum < $$R/otra/mas/honda/arm/sale/eslabon.img) && \
	 ec=$$(sha256sum < $(OUT)/eslabon.img) && \
	 echo "(las copias quedan en $$R: se pueden borrar)" && \
	 if [ "$$a" = "$$b" ] && [ "$$a" = "$$c" ]; then echo "REPRODUCIBLE: las tres construcciones dan $$a"; \
	 else echo "NO ES REPRODUCIBLE: $$a / $$b / $$c"; exit 1; fi && \
	 if [ "$$ea" = "$$eb" ] && [ "$$ea" = "$$ec" ]; then echo "REPRODUCIBLE: el eslabón, las tres construcciones dan $$ea"; \
	 else echo "EL ESLABÓN NO ES REPRODUCIBLE: $$ea / $$eb / $$ec"; exit 1; fi && \
	 cp $$R/una/arm/construido/kernel8.img $(PF)/kernel8.img && \
	 cp $$R/una/arm/construido/eslabon.img $(PF)/eslabon.img && \
	 (cd $(PF) && sha256sum kernel8.img > kernel8.img.sha256 && sha256sum eslabon.img > eslabon.img.sha256) && \
	 echo "El de una copia nueva queda en $(PF)/kernel8.img: ese es el que se firma."

solo-placa:
	@if [ "$(CLAVES)" != "placa" ] || [ -n "$(EXTRA)" ]; then \
		echo "«make imagen» y «make para-firmar» son solo para la placa: sin CLAVES=pruebas y sin EXTRA (K-8)."; exit 1; fi

# la imagen se hace con el kernel8.img que «make reproducible» acaba de dar
# por igual al de dos copias nuevas (A-2)
imagen: solo-placa
	$(MAKE) reproducible
	cmp $(PF)/kernel8.img $(OUT)/kernel8.img
	./haz_imagen.sh $(OUT) $(PF)/kernel8.img

# lo que se manda a la Pi de las firmas: SIEMPRE del kernel8.img de «make
# reproducible» (A-2), y solo si vale para la placa (A-1)
para-firmar: solo-placa
	@[ -n "$(PUBLICA)" ] || { echo "Falta PUBLICA=<la pública principal (hex, fichero o .pem)>."; exit 1; }
	$(MAKE) reproducible
	cd $(PF) && python3 -I $(CURDIR)/../tools/arm_paquete.py arma kernel8.img \
		--publica $(if $(wildcard $(PUBLICA)),$(abspath $(PUBLICA)),$(PUBLICA))

# ---- las pruebas: núcleos de QEMU, con las CLAVES DE PRUEBAS ----
Q := $(OUT)/qemu
# los núcleos «de después», para probar la carga por red: la serie (y el
# parche) de version.h más 1 (sig1) y más 2 (sig2). Al subir la versión no
# hay que tocar nada aquí.
lee_num = $(shell sed -n 's/^.define HISPA_ARM_$(1)  *\([0-9][0-9]*\)$$/\1/p' version.h)
SIG1 := -DHISPA_ARM_SERIE=$(shell expr $(call lee_num,SERIE) + 1) -DHISPA_ARM_PARCHE=$(shell expr $(call lee_num,PARCHE) + 1)
SIG2 := -DHISPA_ARM_SERIE=$(shell expr $(call lee_num,SERIE) + 2) -DHISPA_ARM_PARCHE=$(shell expr $(call lee_num,PARCHE) + 2)
nucleos-qemu:
	$(MAKE) OUT=$(Q) CLAVES=pruebas
	$(MAKE) OUT=$(Q)/excepcion CLAVES=pruebas EXTRA=-DPRUEBA_EXCEPCION
	cp $(Q)/excepcion/kernel8.img $(Q)/kernel8-excepcion.img
	$(MAKE) OUT=$(Q)/sig1 CLAVES=pruebas EXTRA="$(SIG1)"
	$(MAKE) OUT=$(Q)/sig2 CLAVES=pruebas EXTRA="$(SIG2)"
	$(MAKE) OUT=$(Q)/cuelgue CLAVES=pruebas EXTRA="$(SIG1) -DPRUEBA_CUELGUE"
	$(MAKE) OUT=$(Q)/sincmd CLAVES=pruebas EXTRA="$(SIG1) -DPRUEBA_SIN_CMDLINE"
	$(MAKE) OUT=$(Q)/vigreal CLAVES=pruebas EXTRA=-UVIGILANTE_SIMULADO
	$(MAKE) OUT=$(Q)/lenta CLAVES=pruebas EXTRA=-DPRUEBA_FIRMA_LENTA
	$(MAKE) OUT=$(Q)/usbfallos CLAVES=pruebas EXTRA=-DPRUEBA_USB_FALLOS
	$(MAKE) OUT=$(Q)/corte CLAVES=pruebas EXTRA="$(SIG1) -DPRUEBA_CORTE"
	$(MAKE) OUT=$(Q)/cien CLAVES=pruebas EXTRA="-DHISPA_ARM_PARCHE=100 -DHISPA_ARM_SERIE=100"
	$(MAKE) OUT=$(OUT) CLAVES=placa

# A-2: en una misma carpeta, primero con las claves de pruebas y luego para la
# placa: tiene que salir, octeto a octeto, el núcleo de la placa (nada viejo
# mezclado). Y el #error: ningún .c se compila con algo de QEMU o de prueba
# sin CLAVES_PRUEBAS.
# (N-a) un EXTRA con una comilla simple dentro: -DCOMILLA="l'hora"
prueba-banderas: export EXTRA_COMILLA := -DCOMILLA="\"l'hora\""
prueba-banderas:
	$(MAKE) -s OUT=$(Q)/mezcla CLAVES=pruebas > /dev/null
	$(MAKE) -s OUT=$(Q)/mezcla CLAVES=placa > /dev/null
	$(MAKE) -s OUT=$(OUT) CLAVES=placa > /dev/null
	@cmp $(Q)/mezcla/kernel8.img $(OUT)/kernel8.img && \
	 echo "  bien: A-2: «make CLAVES=pruebas» y luego «make» en la misma carpeta da el núcleo de la placa, sin objetos viejos"
	@rm -rf $(Q)/comilla && \
	 $(MAKE) -s OUT=$(Q)/comilla CLAVES=pruebas EXTRA="$$EXTRA_COMILLA" > /dev/null && \
	 grep -qF -- "$$EXTRA_COMILLA" $(Q)/comilla/banderas && cp $(Q)/comilla/kernel8.elf $(Q)/comilla/antes.elf && \
	 $(MAKE) -s OUT=$(Q)/comilla CLAVES=pruebas EXTRA="$$EXTRA_COMILLA" > /dev/null && \
	 [ ! $(Q)/comilla/principal.o -nt $(Q)/comilla/antes.elf ] && \
	 $(MAKE) -s OUT=$(Q)/comilla CLAVES=pruebas EXTRA="$$EXTRA_COMILLA -DOTRA_COSA" > /dev/null && \
	 [ $(Q)/comilla/principal.o -nt $(Q)/comilla/antes.elf ] && \
	 echo "  bien: N-a: un EXTRA con comilla simple no rompe el sello de banderas (se apunta entero; no recompila si no cambia y sí si cambia)" || \
	 { echo "  MAL:  N-a: el sello de banderas con una comilla simple en EXTRA"; exit 1; }
	@for p in "vigilante.c -DVIGILANTE_SIMULADO" "dwc2.c -DDWC2_DE_QEMU" "principal.c -DPRUEBA_CUELGUE" \
		  "cmdline.c -DPRUEBA_SIN_CMDLINE" "actualiza.c -DPRUEBA_FIRMA_LENTA" "usb.c -DDWC2_DE_QEMU" \
		  "usb.c -DPRUEBA_USB_FALLOS" "tarjeta.c -DPRUEBA_CORTE" "sd.c -DPRUEBA_CORTE"; do \
		set -- $$p; \
		if $(CC) $(CFLAGS) $$2 -c $$1 -o $(Q)/mezcla/no.o 2>/dev/null; then \
			echo "  MAL:  A-2: $$1 se compila con $$2 sin CLAVES_PRUEBAS"; exit 1; \
		else echo "  bien: A-2: $$1 con $$2 y sin CLAVES_PRUEBAS no se compila (#error)"; fi; \
	 done

prueba-excepcion:
	$(MAKE) OUT=$(Q)/excepcion CLAVES=pruebas EXTRA=-DPRUEBA_EXCEPCION
	cp $(Q)/excepcion/kernel8.img $(Q)/kernel8-excepcion.img

pruebas: nucleos-qemu prueba-banderas pruebas-anfitrion
	python3 -I pruebas_qemu.py $(Q)

# lo que no toca el hierro, compilado y probado en el PC: la red (redpura.c),
# el USB (usbpura.c), el paquete (paquete.c) y la firma (firma.c, comparada
# con utils/firma/cripto16.c), con ASan y UBSan
ANF := cc -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all
pruebas-anfitrion: | $(OUT)
	$(ANF) -Dmemset=hispa_memset -Dmemcpy=hispa_memcpy -c cadena.c -o $(OUT)/anf_cadena.o
	$(ANF) -o $(OUT)/pruebas_anfitrion pruebas_anfitrion.c redpura.c usbpura.c paquete.c firma.c sdpura.c $(OUT)/anf_cadena.o
	$(OUT)/pruebas_anfitrion
	$(ANF) -o $(OUT)/pruebas_tarjeta pruebas_tarjeta.c fat.c ranuras.c copias.c paquete.c firma.c $(OUT)/anf_cadena.o
	python3 -I pruebas_tarjeta.py $(OUT)
	$(ANF) -o $(OUT)/pruebas_fat pruebas_fat.c fat.c $(OUT)/anf_cadena.o
	$(OUT)/pruebas_fat
	$(ANF) -Wno-unused-function -DCRIPTO_ANFITRION -c ../utils/firma/cripto16.c -o $(OUT)/anf_cripto16.o
	$(ANF) -o $(OUT)/pruebas_firma pruebas_firma.c firma.c $(OUT)/anf_cripto16.o $(OUT)/anf_cadena.o
	$(OUT)/pruebas_firma pruebas/rfc8032.txt
	python3 -I pruebas_firma.py | $(OUT)/pruebas_firma -
	python3 -I pruebas_herramientas.py $(OUT)
	python3 -I ../tools/pruebas_vigia.py

clean:
	rm -rf $(OUT)

.PHONY: all imagen pruebas pruebas-anfitrion prueba-excepcion prueba-banderas nucleos-qemu reproducible \
	para-firmar solo-placa suma clean SIEMPRE
