# Makefile de assets (escrito a mano; NO lo regenera `qlgfx makefile`). Todo sale de Original/ + assets.json + QL-Manual/ via hojas.py.
# Uso: make [paquetes|verificar|clean|dividir-<hoja>]   (all = paquetes)
PY      ?= python3 -I
PAQ     := tiles sprites fuente ui iso comp bitmaps unidades2d menus juego
BINS    := $(PAQ:%=build/%.bin)
FUENTES := $(shell find Original hojas QL-Manual -type f 2>/dev/null) assets.json hojas.py comp.py tablero_marco.ini
STAMP   := build/.stamp

all: paquetes
.PHONY: all paquetes verificar clean
paquetes: $(BINS)
$(BINS): $(STAMP)
$(STAMP): $(FUENTES)
	@mkdir -p build
	$(PY) hojas.py construir --aceptar
	@touch $@
# reconstruye las pantallas de comp desde los bytes empaquetados y las compara (PNG en tmp-comp/)
verificar: paquetes
	$(PY) comp_verificar.py build tmp-comp
# no borra Original, QL-Manual ni hojas/ (trabajo del usuario); QL-PNG se regenera
clean:
	rm -rf build .work tmp-comp QL-PNG
