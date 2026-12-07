#!/bin/bash
# perf_run.sh [N_PARTIDAS] [VEL] - T008: perfil de la logica en sQLux. Requiere: source tmp/ql/env.sh
#   Compila tests/test_perf.c (+ logica) con qcc -ms, lo ejecuta en sQLux con SQLUX_PROF y escribe el informe por funcion.
#   N_PARTIDAS: 1 = M1 (1 grupo), 2 = + M5 (3 grupos), 3 = + M10 (3 grupos). VEL = SPEED de sQLux (los ciclos no dependen de ella).
#   Salida: build/test/perf/ (informe.txt, prof.txt, flp2/perf_txt con los hashes de las partidas).
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
N=${1:-1}; VEL=${2:-8.0}
O=$R/build/test/perf; S=$R/tmp/t8/s; mkdir -p $O $S
LOG="sc_rng sc_dados sc_mapa sc_grupos sc_reglas sc_juego sc_ia sc_codigo"
SRC="$R/tests/test_perf.c"; ORD="test_perf.s"
for f in $LOG; do SRC="$SRC $R/src/logic/$f.c"; ORD="$ORD $f.s"; done
SRC="$SRC $R/src/data/sc_campana.c $R/src/data/sc_tablas.c $R/src/hal/hal_ql_env.c ${PERF_ASM:-}"
CF="-O -DPLAT_QL -DPERF_QL -DPERF_N=$N ${PERF_CFLAGS:-}"
( cd $O && qcc $CF -I$R/src/logic -I$R/src/data -I$R/tests -ms -o test_perf $SRC 2>&1 | grep -v "^test_perf: dataspace" ; ls -l test_perf | awk '{print "tamano",$5}' )
[ -f $O/test_perf ] || { echo "no compila"; exit 2; }
# .s de cada modulo (qcc -S escribe junto al fuente: se compila una copia en tmp)
CP=$(mktemp -d -p $R/tmp); cp $R/src/logic/*.c $R/src/logic/*.h $R/src/data/*.h $R/tests/test_perf.c $R/tests/test_juego.c $CP/
( cd $CP && for f in test_perf $LOG; do qcc -S $CF -I. $f.c >/dev/null 2>&1; done )
for f in test_perf $LOG; do cp $CP/$f.s $S/$f.s; done
echo $ORD | tr ' ' '\n' > $S/orden.txt
# region de biblioteca (todo lo que va tras los modulos del programa) -> se atribuye al que llama
read LO HI < <(python3 -I - $O/test_perf.MAP $S/orden.txt <<'PY'
import re,sys
mods=[]
for l in open(sys.argv[1]):
    m=re.match(r'^(\S.{0,11}):\s+TEXT=([0-9A-F]+)',l)
    if m: mods.append(int(m.group(2),16))
n=len(open(sys.argv[2]).read().split())
a=sum(mods[:1+n]); 
# main = juego_main: se busca en el .s del test; aqui solo se da el inicio de la region relativo a crt_o (se ajusta en perf_report)
print(a, sum(mods))
PY
)
echo "$LO $HI" > $O/lib_abs.txt
# direccion de juego_main en el MAP (por el .s no: se usa el orden) -> relativo = abs - addr(juego_main); lo da perf_report; aqui se usa una pasada previa
MAINOFF=$(python3 -I - $O/test_perf $S/orden.txt $O/test_perf.MAP <<'PY'
import re,sys
d=open(sys.argv[1],'rb').read()
mods=[]
for l in open(sys.argv[3]):
    m=re.match(r'^(\S.{0,11}):\s+TEXT=([0-9A-F]+)',l)
    if m: mods.append(int(m.group(2),16))
base=mods[0]
labs=[]; intext=False
for l in open(sys.argv[2].replace('orden.txt','test_perf.s')):
    if l.startswith('\t.sect\t.text'): intext=True
    elif re.match(r'^\t\.sect\t\.(data|bss|rom)',l): intext=False
    m=re.match(r'^(_[A-Za-z0-9_]+):',l)
    if m and intext: labs.append(m.group(1))
links=[o for o in range(base,base+mods[1],2) if d[o:o+2]==b'\x4e\x56']
print(links[labs.index('_juego_main')])
PY
)
LOREL=$((LO - MAINOFF)); HIREL=$((HI - MAINOFF))
rm -f $O/prof.txt
export SQLUX_PROF=$O/prof.txt SQLUX_PROF_LIB="$LOREL $HIREL"
FILES="" SPEED=$VEL DONE=perf_txt BOOT="EXEC_W flp1_test_perf" $R/tests/run_sqlux.sh $O/test_perf $O 3000 | tail -12
python3 -I $R/tests/perf_report.py $O/test_perf $O/test_perf.MAP $S $O/prof.txt > $O/informe.txt 2>$O/informe.err; cat $O/informe.txt; head -5 $O/informe.err
