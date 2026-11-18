# Hispa-8086: el sistema de la familia para 8086, 8088, V20, 80186 y 286.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   make            los cuatro disquetes (build/hispa8086-NNN.img):
#                     360 K   5¼ doble densidad: el de los PC y XT (el de referencia)
#                     720 K   3½ doble densidad: XT tardíos, portátiles, PS/2 modelo 30
#                     1,2 M   5¼ alta densidad: los AT (286)
#                     1,44 M  3½ alta densidad: 286 tardíos en adelante
#   make prueba     arranca los cuatro en QEMU y comprueba lo que sale
#   make programacion  el disquete APARTE y opcional «Programación», en las
#                   cuatro medidas (build/programacion-NNN.img): Castel
#                   (CASTEL.EXE) y su ensamblador (ENSAMBLA.COM), con la
#                   biblioteca, tres ejemplos y COMPILA.BAT. Arranca solo. Los
#                   disquetes del sistema no cambian por él
#   make prueba-programacion  lo arranca y compila los ejemplos dentro; y
#                   prueba/lentitud.sh: leer un archivo grande después de
#                   compilar con CASTEL lee lo mismo y tarda lo mismo
#
# Una unidad no lee más densidad que la suya (la de 360 K no lee 1,2 M, ni la
# de 720 K lee 1,44 M), y la BIOS de un XT no sabe de alta densidad. Por eso
# el sistema base tiene que caber SIEMPRE en el disquete de 360 K.
#
# Va aparte del Makefile de Hispa-DOS: son dos núcleos distintos (ver
# docs/8086/HISPA-8086.md). Los fuentes están en UTF-8 y se pasan a la página
# 437 antes de ensamblar, como en el resto del proyecto (y el núcleo se ensambla
# desde la carpeta de los ya convertidos, para que sus %include sean esos).
NASM ?= nasm
B = build
CP437 = python3 ../tools/cp437.py

MEDIDAS = 360 720 1200 1440
DISCOS = $(foreach m,$(MEDIDAS),$(B)/hispa8086-$(m).img)

all: $(DISCOS)

$(B):
	mkdir -p $(B)/gen

$(B)/arranque.bin: arranque.asm | $(B)
	$(CP437) $< $(B)/gen/arranque.asm && $(NASM) -f bin -o $@ $(B)/gen/arranque.asm

NUCLEO = nucleo.asm disco.inc archivos.inc proceso.inc config.inc dispositivos.inc alta.inc
$(B)/NUCLEO86.SYS: $(NUCLEO) | $(B)
	for f in $(NUCLEO); do $(CP437) $$f $(B)/gen/$$f || exit 1; done
	cd $(B)/gen && $(NASM) -f bin -l nucleo.lst -o ../NUCLEO86.SYS nucleo.asm

$(B)/COMMAND.COM: command.asm | $(B)
	$(CP437) $< $(B)/gen/command.asm && $(NASM) -f bin -o $@ $(B)/gen/command.asm

$(B)/PASAR.COM: ordenes/pasar.asm | $(B)
	$(CP437) $< $(B)/gen/pasar.asm && $(NASM) -f bin -o $@ $(B)/gen/pasar.asm

$(B)/mbr.bin: mbr.asm | $(B)
	$(CP437) $< $(B)/gen/mbr.asm && $(NASM) -f bin -o $@ $(B)/gen/mbr.asm

# las órdenes de disco comparten ordenes/util.inc y llevan dentro el sector de
# arranque y el de particiones (se ensamblan desde la carpeta de los ya
# convertidos, como el núcleo)
$(B)/gen/util.inc: ordenes/util.inc | $(B)
	$(CP437) $< $@

$(B)/FORMATEA.COM $(B)/SISTEMA.COM $(B)/PARTIR.COM: $(B)/gen/util.inc $(B)/arranque.bin $(B)/mbr.bin

$(B)/FORMATEA.COM: ordenes/formatea.asm | $(B)
	$(CP437) $< $(B)/gen/formatea.asm && cd $(B)/gen && $(NASM) -f bin -o ../FORMATEA.COM formatea.asm

$(B)/SISTEMA.COM: ordenes/sistema.asm | $(B)
	$(CP437) $< $(B)/gen/sistema.asm && cd $(B)/gen && $(NASM) -f bin -o ../SISTEMA.COM sistema.asm

$(B)/PARTIR.COM: ordenes/partir.asm | $(B)
	$(CP437) $< $(B)/gen/partir.asm && cd $(B)/gen && $(NASM) -f bin -o ../PARTIR.COM partir.asm

