#!/usr/bin/env bash
# Verifica T014 (11_misiones_cartas.md): regenera snapshots de mision, sprites 2D, JSON de misiones/cartas y ejecuta las pruebas contra el Z80 original.
# Requiere tmp/zx (SkoolKit) y tmp/sc/work/carga (build.sh).  Uso: herramientas/verificar_t014.sh
set -euo pipefail
AQ="$(cd "$(dirname "$0")/.." && pwd)"; ROOT="$(cd "$AQ/../.." && pwd)"
source "$ROOT/tmp/zx/env.sh"
C="$ROOT/tmp/sc/work/carga"; S="$ROOT/tmp/sc/t014/snaps"; H="$AQ/herramientas"
mkdir -p "$S"
[ -f "$S/m12.z80" ] || python3 -I "$H/sc_t014_snaps.py" "$C" "$S"
python3 -I "$H/sc_t014_sprites.py" "$ROOT/tmp/sc/work" "$AQ" --verificar        # E0FC original vs Python (64 casos)
python3 -I "$H/sc_t014_json.py" "$C" "$S" "$AQ"
python3 -I "$H/sc_t014_cartas.py" "$AQ"
python3 -I "$H/sc_t014_eventos.py" "$S"                                         # eventos 4-6, objetivos/bonus de las 12 misiones, D332, ganchos M7/M11
echo "verificar_t014 OK"
