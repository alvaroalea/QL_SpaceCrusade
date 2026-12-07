#!/usr/bin/env bash
# Regenera TODO el analisis de Space Crusade (128K, Side 1) desde ref/.  Uso: herramientas/build.sh   (desde cualquier sitio)
set -euo pipefail
AQ="$(cd "$(dirname "$0")/.." && pwd)"             # analisis/spacecrusade
ROOT="$(cd "$AQ/../.." && pwd)"
TZX="$ROOT/ref/Space Crusade - Side 1 - 128K (Dro Soft).tzx"
W="$ROOT/tmp/sc/work"
source "$ROOT/tmp/zx/env.sh"
mkdir -p "$W"
python3 "$AQ/herramientas/sc_tzx2z80.py" "$TZX" "$W/carga"                         # snapshot + bancos
python3 "$AQ/herramientas/sc_extract.py" "$TZX" "$W" "$AQ"                         # PNG, JSON, PSG, volcados (~30 s)
python3 "$AQ/herramientas/sc_textos_en.py" "$ROOT/ref/Space Crusade - 128k.tzx" "$W/carga_en" "$AQ/assets/json_en/textos.json"   # textos de la edicion inglesa (campanas/classic_en)
if [ "${COBERTURA:-0}" = 1 ]; then                                                   # cobertura exacta (lenta, ~40 min): variable COBERTURA=1
  python3 "$AQ/herramientas/sc_cobertura.py" "$W/carga/s1.z80" "$AQ/trazas/cobertura.txt" 1,2,3,4,5,6,7,8,9,10,11,12
fi
python3 "$AQ/herramientas/sc_dis.py" "$W/carga" "$AQ/trazas/cobertura.txt" "$AQ/02_codigo" "$AQ/notas"   # .ctl -> .skool -> .asm + verificacion de reensamblado
echo "build OK"
