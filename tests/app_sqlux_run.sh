#!/bin/bash
# app_sqlux_run.sh MODO  -  pruebas de la aplicacion (T007) en sQLux (Minerva 1.98, 640 KB, SPEED 1.0). Requiere: source tmp/ql/env.sh
#   bot    partida completa guionizada por el bot (mision 1, 1 grupo, semilla 226): menus -> briefing -> 17 turnos -> victoria -> informe.
#          Tarda ~10 min (la mayor parte es el calculo del bot en el 68008). Capturas en build/test/app/sqlux_bot/shots/*.scr
#   perf   igual pero compilado con -DAPP_PERF: deja flp2/perf_txt con los ticks por categoria (build/test/app/sqlux_perf)
#   keys   solo teclado (Q/A/O/P, espacio, ENTER, ESC): titulo -> menu -> lista -> briefing -> tablero -> fin de turno (build/test/app/sqlux_keys)
#   keys con BOTF="-DAPP_SHOT -DAPP_ISOSHOT": ademas deja shots/06_tablero.scr y shots/06b_tablero_iso.scr (vista 3D)
#   mouse  menus y primeras acciones con raton QIMSI guionizado (SQLUX_MOUSE), sin bot; capturas en build/test/app/sqlux_mouse/dump_<s>.scr
# Despues: python3 -I tests/scr2png.py DIR/shots/X.scr X.png  (o los dump_N.scr)
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
M=${1:?uso: app_sqlux_run.sh bot|perf|mouse|keys|scen|tour}
FILES="$(for p in ${PKGS:-tiles unidades2d fuente ui comp bitmaps iso}; do echo $R/assets/build/$p.bin; done | tr "\n" " ") $(for f in $R/build/final/spacecrusade_s_*; do echo $f; done | tr "\n" " ")"
export FILES
case $M in
  bot)
    make app-bot-ql >/dev/null || exit 2
    BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=fin_txt \
      tests/app_sqlux.sh build/test/app/ql_bot/spacecrusade build/test/app/sqlux_bot 1500;;
  perf)
    make BOTFLAGS=-DAPP_PERF app-bot-ql >/dev/null || exit 2
    BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=perf_txt \
      tests/app_sqlux.sh build/test/app/ql_bot/spacecrusade build/test/app/sqlux_perf 1500;;
  scen)  # T019: guion de victoria de la mision $MIS (por defecto 1) hecho con la interfaz: setup de cartas, ordenes/equipo, accion, informe. Capturas en build/test/app/sqlux_scen_$MIS/shots
    make app-scen-ql M=${MIS:-1} WARM=${WARM:-0} ASM=${ASM:-1} >/dev/null || exit 2
    BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=fin_txt \
      tests/app_sqlux.sh build/test/app/ql_scen/spacecrusade build/test/app/sqlux_scen_${MIS:-1} ${TMO:-900};;
  tour)  # T019: las 12 misiones al arrancar (2D y 3D): build/test/app/sqlux_tour/shots/tour_NN_*.scr
    make app-tour-ql ASM=${ASM:-1} >/dev/null || exit 2
    BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=fin_txt \
      tests/app_sqlux.sh build/test/app/ql_tour/spacecrusade build/test/app/sqlux_tour ${TMO:-1500};;
  mouse)
    make app-mouse-ql >/dev/null || exit 2
    MOUSE=qimsi MOUSE_SCRIPT="$(python3 -I tests/app_mouse_script.py)" BOOT='D$="flp1_" : L$="s" : M$="qimsi" : EXEC_W flp1_spacecrusade' SPEED=1.0 \
      DONE=none_txt DUMPS="${DUMPS:-10 16 22 30 36 42 48 54 60 66 72 78 84 90 100 110 120 130 140 150 160}" \
      tests/app_sqlux.sh build/test/app/ql_mouse/spacecrusade build/test/app/sqlux_mouse 175;;
  keys)
    # teclado (sin raton): espacio = clic en (128,128); Q sube el cursor; ENTER = aceptar/fin de turno; ESC = atras.
    # codigos de SQLUX_KEYS (fila^7)*8+bit: espacio 54, Q 11, ENTER 48, ESC 51
    make BOTFLAGS="${BOTF:-}" app-mouse-ql >/dev/null || exit 2
    K=build/test/app/keys; mkdir -p $K
    k() { printf '%s\n' "$2" > $K/$1; }
    k sp_d d54; k sp_u u54; k q_d d11; k q_u u11; k en_d d48; k en_u u48; k es_d d51; k es_u u51
    KEYS_AT="12:$K/sp_d 12.5:$K/sp_u 16:$K/q_d 17.2:$K/q_u 19:$K/sp_d 19.5:$K/sp_u 23:$K/es_d 23.4:$K/es_u 26:$K/en_d 26.4:$K/en_u 30:$K/en_d 30.4:$K/en_u 34:$K/sp_d 34.4:$K/sp_u 44:$K/en_d 44.4:$K/en_u" \
      BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=none_txt DUMPS="${DUMPS:-10 15 18 21 25 28 32 36 41 50 56 62}" \
      tests/app_sqlux.sh build/test/app/ql_mouse/spacecrusade build/test/app/sqlux_keys 70;;
  *) echo "modo desconocido"; exit 2;;
esac
