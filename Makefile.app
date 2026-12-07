# Makefile.app (T007): aplicacion jugable (src/app). Se incluye desde el Makefile principal (usa su variable B).
#   make app-pc        compila la aplicacion para PC (gcc c89 pedantic, hal_pc) -> build/test/app/app_pc (solo pruebas; sin pantalla)
#   make app           compila con qcc build/final/spacecrusade + boot + datos y crea la imagen unica spacecrusade.img/.win con los dos idiomas (se eligen al arrancar; si no cupiera en 720 KB, en varios discos) (source tmp/ql/env.sh)
#   make app-bot-pc    bot de pruebas en PC (juega una partida completa y deja capturas build/test/app/*.scr)
#   make app-bot-ql    version QL con bot y capturas (build/test/app/ql_bot/spacecrusade); ejecutar con tests/app_sqlux.sh
#   make app-mouse-ql  version QL normal para la prueba con raton guionizado (build/test/app/ql_mouse/spacecrusade)
#   make campana       genera la campana (spacecrusade_s_cam + sc1..scC) en build/final/ (y la inglesa spacecrusade_e_*) desde campanas/clasica_es y campanas/classic_en (doc/campanas.md); lo hacen solos app, app-pc y los demas
APPDIR   = src/app
APPSRC   = $(APPDIR)/app_main.c $(APPDIR)/app_ui.c $(APPDIR)/app_game.c $(APPDIR)/app_comp.c $(APPDIR)/app_iso.c $(APPDIR)/app_cartas.c $(APPDIR)/app_fx.c $(APPDIR)/app_gfx.c $(APPDIR)/app_isoa.c $(APPDIR)/app_campana.c
APPLOGIC = src/logic/sc_rng.c src/logic/sc_dados.c src/logic/sc_mapa.c src/logic/sc_grupos.c src/logic/sc_reglas.c src/logic/sc_juego.c src/logic/sc_ia.c src/logic/sc_codigo.c
APPDATA  = src/data/sc_campana.c src/data/sc_tablas.c src/data/iso_tab.c
APPHAL   = src/hal/hal_draw.c src/hal/qla1.c
APPINC   = -Isrc/logic -Isrc/data -Isrc/hal -Isrc/app
APPASSETS = tiles unidades2d ui comp bitmaps iso
ISOF     = -DAPP_ISO_DRAW
FINAL    = build/final
BOT      = $(APPDIR)/app_bot.c
BOTSEED  = 226
# qcc busca los #include en el directorio actual: se compila desde el directorio de salida con rutas relativas
#   ASM=1 (make app ASM=1, app-bot-ql ASM=1...) compila con -DSC_ASM y src/asm/sc_asm.asm (T012)
# (pruebas: build/test/app/ql_xxx = 4 niveles; final: build/final/obj = 3 niveles)
ifeq ($(ASM),1)
ASMF = -DSC_ASM
ASMS = src/asm/sc_asm.asm
endif
# fuego del titulo, iconos y nieve del radar en ensamblador (src/asm/fx_asm.asm, game_asm.asm, iso_asm.asm; referencias en C: app_fx.c, app_gfx.c, app_isoa.c). FXASM=0 compila solo con las referencias en C.
ifneq ($(FXASM),0)
FXF = -DFX_ASM
FXS = src/asm/fx_asm.asm src/asm/game_asm.asm src/asm/iso_asm.asm
endif
SNDF = -DHAL_SND
SNDSRC = src/hal/hal_snd.c src/lib/qlsound/psg_board.c src/lib/qlsound/psg_irq.s
QAPP = qcc -O -DPLAT_QL $(SNDF) $(ISOF) $(ASMF) $(FXF) -I../../../../src/lib/qlsound -I../../../../src/logic -I../../../../src/data -I../../../../src/hal -I../../../../src/app
QSRC = $(addprefix ../../../../,$(APPSRC) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_ql.c src/hal/hal_ql_env.c src/hal/hal_ql_sys.asm $(SNDSRC) $(ASMS) $(FXS))