# las órdenes que solo usan de util.inc lo de la pantalla
SUELTAS = ETIQUETA ATRIBUTO ARBOL XCOPIAR REVISAR
define SUELTA
$(B)/$(1).COM: ordenes/$(shell echo $(1) | tr A-Z a-z).asm $(B)/gen/util.inc | $(B)
	$(CP437) $$< $(B)/gen/$(shell echo $(1) | tr A-Z a-z).asm && cd $(B)/gen && $(NASM) -f bin -o ../$(1).COM $(shell echo $(1) | tr A-Z a-z).asm
endef
$(foreach o,$(SUELTAS),$(eval $(call SUELTA,$(o))))

$(B)/EDITAR.COM: ordenes/editar.asm | $(B)
	$(CP437) $< $(B)/gen/editar.asm && $(NASM) -f bin -o $@ $(B)/gen/editar.asm

$(B)/TECLADO.COM: ordenes/teclado.asm | $(B)
	$(CP437) $< $(B)/gen/teclado.asm && $(NASM) -f bin -o $@ $(B)/gen/teclado.asm

$(B)/DISCORAM.SYS: ordenes/discoram.asm | $(B)
	$(CP437) $< $(B)/gen/discoram.asm && $(NASM) -f bin -o $@ $(B)/gen/discoram.asm

$(B)/MAS.COM: ordenes/mas.asm | $(B)
	$(CP437) $< $(B)/gen/mas.asm && $(NASM) -f bin -o $@ $(B)/gen/mas.asm

$(B)/ORDENAR.COM: ordenes/ordenar.asm | $(B)
	$(CP437) $< $(B)/gen/ordenar.asm && $(NASM) -f bin -o $@ $(B)/gen/ordenar.asm

$(B)/HOLA.COM: prueba/hola.asm | $(B)
	$(CP437) $< $(B)/gen/hola.asm && $(NASM) -f bin -o $@ $(B)/gen/hola.asm

$(B)/ARCH.COM: prueba/arch.asm | $(B)
	$(CP437) $< $(B)/gen/arch.asm && $(NASM) -f bin -o $@ $(B)/gen/arch.asm

$(B)/EXE.EXE: prueba/exe.asm | $(B)
	$(CP437) $< $(B)/gen/exe.asm && $(NASM) -f bin -o $@ $(B)/gen/exe.asm

$(B)/N8.COM: prueba/n8.asm | $(B)
	$(CP437) $< $(B)/gen/n8.asm && $(NASM) -f bin -o $@ $(B)/gen/n8.asm

$(B)/XMS.COM: prueba/xms.asm | $(B)
	$(CP437) $< $(B)/gen/xms.asm && $(NASM) -f bin -o $@ $(B)/gen/xms.asm

$(B)/CUENTA.COM: prueba/cuenta.asm | $(B)
	$(CP437) $< $(B)/gen/cuenta.asm && $(NASM) -f bin -o $@ $(B)/gen/cuenta.asm

$(B)/SALUDO.SYS: prueba/saludo.asm | $(B)
	$(CP437) $< $(B)/gen/saludo.asm && $(NASM) -f bin -o $@ $(B)/gen/saludo.asm

$(B)/LEEME.TXT: LEEME.TXT | $(B)
	$(CP437) $< $(B)/gen/leeme.tmp && sed 's/$$/\r/' $(B)/gen/leeme.tmp > $@

ARCHIVOS = $(B)/NUCLEO86.SYS $(B)/COMMAND.COM $(B)/PASAR.COM $(B)/FORMATEA.COM $(B)/SISTEMA.COM $(B)/PARTIR.COM $(B)/MAS.COM $(B)/ORDENAR.COM $(B)/REVISAR.COM $(B)/ETIQUETA.COM $(B)/ATRIBUTO.COM $(B)/ARBOL.COM $(B)/XCOPIAR.COM $(B)/DISCORAM.SYS $(B)/EDITAR.COM $(B)/TECLADO.COM $(B)/BASIC.COM $(B)/HOLA.COM $(B)/ARCH.COM $(B)/EXE.EXE $(B)/LEEME.TXT AUTOEXEC.BAT prueba/LOTE.BAT

# el disquete: se le da formato (mformat rellena la BPB), se le pone nuestro
# sector de arranque conservando esa BPB, y se copian los archivos
define DISQUETE
	rm -f $@
	mformat -C -f $(1) -v HISPA-8086 -i $@ ::
	python3 pon_arranque.py $(B)/arranque.bin $@
	mcopy -i $@ $(ARCHIVOS) ::
endef

$(B)/hispa8086-%.img: $(B)/arranque.bin $(ARCHIVOS) pon_arranque.py
	$(call DISQUETE,$*)

