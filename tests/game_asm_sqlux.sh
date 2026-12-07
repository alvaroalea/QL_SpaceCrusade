#!/bin/bash
# game_asm_sqlux.sh [ASM] [SPEED] - equivalencia C <-> ensamblador de iconos y nieve del radar (tests/test_game_asm.c) en sQLux, con medida de tiempo.
#   Requiere: source tmp/ql/env.sh. ASM = fichero .asm a probar (por defecto src/asm/game_asm.asm; para mutaciones, una copia modificada).
#   TAG = directorio de salida (build/test/gm/<tag>, por defecto run). Resultado: <salida>/flp2/gm_txt (OK / FALLA, crc_ref, tiempos en gm_prog_txt).
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
ASM=$(readlink -f "${1:-$R/src/asm/game_asm.asm}"); VEL=${2:-20}; TAG=${TAG:-run}
O=$R/build/test/gm/$TAG; mkdir -p $O
( cd $O && rm -f test_game_asm && qcc -O -DPLAT_QL -DFX_ASM ${TFLAGS:-} -I$R/src/app -I$R/src/logic -ms -o test_game_asm $R/tests/test_game_asm.c $R/src/app/app_gfx.c $ASM $R/src/hal/hal_ql_sys.asm 2>&1 | grep -v "dataspace" )
[ -f $O/test_game_asm ] || { echo "no compila"; exit 2; }
DONE=gm_txt SPEED=$VEL BOOT="EXEC_W flp1_test_game_asm" $R/tests/run_sqlux.sh $O/test_game_asm $O ${TMO:-1200} | tail -20
cat $O/flp2/gm_prog_txt 2>/dev/null | grep -E "t_|FALLO"
grep -q '^OK' $O/flp2/gm_txt 2>/dev/null