app-pc: campana
	mkdir -p $(B)/app
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(ISOF) $(APPINC) -o $(B)/app/app_pc $(APPSRC) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_pc.c
app-bot-pc: campana
	mkdir -p $(B)/app
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(ISOF) $(BOTFLAGS) -DAPP_BOT -DAPP_SHOT -DAPP_SEED=$(BOTSEED) -DBOT_NG=1 -DBOT_MISION=1 $(APPINC) -o $(B)/app/app_bot_pc $(APPSRC) $(BOT) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_pc.c
	$(B)/app/app_bot_pc
app-bot-ql:
	mkdir -p $(B)/app/ql_bot
	cd $(B)/app/ql_bot && $(QAPP) -DAPP_BOT -DAPP_SHOT $(BOTFLAGS) -DAPP_SEED=$(BOTSEED) -DBOT_NG=1 -DBOT_MISION=1 -o spacecrusade $(QSRC) ../../../../$(BOT) 2>&1 | tee qcc.log
	ls -l $(B)/app/ql_bot/spacecrusade
app-mouse-ql:
	mkdir -p $(B)/app/ql_mouse
	cd $(B)/app/ql_mouse && $(QAPP) $(BOTFLAGS) -DAPP_SEED=$(BOTSEED) -o spacecrusade $(QSRC) 2>&1 | tee qcc.log
	ls -l $(B)/app/ql_mouse/spacecrusade
app: campana
	mkdir -p $(FINAL)/obj
	cd $(FINAL)/obj && qcc -O -DPLAT_QL $(SNDF) $(ISOF) $(ASMF) $(FXF) -I../../../src/lib/qlsound -I../../../src/logic -I../../../src/data -I../../../src/hal -I../../../src/app -o ../spacecrusade $(addprefix ../../../,$(APPSRC) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_ql.c src/hal/hal_ql_env.c src/hal/hal_ql_sys.asm $(SNDSRC) $(ASMS) $(FXS)) 2>&1 | tee ../qcc.log
	ls -l $(FINAL)/spacecrusade
	for f in $(APPASSETS); do cp assets/build/$$f.bin $(FINAL)/$${f}_bin; done
	python3 -I tools/gen_fuente.py assets/build/fuente.bin $(FINAL)/fuente_bin
	python3 -I tools/gen_snd.py $(FINAL)
	tools/hacer_imagenes.sh
dist: app
.PHONY: dist

# ---- T013: pruebas del compositor y del modo isometrico (PC; requieren python3 con PIL y numpy solo comp-test) ----
#   make comp-test   dibuja las 10 pantallas de comp.bin con app_comp.c y las compara con el renderizador de referencia (0 px distintos)
#   make iso-test    escenarios (12 misiones x centros x aliens revelados) de iso_walk (C) contra sc_iso.py (analisis/): 0 bytes distintos
comp-test:
	mkdir -p $(B)/comp
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(ISOF) $(APPINC) -o $(B)/comp/test_comp tests/test_comp.c $(APPDIR)/app_comp.c $(APPDIR)/app_ui.c src/hal/hal_draw.c src/hal/qla1.c src/hal/hal_pc.c
	$(B)/comp/test_comp && python3 -I tests/comp_ref.py $(B)/comp
iso-test: campana
	mkdir -p $(B)/iso
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DISO_ZXMAP $(APPINC) -o $(B)/iso/test_iso tests/test_iso.c $(APPDIR)/app_iso.c src/data/iso_tab.c $(APPLOGIC) src/data/sc_campana.c src/data/sc_tablas.c
	$(B)/iso/test_iso $(B)/iso/scen.txt && python3 -I tests/iso_oracle.py $(B)/iso/scen.txt
.PHONY: app-pc app-bot-pc app-bot-ql app-mouse-ql app comp-test iso-test

