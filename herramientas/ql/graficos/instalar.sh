#!/bin/bash
# Prepara las dependencias de qlgfx (Pillow y numpy) en un venv de tmp/ql/venv-gfx. Una vez por proyecto.
# Uso: herramientas/ql/graficos/instalar.sh   y despues: source tmp/ql/env-gfx.sh
# GIMP (opcional, para abrir los .xcf/.ora) es el del sistema; no se instala nada global.
set -e
R=$(cd "$(dirname "$0")/../../.." && pwd); Q=${QL_TMP:-$R/tmp/ql}; V=$Q/venv-gfx
mkdir -p "$Q"
if [ ! -x "$V/bin/python" ]; then
  python3 -m venv "$V"
  "$V/bin/python" -m pip install -q "Pillow==11.1.0" "numpy>=1.24"
fi
cat > "$Q/env-gfx.sh" <<EOT
export QLGFX_PY="$V/bin/python -I"
export QLGFX="$R/herramientas/ql/graficos/qlgfx.py"
alias qlgfx='\$QLGFX_PY \$QLGFX'
EOT
command -v gimp >/dev/null && echo "GIMP: $(command -v gimp)" || echo "GIMP no encontrado (opcional): los .ora se pueden abrir con Krita, MyPaint..."
echo "ok. Siguiente: source $Q/env-gfx.sh   (o usa python3 -I si Pillow y numpy ya están en el sistema)"