# lo que solo hace falta para probar (la prueba lo copia a sus disquetes)
PRUEBAS = $(B)/N8.COM $(B)/CUENTA.COM $(B)/SALUDO.SYS $(B)/XMS.COM

# Hispa-BASIC (docs/8086/BASIC.md): varios fuentes; se ensambla desde la
# carpeta de los ya pasados a la página 437, como el núcleo
$(B)/BASIC.COM: basic/basic.asm $(wildcard basic/*.inc) | $(B)
	mkdir -p $(B)/gen/basic
	for f in basic/*.asm basic/*.inc; do $(CP437) $$f $(B)/gen/basic/$$(basename $$f) || exit 1; done
	cd $(B)/gen/basic && $(NASM) -f bin -l basic.lst -o ../../BASIC.COM basic.asm

prueba: $(DISCOS) $(PRUEBAS)
	./prueba/prueba.sh
	./prueba/basic_compara.sh prueba/basic/b0*.bas

# ---- el disquete de Programación (aparte y opcional) ----
# CASTEL.EXE y ENSAMBLA.COM se compilan con el compilador de la etapa 0
# (../castel/ccastel.py) y se ensamblan con NASM, como en castel/pruebas.sh
CASTEL = ../castel
CCASTEL = python3 -I $(CASTEL)/ccastel.py
BIBLIO = $(wildcard $(CASTEL)/biblioteca/*.cas)
$(B)/CASTEL.EXE: $(wildcard $(CASTEL)/compilador/*.cas) $(BIBLIO) $(CASTEL)/ccastel.py | $(B)
	$(CCASTEL) $(CASTEL)/compilador/castel.cas -o $(B)/gen/castel_exe.asm > /dev/null
	$(NASM) -f bin -o $@ $(B)/gen/castel_exe.asm

$(B)/ENSAMBLA.COM: $(CASTEL)/ensamblador/ensambla.cas $(BIBLIO) $(CASTEL)/ccastel.py | $(B)
	$(CCASTEL) $(CASTEL)/ensamblador/ensambla.cas -o $(B)/gen/ensambla_com.asm > /dev/null
	$(NASM) -f bin -o $@ $(B)/gen/ensambla_com.asm

# los textos del disquete, a la página 437 y con fin de línea de DOS (los
# fuentes de Castel van tal cual, en UTF-8: es lo que lee CASTEL)
$(B)/prog/%: programacion/% | $(B)
	mkdir -p $(B)/prog
	$(CP437) $< $(B)/gen/prog.tmp && sed 's/$$/\r/' $(B)/gen/prog.tmp > $@

PROG = $(B)/NUCLEO86.SYS $(B)/COMMAND.COM $(B)/EDITAR.COM $(B)/CASTEL.EXE $(B)/ENSAMBLA.COM \
       $(B)/prog/COMPILA.BAT $(B)/prog/LEEME.TXT $(B)/prog/AUTOEXEC.BAT
PROG_EJ = saludo pares mas
$(B)/programacion-%.img: $(B)/arranque.bin $(PROG) $(BIBLIO) pon_arranque.py
	rm -f $@
	mformat -C -f $* -v PROGRAMA -i $@ ::
	python3 pon_arranque.py $(B)/arranque.bin $@
	mcopy -i $@ $(PROG) ::
	for e in $(PROG_EJ); do mcopy -i $@ $(CASTEL)/ejemplos/$$e.cas ::$$(echo $$e | tr a-z A-Z).CAS || exit 1; done
	mmd -i $@ ::BIB
	for f in $(BIBLIO); do mcopy -i $@ $$f ::BIB/$$(basename $$f .cas | tr a-z A-Z | cut -c1-8).CAS || exit 1; done

.SECONDARY: $(B)/prog/COMPILA.BAT $(B)/prog/LEEME.TXT $(B)/prog/AUTOEXEC.BAT
programacion: $(foreach m,$(MEDIDAS),$(B)/programacion-$(m).img)

$(B)/BARRE.COM: prueba/barre.asm | $(B)
	$(CP437) $< $(B)/gen/barre.asm && $(NASM) -f bin -o $@ $(B)/gen/barre.asm

# el disquete de Programación por dentro, y que leer y ensamblar no van más
# despacio después de compilar (prueba/lentitud.sh)
prueba-programacion: programacion $(DISCOS) $(B)/CUENTA.COM $(B)/BARRE.COM
	./prueba/programacion.sh
	./prueba/lentitud.sh

clean:
	rm -rf $(B)

.PHONY: all prueba programacion prueba-programacion clean
