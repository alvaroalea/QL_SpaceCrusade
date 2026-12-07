#!/usr/bin/env bash
# Verificacion de T010 (modo isometrico + composicion de la interfaz). Uso: herramientas/verificar_t010.sh   (requiere build.sh hecho: tmp/sc/work)
# 1) renderizador iso en Python == buffer 0xAE00 del original (12 misiones x 7 centros; con marino; con 32 unidades inyectadas)
# 2) reconstruccion de pantallas desde las ops trazadas == captura del original (celdas 8x8)
# 3) regeneracion de hojas/JSON a un directorio temporal y comparacion con los guardados
set -euo pipefail
AQ="$(cd "$(dirname "$0")/.." && pwd)"; ROOT="$(cd "$AQ/../.." && pwd)"; W="$ROOT/tmp/sc/work"; T="$ROOT/tmp/t010_verif"
source "$ROOT/tmp/zx/env.sh"; mkdir -p "$T"
H="$AQ/herramientas"; S1="$W/carga/s1.z80"; SJ="$W/juego_m1.z80"
python3 -I "$H/sc_iso_verif.py" "$S1" "$T/iso1" 1,2,3,4,5,6,7,8,9,10,11,12 | tail -1
python3 -I "$H/sc_iso_verif.py" "$S1" "$T/iso2" 1,3,5,8,12 --marino | tail -1
python3 -I "$H/sc_iso_verif.py" "$S1" "$T/iso3" 1,3 --unidades | tail -1
python3 -I "$H/sc_ui_traza.py" "$S1" "$T/traza.json" > /dev/null
mkdir -p "$T/out"; cp -r "$AQ/assets" "$T/out/" 2>/dev/null || true
python3 -I "$H/sc_iso_extract.py" "$SJ" "$T/out"
python3 -I "$H/sc_ui_extract.py" "$S1" "$SJ" "$T/out" "$T/traza.json"
rc=0
for d in graficos/iso graficos/ui json/iso json/ui; do
  diff -rq "$AQ/assets/$d" "$T/out/assets/$d" >/dev/null && echo "IGUAL $d" || { echo "DISTINTO $d"; rc=1; }
done
exit $rc
