#!/bin/bash
# iso_asm_sqlux.sh [ASM] [SPEED] - equivalencia C <-> ensamblador del dibujo isometrico (tests/test_iso_asm.c) en sQLux.
#   Requiere: source tmp/ql/env.sh. ASM = fichero .asm a probar (por defecto src/asm/iso_asm.asm; para mutaciones, una copia modificada).
#   TAG = directorio de salida (build/test/iso_asm/<tag>, por defecto run). Resultado: <salida>/flp2/iso_asm_txt (OK / FALLA).
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
ASM=$(readlink -f "${1:-$R/src/asm/iso_asm.asm}"); VEL=${2:-20}; TAG=${TAG:-run}
O=$R/build/test/iso_asm/$TAG; mkdir -p $O
( cd $O && rm -f test_iso_asm && qcc -O -DPLAT_QL -DFX_ASM ${TFLAGS:-} -I$R/src/app -I$R/src/logic -ms -o test_iso_asm $R/tests/test_iso_asm.c $R/src/app/app_isoa.c $ASM $R/src/hal/hal_ql_sys.asm 2>&1 | grep -v "dataspace" )
[ -f $O/test_iso_asm ] || { echo "no compila"; exit 2; }
DONE=iso_asm_txt SPEED=$VEL BOOT="EXEC_W flp1_test_iso_asm" $R/tests/run_sqlux.sh $O/test_iso_asm $O ${TMO:-600} | tail -20
cat $O/flp2/iso_asm_txt 2>/dev/null
grep -q '^OK' $O/flp2/iso_asm_txt 2>/dev/null
