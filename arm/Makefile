# Makefile de Hispa-ARM (etapas 0, 1 y la red): hace kernel8.img y la imagen de micro-SD.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   make                  kernel8.img (con el compilador cruzado aarch64)
#   make imagen           construido/Hispa-ARM-<versión>-RPi3.img (descarga el
#                         firmware de la Raspberry, comprobado con su suma)
#   make pruebas          QEMU -M raspi3b: órdenes por la serie, capturas
#   make prueba-excepcion kernel8-excepcion.img (para ver los vectores)
#
# El compilador: CROSS=aarch64-linux-gnu- (gcc-aarch64-linux-gnu de Ubuntu) o
# CC=clang (con --target=aarch64-none-elf).

CROSS   ?= aarch64-linux-gnu-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
OUT     := construido

CFLAGS  := -O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -nostartfiles \
	   -fno-stack-protector -fno-pic -fno-common -mgeneral-regs-only -mstrict-align \
	   -mcpu=cortex-a53 -std=gnu11 -ffile-prefix-map=$(CURDIR)=hispa-arm
ASFLAGS := -mcpu=cortex-a53
FUENTES := arranque.S principal.c placa.c serie.c buzon.c pantalla.c terminal.c consola.c ordenes.c tiempo.c excepcion.c cadena.c \
	   cmdline.c dwc2.c usb.c lan9514.c cdcecm.c teclado.c red.c redpura.c dhcp.c tcp.c remoto.c charla.c
DEPS    := hispa.h letra.h usb.h red.h

all: $(OUT)/kernel8.img

$(OUT)/%.o: %.c $(DEPS) | $(OUT)
	$(CC) $(CFLAGS) $(EXTRA) -c $< -o $@
$(OUT)/%.o: %.S | $(OUT)
	$(CC) $(ASFLAGS) -c $< -o $@
$(OUT):
	mkdir -p $@

OBJS := $(patsubst %.S,$(OUT)/%.o,$(patsubst %.c,$(OUT)/%.o,$(FUENTES)))

$(OUT)/kernel8.elf: $(OBJS) enlace.ld
	$(LD) -nostdlib -T enlace.ld --build-id=none --no-warn-rwx-segments -o $@ $(OBJS)
$(OUT)/kernel8.img: $(OUT)/kernel8.elf
	$(OBJCOPY) -O binary $< $@
	@echo "kernel8.img: $$(stat -c %s $@) octetos"

prueba-excepcion:
	$(MAKE) OUT=$(OUT)/excepcion EXTRA=-DPRUEBA_EXCEPCION
	cp $(OUT)/excepcion/kernel8.img $(OUT)/kernel8-excepcion.img

imagen: $(OUT)/kernel8.img
	./haz_imagen.sh $(OUT)

pruebas: $(OUT)/kernel8.img prueba-excepcion pruebas-anfitrion
	python3 -I pruebas_qemu.py $(OUT)

# lo de la red que no toca el hierro, compilado y probado en el PC
pruebas-anfitrion: | $(OUT)
	cc -O1 -Wall -Wextra -o $(OUT)/pruebas_anfitrion pruebas_anfitrion.c redpura.c
	$(OUT)/pruebas_anfitrion

clean:
	rm -rf $(OUT)

.PHONY: all imagen pruebas pruebas-anfitrion prueba-excepcion clean
