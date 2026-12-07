#!/bin/bash
# snd_sqlux.sh - T015: arranca la aplicacion final (build/final, make app) en sQLux con la QSound emulada (QSROM) y SQLUX_QSLOG=1.
# sQLux no tiene salida de audio aqui: registra "QS <reg> <valor>" por cada escritura al AY en build/test/snd/sqlux/sqlux.log.
# Secuencia: titulo (musica en bucle) -> a los 40 s espacio (clic) -> sonido de menu... Resultado: nº de escrituras QS y cabecera.
# Con SIN_QSOUND=1 no monta la tarjeta (comprueba silencio sin error: la aplicacion debe llegar al menu igual).
# Requiere: source tmp/ql/env.sh y make app. La ROM de la QSound (8 KB) sale de tmp/zx/zesarux/src/Qsound_V1.94.rom.
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
OUT=${OUT:-build/test/snd/sqlux}
ROMS=$R/build/test/snd/roms
mkdir -p "$ROMS" "$OUT"
for f in Hermes2_20_rom Minerva_1.98a1.bin TK232.rom; do cp -f "$R/tmp/ql/inst/share/sqlux/roms/$f" "$ROMS/"; done
cp -f "$R/tmp/zx/zesarux/src/Qsound_V1.94.rom" "$ROMS/"
K=$OUT/keys_src; mkdir -p "$K"
printf 'd54\n' > $K/sp_d; printf 'u54\n' > $K/sp_u
FILES="$(for p in tiles unidades2d fuente ui comp bitmaps iso; do echo $R/assets/build/$p.bin; done | tr "\n" " ") $R/build/final/sonido_bin $R/build/final/musica_bin"
export FILES SQLUX_ROMS=$ROMS
[ "${SIN_QSOUND:-0}" = 1 ] && EI="" || EI="QSROM = Qsound_V1.94.rom"
export SQLUX_QSLOG=1
EXTRA_INI="$EI" BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=1.0 DONE=none_txt DUMPS="${DUMPS:-20 50}" \
  KEYS_AT="${KEYS_AT:-40:$K/sp_d 40.4:$K/sp_u}" \
  tests/app_sqlux.sh build/final/spacecrusade "$OUT" "${TMO:-60}" | tail -3
echo "escrituras QS: $(grep -c '^QS ' "$OUT/sqlux.log")"
