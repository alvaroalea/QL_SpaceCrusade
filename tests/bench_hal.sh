#!/bin/bash
# bench_hal.sh - T008: ciclos por llamada de hal_rect/tile/sprite/glifo en pantalla ($20000) y en RAM. Requiere source tmp/ql/env.sh
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
O=$R/build/test/bench; [ -n "${HALASM:-}" ] && O=$R/build/test/bench_asm; mkdir -p $O
AF=""; AS=""; [ -n "${HALASM:-}" ] && { AF="-DSC_ASM"; AS="$R/src/asm/sc_asm.asm"; }   # HALASM=1: version con ensamblador (T012)
( cd $O && qcc -O -DPLAT_QL $AF -I$R/src/hal -I$R/src/logic -o bench_hal $R/tests/bench_hal.c $R/src/hal/hal_draw.c $R/src/hal/qla1.c $R/src/hal/hal_ql_env.c $AS 2>&1 | grep -v dataspace )
rm -f $O/prof.txt; export SQLUX_PROF=$O/prof.txt
echo "salida" > /dev/null
DONE=none_txt BOOT="EXEC_W flp1_bench_hal" SPEED=20 $R/tests/run_sqlux.sh $O/bench_hal $O/run 25 >/dev/null 2>&1
python3 -I - $O/prof.txt <<'PY'
import sys
m=[tuple(map(int,l.split()[1:])) for l in open(sys.argv[1]) if l.startswith('MARK')]
nm=["rect 16x21","tile 16x21","sprite 16x21 (masc)","glifo 8x11 fondo","glifo 8x11 transp. x%4=0","glifo 8x11 transp. x%4=2"]
d={a:b for a,b in m}
for k,lab in enumerate(["PANTALLA $20000","RAM"]):
    print(lab)
    for j in range(6):
        a=(k*6+j)*2
        print("  %-28s %8d ciclos/llamada" % (nm[j], (d[a+1]-d[a])//20))
PY
