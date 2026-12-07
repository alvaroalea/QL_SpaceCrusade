#!/bin/bash
# app_frames.sh REF_DIR - T008: compara fotograma a fotograma (hash FNV de la pantalla) la aplicacion actual con una copia anterior de
# src/hal y src/app (REF_DIR/hal, REF_DIR/app; sus hal_pc.c con -DHAL_FRAMEHASH). Partidas del bot: "grupos mision semilla". Solo PC.
# Uso: tests/app_frames.sh tmp/t8/src_old [cfg...]   (los assets se leen de ./assets/build: se ejecuta en un directorio con una copia)
set -u
R=$(cd "$(dirname "$0")/.." && pwd); REF=$(cd "${1:?}" && pwd); shift
CFGS=${*:-"1 1 226|3 5 77|2 10 5|3 3 1234|1 7 9|2 12 42|1 2 3"}
W=$(mktemp -d -p $R/tmp); mkdir -p $W/assets $W/build/test/app; cp -r $R/assets/build $W/assets/build
LG="src/logic/sc_rng.c src/logic/sc_dados.c src/logic/sc_mapa.c src/logic/sc_grupos.c src/logic/sc_reglas.c src/logic/sc_juego.c src/logic/sc_ia.c src/logic/sc_codigo.c"
DT="src/data/sc_campana.c src/data/sc_tablas.c"
IFS='|' read -ra L <<< "$CFGS"; bad=0
for cfg in "${L[@]}"; do
  set -- $cfg; NG=$1; MI=$2; SD=$3
  FL="-std=gnu89 -O2 -DPLAT_PC -DHAL_FRAMEHASH -DAPP_BOT -DAPP_SEED=$SD -DBOT_NG=$NG -DBOT_MISION=$MI"
  ( cd $R && gcc $FL -Isrc/logic -Isrc/data -I$REF/hal -I$REF/app -o $W/ref $REF/app/app_main.c $REF/app/app_ui.c $REF/app/app_game.c $REF/app/app_bot.c $LG $DT $REF/hal/hal_draw.c $REF/hal/qla1.c $REF/hal/hal_pc.c
    gcc $FL -Isrc/logic -Isrc/data -Isrc/hal -Isrc/app -o $W/new src/app/app_main.c src/app/app_ui.c src/app/app_game.c src/app/app_bot.c $LG $DT src/hal/hal_draw.c src/hal/qla1.c src/hal/hal_pc.c ) 2>&1 | grep -i " error"
  ( cd $W && ./ref 2> ref.txt >/dev/null; ./new 2> new.txt >/dev/null )
  if cmp -s $W/ref.txt $W/new.txt; then echo "cfg [$cfg]: IDENTICO ($(wc -l < $W/new.txt) fotogramas) $(tail -1 $W/new.txt | cut -c1-70)"; else echo "cfg [$cfg]: DIFIERE"; diff $W/ref.txt $W/new.txt | head -4; bad=1; fi
done
echo "directorio de trabajo: $W"
exit $bad
