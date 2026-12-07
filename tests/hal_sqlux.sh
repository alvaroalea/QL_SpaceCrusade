#!/bin/bash
# hal_sqlux.sh - prueba completa de la HAL (T005): PC + sQLux (raton QIMI y QIMSI + teclado).
# Uso (desde la raiz): source tmp/ql/env.sh; tests/hal_sqlux.sh      (tarda ~3 min)
# Comprueba: pantalla del QL == pantalla del PC (32 KB), clics=3, teclas P (derecha) y espacio vistas, cursor movido +40,+20.
set -u
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
make hal-pc >/dev/null && make hal-ql >/dev/null || exit 2
printf 'd29\n' > build/test/k_p_d; printf 'u29\n' > build/test/k_p_u; printf 'd54\n' > build/test/k_s_d; printf 'u54\n' > build/test/k_s_u
KEYS="15:$R/build/test/k_p_d 16:$R/build/test/k_p_u 17:$R/build/test/k_s_d 18:$R/build/test/k_s_u"
SCRIPT="3000:0,0,0;10000:40,20,0;11000:0,0,1;12000:0,0,0;13000:0,0,1;14000:0,0,0"
rc=0
for m in qimi qimsi; do
  O=build/test/sqlux/hal_$m
  MOUSE=$m MOUSE_SCRIPT="$SCRIPT" KEYS_AT="$KEYS" BOOT="M\$=\"$m\" : EXEC_W flp1_test_hal" \
    FILES="$R/assets/build/tiles.bin $R/assets/build/sprites.bin $R/assets/build/fuente.bin" DONE=fin_txt DUMP_ON=listo_txt \
    tests/run_sqlux.sh build/test/ql/test_hal $O 120 > $O.log 2>&1
  cmp -s $O/dump_listo_txt.scr build/test/pc_hal.scr && p=OK || p=FALLA
  grep -q "clics=3 .*y_final=148" $O/flp2/hal_txt && grep -q "keys_vistas=0x0018" $O/flp2/hal_txt && e=OK || e=FALLA
  echo "$m: pantalla QL==PC: $p; entrada: $e"
  [ $p = OK ] && [ $e = OK ] || rc=1
done
exit $rc
