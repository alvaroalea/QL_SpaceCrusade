# Makefile raiz. Uso: source tmp/ql/env.sh  (para qcc)
#   make pc      compila y ejecuta tests en PC (gcc c89 pedantic)
#   make l32     idem con -m32 (long = 32 bits)
#   make ql      compila con qcc los modulos logicos y el test (no ejecuta)
INC     = -Isrc/logic -Isrc/data
LOGIC   = src/logic/sc_rng.c src/logic/sc_dados.c src/logic/sc_mapa.c src/logic/sc_grupos.c
DATA    = src/data/sc_campana.c
GCCFLAGS = -std=c89 -pedantic -Wall -Wextra -O2 $(INC)
B = build/test

# Los tests de PC cargan la campana clasica de build/final/ (SC_CAM_DIR): hace falta `make campana` (lo ejecutan los targets que la necesitan).
pc: campana $(B)/test_logica_pc
	$(B)/test_logica_pc
$(B)/test_logica_pc: $(LOGIC) $(DATA) tests/test_logica.c src/logic/*.h src/data/sc_misiones.h
	mkdir -p $(B)
	gcc $(GCCFLAGS) -o $@ tests/test_logica.c $(LOGIC) $(DATA)

l32: campana
	mkdir -p $(B)
	gcc -m32 $(GCCFLAGS) -o $(B)/test_logica_32 tests/test_logica.c $(LOGIC) $(DATA) && $(B)/test_logica_32

ql:
	mkdir -p $(B)/ql
	cd $(B)/ql && qcc -O -DPLAT_QL -I../../../src/logic -I../../../src/data -o test_logica \
	  ../../../tests/test_logica.c $(addprefix ../../../,$(LOGIC) $(DATA)) 2>&1 | tee qcc.log
	ls -l $(B)/ql/test_logica

# campana: textos de campanas/clasica_es y campanas/classic_en -> binarios spacecrusade_s_cam + _s_sc1..scC y spacecrusade_e_cam + _e_sc1..scC en build/final/ (doc/campanas.md)
campana:
	python3 -I tools/campana.py build campanas/clasica_es build/final
	python3 -I tools/campana.py build campanas/classic_en build/final
	python3 -I tools/campana.py ids src/data/sc_ui_ids.h
	python3 -I tools/campana.py juego assets/game_es.ini build/final
	python3 -I tools/campana.py juego assets/game_en.ini build/final
.PHONY: pc l32 ql campana

# ---- HAL (T005) ----
#   make hal-pc   compila y ejecuta tests/test_hal.c con hal_pc (gcc c89) -> build/test/pc_hal.scr/.ppm
#   make hal-ql   compila con qcc la HAL y el test -> build/test/ql/test_hal
#   tests/run_sqlux.sh build/test/ql/test_hal build/test/sqlux/hal   (ver tests/run_sqlux.sh)
HALINC = -Isrc/logic -Isrc/hal
HALSRC = src/hal/hal_draw.c src/hal/qla1.c
hal-pc:
	mkdir -p $(B)
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(HALINC) -o $(B)/test_hal_pc tests/test_hal.c src/hal/hal_pc.c $(HALSRC)
	$(B)/test_hal_pc && cat $(B)/pc_hal.txt
hal-ql:
	mkdir -p $(B)/ql
	cd $(B)/ql && qcc -O -DPLAT_QL -I../../../src/logic -I../../../src/hal -o test_hal ../../../tests/test_hal.c \
	  ../../../src/hal/hal_ql.c ../../../src/hal/hal_ql_env.c ../../../src/hal/hal_ql_sys.asm \
	  $(addprefix ../../../,$(HALSRC)) 2>&1 | tee qcc_hal.log
	ls -l $(B)/ql/test_hal
.PHONY: hal-pc hal-ql

# ejecuta tests/test_logica en sQLux (requiere make ql y source tmp/ql/env.sh; ~75 s): salida en build/test/sqlux/logica/flp2/salida_txt
ql-run-logica: ql
	tests/run_sqlux.sh $(B)/ql/test_logica $(B)/sqlux/logica 400
# prueba completa de la HAL en PC y sQLux (~1-3 min)
hal-sqlux:
	tests/hal_sqlux.sh
.PHONY: ql-run-logica hal-sqlux

glyph-pc:
	mkdir -p $(B)
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(HALINC) -o $(B)/test_glyph_x tests/test_glyph_x.c src/hal/hal_pc.c $(HALSRC)
	$(B)/test_glyph_x
.PHONY: glyph-pc

include Makefile.app

# ---- T012: ensamblador 68000 (src/asm/sc_asm.asm lo genera tools/gen_asm.py; no editar el .asm) ----
#   make asm        regenera src/asm/sc_asm.asm
#   make asm-pc     golden de la referencia en C en PC (CRC que debe coincidir con el de sQLux)
#   make asm-test   equivalencia C <-> asm en sQLux (source tmp/ql/env.sh; ~20-30 min): build/test/asm/run/flp2/asm_txt
asm:
	python3 -I tools/gen_asm.py
asm-pc:
	mkdir -p $(B)/asm
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(INC) -Isrc/hal -o $(B)/asm/test_asm_pc tests/test_asm.c $(LOGIC) src/logic/sc_reglas.c src/logic/sc_juego.c src/logic/sc_ia.c $(DATA) src/data/sc_tablas.c $(HALSRC)
	$(B)/asm/test_asm_pc
asm-test:
	tests/asm_sqlux.sh
.PHONY: asm asm-pc asm-test

# ---- campanas (doc/campanas.md) ----
#   make campana-test   comprueba la carga de campanas (build/final/ + copias malas en build/test/campana_mala/) y el conversor tools/campana.py
campana-test: campana
	mkdir -p $(B)
	gcc $(GCCFLAGS) -o $(B)/test_campana tests/test_campana.c $(DATA)
	$(B)/test_campana
	python3 -I tests/test_campana.py
.PHONY: campana-test
