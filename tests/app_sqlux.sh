#!/bin/bash
# app_sqlux.sh - variante de run_sqlux.sh para la aplicacion (T007): ademas vigila los ficheros marcador s_<nombre>_txt de FLP2
# (los crea ui_shot() de la aplicacion compilada con -DAPP_SHOT) y a cada uno nuevo vuelca la pantalla -> OUTDIR/shots/<nombre>.scr.
# Mismas variables que run_sqlux.sh; DONE por defecto fin_txt (lo escribe la aplicacion de pruebas al terminar).
# (copia de) run_sqlux.sh - ejecuta un ejecutable QL en sQLux (Minerva 1.98 + TK2, RAMTOP 768 = 640 KB, SPEED 1.0,
# IPC_ROM Hermes2_20_rom) y recoge su salida. Requiere: source tmp/ql/env.sh (qltools, sqlux).
#
# Uso:  tests/run_sqlux.sh EXE OUTDIR [TIMEOUT_S]
#   EXE      ejecutable QL compilado con qcc (se llama flp1_<nombre>; el nombre sin punto)
#   OUTDIR   directorio NUEVO o de pruebas (se reutiliza solo si lo creo este script); aqui quedan
#            sqlux.ini, boot, disco.img, sqlux.log, flp2/ (unidad FLP2 = carpeta del anfitrion: ahi
#            escribe el programa sus ficheros de salida, p. ej. flp2_salida_txt) y dump_N.scr
# Variables de entorno opcionales:
#   FILES="f1 f2"   ficheros extra que se copian a flp1_ (assets, etc.)
#   DONE=nombre     fichero de FLP2 cuya aparicion (y 2 s sin cambios) da por terminada la prueba
#                   (por defecto salida_txt; si no aparece, termina al agotar TIMEOUT_S). Al final se muestran todos los *_txt de FLP2
#   DUMP_ON=nombre  vuelca la pantalla (-> OUTDIR/dump_<nombre>.scr) 0,5 s despues de que aparezca ese fichero en FLP2
#                   (el programa lo crea cuando ha terminado de dibujar: no depende del tiempo de arranque)
#   DUMPS="3 6"     segundos desde el arranque en que se vuelca la pantalla (SIGUSR1) -> OUTDIR/dump_<s>.scr (32 KB)
#   MOUSE=qimi|qimsi  tipo de raton emulado (qimsi desactiva TK2: comparten el puerto de ROM)
#   MOUSE_SCRIPT="ms:dx,dy,b;..."  guion de raton (SQLUX_MOUSE)
#   KEYS_AT="seg:fichero ..."  a esos segundos se copia fichero a OUTDIR/keys y se envia SIGUSR2 (lineas dNN/uNN, codigos QL)
#   EXTRA_INI="QSROM = x.rom"  lineas extra del sqlux.ini (T015: QSound)
#   BOOT="..."      cuerpo del fichero boot (por defecto EXEC_W flp1_<exe>)
#   SPEED=1.0       velocidad de sQLux
#   DISPLAY_MODE    por defecto SDL_VIDEODRIVER=offscreen + render software (sin ventana); NOVIDEO=0 para usar el escritorio
# Codigo de salida: 0 si el programa produjo el fichero DONE, 1 si no, 2 error de entorno.
set -u
EXE=${1:?uso: run_sqlux.sh EXE OUTDIR [TIMEOUT_S]}; OUT=${2:?}; TMO=${3:-60}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
[ -f "$EXE" ] || { echo "no existe $EXE"; exit 2; }
EXE=$(readlink -f "$EXE"); mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)

