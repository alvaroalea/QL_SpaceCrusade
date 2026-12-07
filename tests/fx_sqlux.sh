#!/bin/bash
# fx_sqlux.sh [ASM] [SPEED] - equivalencia C <-> ensamblador del fuego del titulo (tests/test_fx.c) en sQLux, con medida de tiempo.
#   Requiere: source tmp/ql/env.sh. ASM = fichero .asm a probar (por defecto src/asm/fx_asm.asm; para mutaciones, una copia modificada).
#   TAG = directorio de salida (build/test/fx/<tag>, por defecto run). Resultado: <salida>/flp2/fx_txt (OK / FALLA, crc_ref, tiempos en fx_prog_txt).
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
ASM=$(readlink -f "${1:-$R/src/asm/fx_asm.asm}"); VEL=${2:-20}; TAG=${TAG:-run}
O=$R/build/test/fx/$TAG; mkdir -p $O
( cd $O && rm -f test_fx && qcc -O -DPLAT_QL -DFX_ASM ${TFLAGS:-} -I$R/src/app -I$R/src/logic -ms -o test_fx $R/tests/test_fx.c $R/src/app/app_fx.c $ASM $R/src/hal/hal_ql_sys.asm 2>&1 | grep -v "dataspace" )
[ -f $O/test_fx ] || { echo "no compila"; exit 2; }
DONE=fx_txt SPEED=$VEL BOOT="EXEC_W flp1_test_fx" $R/tests/run_sqlux.sh $O/test_fx $O ${TMO:-1200} | tail -20
cat $O/flp2/fx_prog_txt 2>/dev/null | grep -E "t_|FALLO"
grep -q '^OK' $O/flp2/fx_txt 2>/dev/null
