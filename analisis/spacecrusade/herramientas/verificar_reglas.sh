#!/usr/bin/env bash
# Verifica las reglas (09_reglas_juego.md): regenera reglas_tablas.json y compara con el Z80 en el oraculo.
# Requiere el resultado de build.sh (tmp/sc/work/carga/bank*.bin + juego_m1.z80 en tmp/sc/work o carga).
set -euo pipefail
AQ="$(cd "$(dirname "$0")/.." && pwd)"; ROOT="$(cd "$AQ/../.." && pwd)"
source "$ROOT/tmp/zx/env.sh"
C="$ROOT/tmp/sc/work/carga"
cp "$AQ/assets/json/reglas_tablas.json" "$ROOT/tmp/sc/reglas_tablas.json.prev" 2>/dev/null || true
python3 -I "$AQ/herramientas/sc_reglas.py" "$C" "$AQ" --json --verificar
cmp "$AQ/assets/json/reglas_tablas.json" "$ROOT/tmp/sc/reglas_tablas.json.prev" && echo "reglas_tablas.json IDENTICO (determinista)"
# opcional (lento): python3 -I "$AQ/herramientas/sc_turno_alien.py" "$C"
