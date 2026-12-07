#!/usr/bin/env bash
# Verifica: (1) regenera assets en un directorio temporal y compara byte a byte con los guardados; (2) reensamblado del desensamblado a bytes
# identicos; (3) validacion del descompresor y de los dados contra el codigo original; (4) captura de pantalla comparada.
set -euo pipefail
AQ="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="$(cd "$AQ/../.." && pwd)"
TZX="$ROOT/ref/Space Crusade - Side 1 - 128K (Dro Soft).tzx"
source "$ROOT/tmp/zx/env.sh"
T="$ROOT/tmp/sc/verif"; mkdir -p "$T"
echo "== 1. regenerar assets"
python3 "$AQ/herramientas/sc_extract.py" "$TZX" "$T/work" "$T/out" >/dev/null
diff -rq --exclude=ESQUEMA.md "$AQ/assets" "$T/out/assets" && echo "assets IDENTICOS (regeneracion determinista)"
echo "== 2. reensamblado del desensamblado (skool2bin == bytes originales)"
python3 "$AQ/herramientas/sc_dis.py" "$T/work/carga" "$AQ/trazas/cobertura.txt" "$T/dis" "$AQ/notas"
grep -q DIFIERE "$T/dis/verificacion_reensamblado.txt" && { echo "FALLA reensamblado"; exit 1; } || echo "reensamblado IDENTICO"
echo "== 3. oraculo: descompresor y dados"
python3 "$AQ/herramientas/sc_verifica_oraculo.py" "$T/work/carga"
echo "== 4. pantalla compuesta: titulo (render propio) frente a captura sna2img de SkoolKit"
python3 - <<PY
import sys; sys.path.insert(0,"$AQ/herramientas")
from sc_sim import Sys; from sc_png import png_read
s=Sys("$T/work/carga/s1.z80"); s.frames(150); s.png("$T/skoolkit_titulo.png")
w,h,a=png_read("$T/skoolkit_titulo.png"); w2,h2,b=png_read("$AQ/assets/graficos/pantallas/titulo.png")
assert (w,h)==(w2,h2)==(256,192), (w,h,w2,h2)
mapa={}; dif=0                       # SkoolKit usa otra paleta (0xC5): se exige correspondencia 1:1 de colores
for i in range(0,len(a),4):
    k=tuple(a[i:i+3]); v=tuple(b[i:i+3])
    if mapa.setdefault(k,v)!=v: dif+=1
print("pixeles incoherentes titulo.png vs sna2img:",dif,"de",w*h,"; colores distintos:",len(mapa))
sys.exit(0 if dif==0 else 1)
PY
echo "VERIFICACION OK"
