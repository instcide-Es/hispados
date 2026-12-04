# Hispa-8086: el sistema de la familia para 8086, 8088, V20, 80186 y 286.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   make            los cuatro disquetes (build/hispa8086-NNN.img):
#                     360 K   5¼ doble densidad: el de los PC y XT (el de referencia)
#                     720 K   3½ doble densidad: XT tardíos, portátiles, PS/2 modelo 30
#                     1,2 M   5¼ alta densidad: los AT (286)
#                     1,44 M  3½ alta densidad: 286 tardíos en adelante
#                   y el de Oficina, con las aplicaciones (PLUMA y CUENTAS),
#                   en las mismas cuatro medidas (build/oficina8086-NNN.img)
#   make prueba     arranca los cuatro en QEMU y comprueba lo que sale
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
# (0.17) lo que lee CONFIG.SYS, aparte (config86.asm): con los símbolos del
# núcleo (su mapa, por sim86.py), y que quepa en su sitio (CFG_TAM)
$(B)/CONFIG86.BIN: config86.asm $(B)/NUCLEO86.SYS sim86.py | $(B)
	python3 sim86.py $(B)/gen/nucleo.map $(B)/gen/nucleo_sim.inc
	$(CP437) config86.asm $(B)/gen/config86.asm
	cd $(B)/gen && $(NASM) -f bin -l config86.lst -o ../CONFIG86.BIN config86.asm
	@n=$$(stat -c %s $@); t=$$(grep -i '^CFG_TAM ' $(B)/gen/nucleo_sim.inc | sed 's/.*0x//'); if [ $$n -gt $$(printf %d 0x$$t) ]; then echo "CONFIG86.BIN mide $$n octetos: no cabe en CFG_TAM"; exit 1; fi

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
SUELTAS = ETIQUETA ATRIBUTO ARBOL XCOPIAR REVISAR INSTALAR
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

# VELOCIDA, la velocidad real del equipo (ordenes/velocida.asm; las
# referencias del XT las saca prueba/velocidad_xt.py)
$(B)/VELOCIDA.COM: ordenes/velocida.asm | $(B)
	$(CP437) $< $(B)/gen/velocida.asm && $(NASM) -f bin -l $(B)/gen/velocida.lst -o $@ $(B)/gen/velocida.asm

$(B)/MAS.COM: ordenes/mas.asm | $(B)
	$(CP437) $< $(B)/gen/mas.asm && $(NASM) -f bin -o $@ $(B)/gen/mas.asm

# el menú de las aplicaciones (ordenes/menu.asm)
$(B)/MENU.COM: ordenes/menu.asm | $(B)
	$(CP437) $< $(B)/gen/menu.asm && $(NASM) -f bin -o $@ $(B)/gen/menu.asm

$(B)/ORDENAR.COM: ordenes/ordenar.asm | $(B)
	$(CP437) $< $(B)/gen/ordenar.asm && $(NASM) -f bin -o $@ $(B)/gen/ordenar.asm

# ---- PLUMA, el procesador de textos (va en el disquete de Oficina) ----
PLUMA_FUENTES = pluma/pluma.asm pluma/texto.inc pluma/pantalla.inc pluma/archivo.inc \
                pluma/imprime.inc pluma/dialogo.inc pluma/letras.inc pluma/variables.inc
$(B)/PLUMA.COM: $(PLUMA_FUENTES) | $(B)
	mkdir -p $(B)/gen/pluma
	for f in $(PLUMA_FUENTES); do $(CP437) $$f $(B)/gen/$$f || exit 1; done
	cd $(B)/gen/pluma && $(NASM) -f bin -l pluma.lst -o ../../PLUMA.COM pluma.asm
$(B)/PLUMA.TXT: pluma/PLUMA.TXT | $(B)
	$(CP437) $< $(B)/gen/pluma.tmp && sed 's/$$/\r/' $(B)/gen/pluma.tmp > $@
OFICINA += $(B)/PLUMA.COM $(B)/PLUMA.TXT
# ---- fin de PLUMA ----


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

# los controladores y programas de prueba de DEVICE=, IOCTL y la red
# (prueba/partes_drivers.sh): uno en formato .EXE, uno de bloque «de quitar
# y poner» con sus dos discos de 20 K detrás, y los que les preguntan
$(B)/SALUDOX.SYS: prueba/saludox.asm | $(B)
	$(CP437) $< $(B)/gen/saludox.asm && $(NASM) -f bin -o $@ $(B)/gen/saludox.asm

