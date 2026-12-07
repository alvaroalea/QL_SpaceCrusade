#!/bin/bash
# dist_sqlux.sh img|win [OUTDIR] [s|e]  (T016) arranca build/final/spacecrusade_<s|e>.img o .win (s = espanol por defecto, e = ingles) en sQLux (Minerva 1.98, 640 KB, SPEED 1.0, QIMSI)
# con boot automatico, pulsa espacio en el titulo y vuelca la pantalla del titulo (dump_t.scr) y del menu (dump_m.scr) en OUTDIR (build/test/dist_<modo>).
# Compara con las capturas del PC (build/test/app/shots/01_titulo.scr, 02_menu.scr). Requiere: source tmp/ql/env.sh
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
M=${1:?uso: dist_sqlux.sh img|win [OUTDIR] [s|e]}; LG=${3:-s}; OUT=${2:-build/test/dist_${M}_$LG}
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
ROMS=${SQLUX_ROMS:-$R/tmp/ql/inst/share/sqlux/roms}
case $M in
  img) DEV="DEVICE = FLP1,$OUT/disco.img,qdos-fs"; BD=FLP1; cp "$R/build/final/spacecrusade_$LG.img" "$OUT/disco.img";;
  win) DEV="DEVICE = WIN1,$OUT/disco.win,qdos-native"; BD=WIN1; cp "$R/build/final/spacecrusade_$LG.win" "$OUT/disco.win";;
  *) echo "img|win"; exit 2;;
esac
cat > "$OUT/sqlux.ini" <<EOT
SYSROM = Minerva_1.98a1.bin
ROMDIR = $ROMS
IPC_ROM = Hermes2_20_rom
RAMTOP = 768
SPEED = 1.0
FAST_STARTUP = 1
SKIP_BOOT = 1
$DEV
BOOT_DEVICE = $BD
WIN_SIZE = 1x
MOUSE = QIMSI
EOT
printf 'd54\n' > "$OUT/kd"; printf 'u54\n' > "$OUT/ku"
export SQLUX_DUMP="$OUT/dump.scr" SQLUX_KEYS="$OUT/keys" SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy
rm -f "$OUT/dump_t.scr" "$OUT/dump_m.scr"
sqlux -f "$OUT/sqlux.ini" > "$OUT/sqlux.log" 2>&1 &
PID=$!
sleep "${T_TIT:-20}"; kill -USR1 $PID; sleep 0.5; cp "$OUT/dump.scr" "$OUT/dump_t.scr"
cp "$OUT/kd" "$OUT/keys"; kill -USR2 $PID; sleep 0.5; cp "$OUT/ku" "$OUT/keys"; kill -USR2 $PID
sleep "${T_MEN:-8}"; kill -USR1 $PID; sleep 0.5; cp "$OUT/dump.scr" "$OUT/dump_m.scr"
kill $PID 2>/dev/null; sleep 0.3; kill -9 $PID 2>/dev/null
P=build/test/app/shots; [ -d $P ] || P=build/test/app
for p in "t 01_titulo" "m 02_menu"; do set -- $p
  if cmp -s "$OUT/dump_$1.scr" "$P/$2.scr"; then echo "$M $2: IGUAL a la captura del PC"; else echo "$M $2: DISTINTA ($(cmp -l "$OUT/dump_$1.scr" "$P/$2.scr" 2>/dev/null | wc -l) bytes)"; fi
done