# ---- T015: sonido (QSound/PSG; datos SCS1 generados por tools/gen_snd.py desde analisis/spacecrusade/assets/musica) ----
#   make snd-data   genera build/final/sonido_bin y musica_bin
#   make snd-pc     convierte, reproduce los flujos con hal_snd.c en PC y compara con los .psg originales (0 cuadros distintos)
#   (QL: la aplicacion se compila con -DHAL_SND; ver "app"; prueba en sQLux: tests/snd_sqlux.sh)
snd-data:
	python3 -I tools/gen_snd.py $(FINAL)
snd-pc:
	mkdir -p $(B)/snd
	python3 -I tools/gen_snd.py $(B)/snd
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC -DHAL_SND -Isrc/hal -Isrc/logic -o $(B)/snd/test_snd tests/test_snd.c src/hal/hal_snd.c src/hal/hal_pc.c src/hal/hal_draw.c src/hal/qla1.c
	$(B)/snd/test_snd $(B)/snd > $(B)/snd/traza.txt
	python3 -I tests/snd_oracle.py $(B)/snd/traza.txt
.PHONY: snd-data snd-pc

# ---- T019: guion de victoria por mision hecho con la interfaz (BOT_SCEN) ----
#   make app-scen-pc M=<1..12>   juega la mision M (1 grupo) con clics: setup de cartas, usa orden y equipo, acciona el objetivo y acaba en el informe de victoria
#   capturas en $(SHOTDIR) (por defecto build/test/app/scen/mNN); el resultado sale por stderr (RESULT ... ui_hits assists)
M ?= 1
SCENSEED ?= 226
app-scen-pc: campana
	mkdir -p $(B)/app/scen/m$(M)
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(ISOF) $(BOTFLAGS) -DAPP_BOT -DBOT_SCEN -DAPP_SHOT -DAPP_SEED=$(SCENSEED) -DBOT_NG=$(or $(NG),1) -DBOT_MISION=$(M) -DBOT_WARM=$(or $(WARM),0) $(APPINC) -o $(B)/app/scen/app_scen_pc_$(M) $(APPSRC) $(BOT) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_pc.c
	APP_SHOTDIR=$(B)/app/scen/m$(M) $(B)/app/scen/app_scen_pc_$(M)
.PHONY: app-scen-pc

# ---- T019: recorrido de las 12 misiones al arrancar (capturas 2D y 3D) ----
#   make app-tour-pc   -> build/test/app/tour/tour_NN_{2d,3d,2d_obj,3d_obj}.scr ; make app-tour-ql (sQLux: tests/app_sqlux_run.sh tour)
app-tour-pc: campana
	mkdir -p $(B)/app/tour
	gcc -std=c89 -pedantic -Wall -Wextra -O2 -DPLAT_PC $(ISOF) -DAPP_TOUR -DAPP_SHOT $(APPINC) -o $(B)/app/tour/app_tour_pc $(APPSRC) $(APPLOGIC) $(APPDATA) $(APPHAL) src/hal/hal_pc.c
	APP_SHOTDIR=$(B)/app/tour $(B)/app/tour/app_tour_pc
app-tour-ql:
	mkdir -p $(B)/app/ql_tour
	cd $(B)/app/ql_tour && $(QAPP) -DAPP_TOUR -DAPP_SHOT -o spacecrusade $(QSRC) 2>&1 | tee qcc.log
	ls -l $(B)/app/ql_tour/spacecrusade
.PHONY: app-tour-pc app-tour-ql

# version QL del guion de victoria (build/test/app/ql_scen/spacecrusade): make app-scen-ql M=1 ; ejecutar con tests/app_sqlux_run.sh scen
app-scen-ql:
	mkdir -p $(B)/app/ql_scen
	cd $(B)/app/ql_scen && $(QAPP) $(ASMF) -DAPP_BOT -DBOT_SCEN -DAPP_SHOT $(BOTFLAGS) -DAPP_SEED=$(SCENSEED) -DBOT_NG=$(or $(NG),1) -DBOT_MISION=$(M) -DBOT_WARM=$(or $(WARM),0) -o spacecrusade $(QSRC) ../../../../$(BOT) 2>&1 | tee qcc.log
	ls -l $(B)/app/ql_scen/spacecrusade
.PHONY: app-scen-ql