$(B)/DISQUITO.SYS: prueba/disquito.asm | $(B)
	$(CP437) $< $(B)/gen/disquito.asm && $(NASM) -f bin -o $(B)/gen/disquito.bin $(B)/gen/disquito.asm
	rm -f $(B)/gen/dq1.img $(B)/gen/dq2.img
	mformat -C -i $(B)/gen/dq1.img -t 5 -h 1 -s 8 -r 1 -c 1 -v UNO ::
	mformat -C -i $(B)/gen/dq2.img -t 5 -h 1 -s 8 -r 1 -c 1 -v DOS ::
	printf 'disco uno\r\n' > $(B)/gen/UNO.TXT && mcopy -i $(B)/gen/dq1.img $(B)/gen/UNO.TXT ::
	printf 'disco dos\r\n' > $(B)/gen/DOS.TXT && mcopy -i $(B)/gen/dq2.img $(B)/gen/DOS.TXT ::
	cat $(B)/gen/disquito.bin $(B)/gen/dq1.img $(B)/gen/dq2.img > $@

$(B)/LANZA.COM: prueba/lanza.asm | $(B)
	$(CP437) $< $(B)/gen/lanza.asm && $(NASM) -f bin -o $@ $(B)/gen/lanza.asm
$(B)/ESPERA.COM: prueba/espera.asm | $(B)
	$(CP437) $< $(B)/gen/espera.asm && $(NASM) -f bin -o $@ $(B)/gen/espera.asm
$(B)/FICHAS.COM: prueba/fichas.asm | $(B)
	$(CP437) $< $(B)/gen/fichas.asm && $(NASM) -f bin -o $@ $(B)/gen/fichas.asm
$(B)/ABIERTO.COM: prueba/abierto.asm | $(B)
	$(CP437) $< $(B)/gen/abierto.asm && $(NASM) -f bin -o $@ $(B)/gen/abierto.asm
$(B)/PILA.COM: prueba/pila.asm | $(B)
	$(CP437) $< $(B)/gen/pila.asm && $(NASM) -f bin -o $@ $(B)/gen/pila.asm
$(B)/DOSCAB.SYS: prueba/doscab.asm | $(B)
	$(CP437) $< $(B)/gen/doscab.asm && $(NASM) -f bin -o $@ $(B)/gen/doscab.asm
$(B)/IOCTL.COM: prueba/ioctl.asm | $(B)
	$(CP437) $< $(B)/gen/ioctl.asm && $(NASM) -f bin -o $@ $(B)/gen/ioctl.asm

$(B)/PAQUETE.COM: prueba/paquete.asm | $(B)
	$(CP437) $< $(B)/gen/paquete.asm && $(NASM) -f bin -o $@ $(B)/gen/paquete.asm

$(B)/LEEME.TXT: LEEME.TXT | $(B)
	$(CP437) $< $(B)/gen/leeme.tmp && sed 's/$$/\r/' $(B)/gen/leeme.tmp > $@

ARCHIVOS = $(B)/NUCLEO86.SYS $(B)/CONFIG86.BIN $(B)/COMMAND.COM $(B)/PASAR.COM $(B)/FORMATEA.COM $(B)/SISTEMA.COM $(B)/PARTIR.COM $(B)/MAS.COM $(B)/ORDENAR.COM $(B)/REVISAR.COM $(B)/ETIQUETA.COM $(B)/ATRIBUTO.COM $(B)/ARBOL.COM $(B)/XCOPIAR.COM $(B)/DISCORAM.SYS $(B)/EDITAR.COM $(B)/TECLADO.COM $(B)/INSTALAR.COM $(B)/MENU.COM $(B)/BASIC.COM $(B)/VELOCIDA.COM $(B)/HOLA.COM $(B)/ARCH.COM $(B)/EXE.EXE $(B)/LEEME.TXT AUTOEXEC.BAT prueba/LOTE.BAT

# el disquete: se le da formato (mformat rellena la BPB), se le pone nuestro
# sector de arranque conservando esa BPB, y se copian los archivos
define DISQUETE
	@n=$$(stat -c %s $(B)/NUCLEO86.SYS); if [ $$n -gt 16384 ]; then echo "NUCLEO86.SYS mide $$n octetos: la regla es menos de 16 K (y arranque.asm no carga más de unos 29,5 K)"; exit 1; fi
	rm -f $@
	mformat -C -f $(1) -v HISPA-8086 -i $@ ::
	python3 pon_arranque.py $(B)/arranque.bin $@
	mcopy -i $@ $(ARCHIVOS) ::
endef

$(B)/hispa8086-%.img: $(B)/arranque.bin $(ARCHIVOS) pon_arranque.py
	$(call DISQUETE,$*)

