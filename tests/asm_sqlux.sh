#!/bin/bash
# asm_sqlux.sh [ASM] [SPEED] - T012: test de equivalencia C <-> ensamblador en sQLux (y golden en PC). Requiere: source tmp/ql/env.sh
#   ASM = fichero .asm a probar (por defecto src/asm/sc_asm.asm; para mutaciones, una copia modificada). Salida: build/test/asm/<tag>/flp2/asm_txt
#   TAG = nombre del directorio de salida (por defecto run). Devuelve 0 si el test imprime OK.
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
ASM=$(readlink -f "${1:-$R/src/asm/sc_asm.asm}"); VEL=${2:-20}; TAG=${TAG:-run}
O=$R/build/test/asm/$TAG; mkdir -p $O
LOG="sc_rng sc_dados sc_mapa sc_grupos sc_reglas sc_juego sc_ia sc_codigo"
SRC="$R/tests/test_asm.c"
for f in $LOG; do SRC="$SRC $R/src/logic/$f.c"; done
SRC="$SRC $R/src/data/sc_campana.c $R/src/data/sc_tablas.c $R/src/hal/hal_draw.c $R/src/hal/qla1.c $R/src/hal/hal_ql_env.c $ASM"
( cd $O && rm -f test_asm && qcc -O -DPLAT_QL -DSC_ASM ${TFLAGS:-} -I$R/src/logic -I$R/src/data -I$R/src/hal -ms -o test_asm $SRC 2>&1 | grep -v "dataspace" )
[ -f $O/test_asm ] || { echo "no compila"; exit 2; }
DONE=asm_txt SPEED=$VEL BOOT="EXEC_W flp1_test_asm" $R/tests/run_sqlux.sh $O/test_asm $O ${TMO:-3600} | tail -20
grep -q '^OK' $O/flp2/asm_txt 2>/dev/null