command -v sqlux >/dev/null && command -v qltools >/dev/null || { echo "haz: source tmp/ql/env.sh"; exit 2; }
ROMS=${SQLUX_ROMS:-$ROOT/tmp/ql/inst/share/sqlux/roms}
NAME=$(basename "$EXE" | tr '.' '_')
DONE=${DONE:-fin_txt}
mkdir -p "$OUT/shots"; SHOTSEEN=""
mkdir -p "$OUT/flp2" || exit 2
IMG=$OUT/disco.img
# solo se limpian los ficheros que genera este script (no se toca nada mas del directorio)
rm -f "$IMG" "$OUT/sqlux.log"
find "$OUT/flp2" "$OUT" -maxdepth 1 \( -name '*_txt' -o -name 'dump*.scr' \) -type f -delete
find "$OUT/shots" -maxdepth 1 -name '*.scr' -type f -delete 2>/dev/null
truncate -s 737280 "$IMG" && qltools "$IMG" -fdd TEST >/dev/null 2>&1 || { echo "qltools -f fallo"; exit 2; }
BODY=${BOOT:-"EXEC_W flp1_$NAME"}
printf '%s\n' "$BODY" > "$OUT/boot"
( cd "$(dirname "$EXE")" && qltools "$IMG" -W "$(basename "$EXE")" >/dev/null 2>&1 )
( cd "$OUT" && qltools "$IMG" -W boot >/dev/null )
for f in ${FILES:-}; do ( cd "$(dirname "$f")" && qltools "$IMG" -W "$(basename "$f")" >/dev/null ) || echo "aviso: no se copio $f"; done
MOUSEOPT=""; TK2="ROMIM = TK232.rom"
case "${MOUSE:-}" in qimi) MOUSEOPT="MOUSE = QIMI";; qimsi) MOUSEOPT="MOUSE = QIMSI"; TK2="";; esac
cat > "$OUT/sqlux.ini" <<EOF
SYSROM = Minerva_1.98a1.bin
ROMDIR = $ROMS
$TK2
IPC_ROM = Hermes2_20_rom
RAMTOP = 768
SPEED = ${SPEED:-1.0}
FAST_STARTUP = 1
SKIP_BOOT = 1
DEVICE = FLP1,$IMG,qdos-fs
DEVICE = FLP2,$OUT/flp2/,qdos-like
BOOT_DEVICE = FLP1
WIN_SIZE = 1x
$MOUSEOPT
${EXTRA_INI:-}
EOF
export SQLUX_DUMP="$OUT/dump.scr" SQLUX_KEYS="$OUT/keys"
[ -n "${MOUSE_SCRIPT:-}" ] && export SQLUX_MOUSE="$MOUSE_SCRIPT"
[ "${NOVIDEO:-1}" = 1 ] && export SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy
sqlux -f "$OUT/sqlux.ini" > "$OUT/sqlux.log" 2>&1 &
PID=$!
ONDONE=""; T0=$(date +%s.%N); DUMPED=""; KEYED=""; ok=1
while kill -0 $PID 2>/dev/null; do
  sleep 0.2
  EL=$(echo "$(date +%s.%N) - $T0" | bc)
  for s in ${DUMPS:-}; do
    case " $DUMPED " in *" $s "*) continue;; esac
    if [ "$(echo "$EL >= $s" | bc)" = 1 ]; then
      kill -USR1 $PID; sleep 0.3; cp "$OUT/dump.scr" "$OUT/dump_$s.scr" 2>/dev/null; DUMPED="$DUMPED $s"
    fi
  done
  for ka in ${KEYS_AT:-}; do
    s=${ka%%:*}; f=${ka#*:}
    case " $KEYED " in *" $s "*) continue;; esac
    if [ "$(echo "$EL >= $s" | bc)" = 1 ]; then cp "$f" "$OUT/keys"; kill -USR2 $PID; KEYED="$KEYED $s"; fi
  done
  for mk in "$OUT"/flp2/s_*_txt; do
    [ -e "$mk" ] || continue
    nm=$(basename "$mk" _txt); nm=${nm#s_}
    case " $SHOTSEEN " in *" $nm "*) continue;; esac
    sleep 0.3; kill -USR1 $PID; sleep 0.3; cp "$OUT/dump.scr" "$OUT/shots/$nm.scr"; SHOTSEEN="$SHOTSEEN $nm"
  done
  if [ -n "${DUMP_ON:-}" ] && [ -z "$ONDONE" ] && [ -e "$OUT/flp2/$DUMP_ON" ]; then
    sleep 0.5; kill -USR1 $PID; sleep 0.3; cp "$OUT/dump.scr" "$OUT/dump_$DUMP_ON.scr"; ONDONE=1
  fi
  if [ -s "$OUT/flp2/$DONE" ]; then
    A=$(stat -c %s "$OUT/flp2/$DONE"); sleep 2; B=$(stat -c %s "$OUT/flp2/$DONE")
    if [ "$A" = "$B" ] && [ -z "$(for s in ${DUMPS:-}; do case " $DUMPED " in *" $s "*) ;; *) echo x;; esac; done)" ]; then ok=0; break; fi
  fi
  [ "$(echo "$EL >= $TMO" | bc)" = 1 ] && break
done
kill $PID 2>/dev/null; sleep 0.3; kill -9 $PID 2>/dev/null
if [ -s "$OUT/flp2/$DONE" ]; then
  ok=0
  for f in "$OUT"/flp2/*_txt; do echo "--- $f"; cat "$f"; done
else echo "sin $DONE (timeout/cuelgue); ver $OUT/sqlux.log"; fi
exit $ok