# ---- las aplicaciones del disquete de Oficina: cada una tiene su bloque y se
# añade a OFICINA (OFICINA += ...); PLUMA, más arriba ----
# CUENTAS, la hoja de cálculo (programas/cuentas.asm y sus programas/cuentas/*.inc)
CUENTAS_INC = $(wildcard programas/cuentas/*.inc)
$(B)/CUENTAS.COM: programas/cuentas.asm $(CUENTAS_INC) | $(B)
	mkdir -p $(B)/gen/cuentas
	for f in $(CUENTAS_INC); do $(CP437) $$f $(B)/gen/cuentas/$$(basename $$f) || exit 1; done
	$(CP437) $< $(B)/gen/cuentas.asm && cd $(B)/gen && $(NASM) -f bin -l cuentas.lst -o ../CUENTAS.COM cuentas.asm
$(B)/GASTOS.CSV: programas/GASTOS.CSV | $(B)
	$(CP437) $< $(B)/gen/gastos.tmp && sed 's/$$/\r/' $(B)/gen/gastos.tmp > $@
OFICINA += $(B)/CUENTAS.COM $(B)/GASTOS.CSV
# (fin de CUENTAS)

# el disquete de Oficina (sin sistema), en las cuatro medidas como el del
# sistema: build/oficina8086-NNN.img. Su regla va después de todos los
# «OFICINA +=», que make lee los requisitos al leer la regla
OFICINAS = $(foreach m,$(MEDIDAS),$(B)/oficina8086-$(m).img)
$(B)/oficina8086-%.img: $(OFICINA)
	rm -f $@
	mformat -C -f $* -v OFICINA -i $@ ::
	mcopy -i $@ $(OFICINA) ::

all: $(OFICINAS)

# lo que solo hace falta para probar (la prueba lo copia a sus disquetes)
PRUEBAS = $(B)/N8.COM $(B)/DOSCAB.SYS $(B)/PILA.COM $(B)/ABIERTO.COM $(B)/FICHAS.COM $(B)/ESPERA.COM $(B)/LANZA.COM $(B)/CUENTA.COM $(B)/SALUDO.SYS $(B)/XMS.COM $(B)/SALUDOX.SYS $(B)/DISQUITO.SYS $(B)/IOCTL.COM $(B)/PAQUETE.COM

# Hispa-BASIC (docs/8086/BASIC.md): varios fuentes; se ensambla desde la
# carpeta de los ya pasados a la página 437, como el núcleo
$(B)/BASIC.COM: basic/basic.asm $(wildcard basic/*.inc) | $(B)
	mkdir -p $(B)/gen/basic
	for f in basic/*.asm basic/*.inc; do $(CP437) $$f $(B)/gen/basic/$$(basename $$f) || exit 1; done
	cd $(B)/gen/basic && $(NASM) -f bin -l basic.lst -o ../../BASIC.COM basic.asm

prueba: $(DISCOS) $(PRUEBAS) $(OFICINAS)
	./prueba/prueba.sh
	./prueba/basic_compara.sh prueba/basic/b0*.bas

clean:
	rm -rf $(B)

.PHONY: all prueba clean

# ---- el disquete de Juegos (sin sistema): DERRIBO y MARCIANADA ----
# Va aparte del sistema (que tiene que caber solo en 360 K): se arranca con
# el de Hispa-8086 y se pone en B: (o, con una sola disquetera, cuando lo
# pida). En las cuatro medidas, como el del sistema y el de Oficina:
# build/juegos8086-NNN.img. Cada juego se añade a JUEGOS en su bloque
# (JUEGOS += ...). Las pruebas: prueba/partes_juegos.sh (DERRIBO) y
# prueba/partes_marcianos.sh (MARCIANADA).
$(B)/JUEGOS.TXT: juegos/JUEGOS.TXT | $(B)
	$(CP437) $< $(B)/gen/juegos.tmp && sed 's/$$/\r/' $(B)/gen/juegos.tmp > $@
JUEGOS = $(B)/JUEGOS.TXT

# DERRIBO, pala, pelota y ladrillos (juegos/derribo.asm; DERRIBO /P es la
# prueba del motor)
$(B)/DERRIBO.COM: juegos/derribo.asm | $(B)
	$(CP437) $< $(B)/gen/derribo.asm && $(NASM) -f bin -o $@ $(B)/gen/derribo.asm
JUEGOS += $(B)/DERRIBO.COM

# MARCIANADA, de marcianitos (juegos/marciana.asm). MARPRUEB.COM es el mismo
# fuente con -DPRUEBA: la prueba del motor (no va en el disquete)
$(B)/MARCIANA.COM: juegos/marciana.asm | $(B)
	$(CP437) $< $(B)/gen/marciana.asm && $(NASM) -f bin -o $@ $(B)/gen/marciana.asm
$(B)/MARPRUEB.COM: juegos/marciana.asm | $(B)
	$(CP437) $< $(B)/gen/marprueb.asm && $(NASM) -f bin -DPRUEBA -o $@ $(B)/gen/marprueb.asm
JUEGOS += $(B)/MARCIANA.COM

JUEGOSIMG = $(foreach m,$(MEDIDAS),$(B)/juegos8086-$(m).img)
$(B)/juegos8086-%.img: $(JUEGOS)
	rm -f $@
	mformat -C -f $* -v JUEGOS -i $@ ::
	mcopy -i $@ $(JUEGOS) ::
all: $(JUEGOSIMG)
prueba: $(JUEGOSIMG) $(B)/MARPRUEB.COM
