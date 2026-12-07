#!/bin/bash
# Descarga y compila las herramientas externas del analizador de Spectrum, una sola vez por proyecto.
# Uso: herramientas/zx/instalar.sh [skoolkit|zesarux|fuse|todo]   (por defecto: skoolkit y zesarux)
# Destino: <raiz del proyecto>/tmp/zx/  (se puede borrar: se vuelve a crear). Fuse/libspectrum se prefieren del sistema (apt).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); Z=${ZX_TMP:-$R/tmp/zx}; P=$R/herramientas/zx/parches
mkdir -p "$Z"; cd "$Z"
# --- versiones y URLs (fijadas para que sea reproducible) ---
SKOOLKIT_VER=10.1                                         # https://skoolkit.ca/  (PyPI: skoolkit)
ZESARUX_URL=https://github.com/chernandezba/zesarux.git   # https://github.com/chernandezba/zesarux
ZESARUX_REV=aa933d572d61acc462d1d6e7816f3ab386e0639d
FUSE_URL=https://sourceforge.net/projects/fuse-emulator/files/   # https://fuse-emulator.sourceforge.net/  (fuse, libspectrum, fuse-utils)
aplicar_parches() {  # $1 = nombre; aplica parches/<nombre>-*.patch en el directorio actual
  for f in "$P"/$1-*.patch; do [ -e "$f" ] || continue; patch -p1 -N < "$f"; done; }
instalar_skoolkit() {
  [ -x venv/bin/sna2skool.py ] && return 0
  python3 -m venv venv && venv/bin/pip install "skoolkit==$SKOOLKIT_VER"
}
instalar_zesarux() {
  [ -x zesarux/src/zesarux ] && return 0
  [ -d zesarux ] || git clone "$ZESARUX_URL" zesarux
  ( cd zesarux && git checkout -q "$ZESARUX_REV" && aplicar_parches zesarux \
    && cd src && ./configure >configure.log 2>&1 && make -j"$(nproc)" >make.log 2>&1 )
}
instalar_fuse() {
  which fuse tzxlist >/dev/null 2>&1 && return 0
  echo "Fuse/libspectrum no estan en el sistema. Instalalos con apt (fuse-emulator-sdl, fuse-emulator-utils) o descarga de $FUSE_URL (libspectrum, fuse, fuse-utils), compila con ./configure && make y pon los binarios en el PATH." >&2
}
case "${1:-base}" in
  skoolkit) instalar_skoolkit;; zesarux) instalar_zesarux;; fuse) instalar_fuse;;
  base) instalar_skoolkit; instalar_zesarux; instalar_fuse;; todo) instalar_skoolkit; instalar_zesarux; instalar_fuse;;
esac
cat > "$Z/env.sh" <<EOF
export PATH="$Z/venv/bin:$Z/zesarux/src:\$PATH"
export ZESARUX="$Z/zesarux/src/zesarux"
EOF
echo "ok. Siguiente: source $Z/env.sh"
