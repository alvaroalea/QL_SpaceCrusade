#!/bin/bash
# mkimg.sh IMG ETIQUETA DIRECTORIO fichero...   crea una imagen de disco de 720 KB (qltools) con los ficheros de DIRECTORIO (-W: los ejecutables conservan su dataspace).
# Requiere: source tmp/ql/env.sh. Sobrescribe IMG (la vacia primero con truncate).
set -eu
IMG=$1; LABEL=$2; DIR=$3; shift 3
command -v qltools >/dev/null || { echo "haz: source tmp/ql/env.sh"; exit 2; }
IMG=$(cd "$(dirname "$IMG")" && pwd)/$(basename "$IMG")
: > "$IMG"
truncate -s 737280 "$IMG"
qltools "$IMG" -fdd "$LABEL" >/dev/null
for f in "$@"; do ( cd "$DIR" && qltools "$IMG" -W "$f" >/dev/null ); done
qltools "$IMG" -d 2>&1 | head -30
