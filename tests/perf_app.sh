#!/bin/bash
# perf_app.sh [VEL] [semilla] - T008: perfil de la aplicacion (bot, mision 1, 1 grupo) en sQLux con marcas de ciclos y perfil por direccion.
#   Requiere: source tmp/ql/env.sh. Compila build/test/app/ql_perf/spacecrusade con -DAPP_PERFQL -ms, lo ejecuta con SQLUX_PROF y
#   escribe build/test/app/sqlux_perfql/informe.txt (ciclos medios y maximos por categoria; funciones calientes por categoria).
#   VEL = SPEED de sQLux (los ciclos no dependen de ella; con 1.0 tarda ~10 min).
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
VEL=${1:-8.0}; SEED=${2:-226}
B=$R/build/test/app/ql_perf; O=$R/build/test/app/sqlux_perfql; S=$R/tmp/t8/sa; mkdir -p $B $O $S
LOGM="app_main app_ui app_game"; LOGIC="sc_rng sc_dados sc_mapa sc_grupos sc_reglas sc_juego sc_ia sc_codigo"
SRC=""; ORD=""
for f in $LOGM; do SRC="$SRC $R/src/app/$f.c"; ORD="$ORD $f.s"; done
for f in $LOGIC; do SRC="$SRC $R/src/logic/$f.c"; ORD="$ORD $f.s"; done
for f in src/data/sc_campana.c src/data/sc_tablas.c; do SRC="$SRC $R/$f"; ORD="$ORD -"; done
for f in hal_draw qla1; do SRC="$SRC $R/src/hal/$f.c"; ORD="$ORD $f.s"; done
SRC="$SRC $R/src/app/app_bot.c $R/src/hal/hal_ql.c $R/src/hal/hal_ql_env.c $R/src/hal/hal_ql_sys.asm"; ORD="$ORD app_bot.s"
CF="-O -DPLAT_QL -DAPP_BOT -DAPP_SEED=$SEED -DBOT_NG=1 -DBOT_MISION=1 -DAPP_PERFQL ${PERF_CFLAGS:-}"
INC="-I$R/src/logic -I$R/src/data -I$R/src/hal -I$R/src/app"
( cd $B && qcc $CF $INC -ms -o spacecrusade $SRC 2>&1 | grep -v dataspace; ls -l spacecrusade | awk '{print "tamano",$5}' )
[ -f $B/spacecrusade ] || { echo "no compila"; exit 2; }
CP=$(mktemp -d -p $R/tmp); mkdir -p $CP/app $CP/logic $CP/hal $CP/data; cp $R/src/app/* $CP/app/; cp $R/src/logic/* $CP/logic/; cp $R/src/hal/* $CP/hal/; cp $R/src/data/*.h $CP/data/
INCS="-I$CP/logic -I$CP/data -I$CP/hal -I$CP/app"
for f in app_main app_ui app_game app_bot; do ( cd $CP/app && qcc -S $CF $INCS $f.c >/dev/null 2>&1 ); cp $CP/app/$f.s $S/$f.s; done
for f in $LOGIC; do ( cd $CP/logic && qcc -S $CF $INCS $f.c >/dev/null 2>&1 ); cp $CP/logic/$f.s $S/$f.s; done
for f in hal_draw qla1; do ( cd $CP/hal && qcc -S $CF $INCS $f.c >/dev/null 2>&1 ); cp $CP/hal/$f.s $S/$f.s; done
echo $ORD | tr ' ' '\n' > $S/orden.txt
rm -r $CP
# region de biblioteca: lo que va despues de app_bot -> se atribuye al que llama
read LO HI MAINOFF < <(python3 -I - $B/spacecrusade $B/spacecrusade.MAP $S <<'PY'
import re,sys
d=open(sys.argv[1],'rb').read()
mods=[]
for l in open(sys.argv[2]):
    m=re.match(r'^(\S.{0,11}):\s+TEXT=([0-9A-F]+)',l)
    if m: mods.append(int(m.group(2),16))
orden=open(sys.argv[3]+'/orden.txt').read().split()
base=mods[0]; lo=sum(mods[:1+len(orden)])
# main de app_main.s
labs=[];intext=False
for l in open(sys.argv[3]+'/app_main.s'):
    if l.startswith('\t.sect\t.text'): intext=True
    elif re.match(r'^\t\.sect\t\.(data|bss|rom)',l): intext=False
    m=re.match(r'^(_[A-Za-z0-9_]+):',l)
    if m and intext: labs.append(m.group(1))
links=[o for o in range(base,base+mods[1],2) if d[o:o+2]==b'\x4e\x56']
print(lo, sum(mods), links[labs.index('_main')])
PY
)
rm -f $O/prof.txt
export SQLUX_PROF=$O/prof.txt SQLUX_PROF_LIB="$((LO - MAINOFF)) $((HI - MAINOFF))"
A=${ASSETS_DIR:-$R/tmp/t8/snap/assets/build}; FILES="$A/menus.bin $A/juego.bin $A/tiles.bin $A/sprites.bin $A/fuente.bin" \
  BOOT='D$="flp1_" : L$="s" : M$="none" : EXEC_W flp1_spacecrusade' SPEED=$VEL DONE=fin_txt $R/tests/app_sqlux.sh $B/spacecrusade $O 3000 | tail -3
python3 -I $R/tests/perf_report.py $B/spacecrusade $B/spacecrusade.MAP $S $O/prof.txt 1,2,3,4,5,6,7,8 main app > $O/informe.txt 2>$O/informe.err; cat $O/informe.txt; head -5 $O/informe.err
