#!/bin/bash
# Descarga y compila la cadena de herramientas para programar en C el Sinclair QL, una sola vez por proyecto.
# Uso: herramientas/ql/instalar.sh [xtc68|qltools|qxltool|sqlux|mdvtool|vasm|base|todo]
#   base (por defecto) = xtc68 + runtime c68 + qltools + qxltool + sqlux
# Destino: <raiz del proyecto>/tmp/ql/ (borrable). Despues: source tmp/ql/env.sh
# Sin sudo. Necesita: git, gcc, make, meson, ninja, cmake, libsdl2-dev (solo sQLux), libzip-dev (solo mdvtool).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); Q=${QL_TMP:-$R/tmp/ql}; P=$R/herramientas/ql/parches
mkdir -p "$Q"; cd "$Q"; PRE=$Q/inst; mkdir -p "$PRE/bin"
# ---- origenes y revisiones fijadas (reproducible) ----
XTC68_URL=https://github.com/stronnag/xtc68.git;        XTC68_REV=71cef91e6fb78c086afd10469ceecda688dd22b4   # mirror de https://codeberg.org/stronnag/xtc68
C68SUP_URL=https://github.com/xXorAa/c68-support.git;   C68SUP_REV=0c194ce447a49e8cb233ab11967473d30da75b3f   # runtime C68 4.24 (cabeceras INCLUDE_* y LIB_*); alternativa: https://dilwyn.qlforums.co.uk/c/ (424frun1.zip)
QLTOOLS_URL=https://github.com/NormanDunbar/qltools.git; QLTOOLS_REV=59fa55698375e7281275dba387181e38267b3854
QXLTOOL_URL=https://github.com/xXorAa/qxltool.git;      QXLTOOL_REV=3dfa563f399cd93181ebf7e4e6db555fe09e49a8   # ya funciona en x86_64 (el de NormanDunbar corrompia el directorio con >8 ficheros); necesita zlib y ncurses/tinfo
SQLUX_URL=https://github.com/SinclairQL/sQLux.git;     SQLUX_REV=6c5460422700cf67488f5f7f08d3f3d9cbd488d4   # emulador; los parches propios (volcado de pantalla, teclas, perfil, log de QSound) estan en parches/sqlux-*.patch
MDVTOOL_URL=https://github.com/xxoraa/mdvtool.git;      MDVTOOL_REV=b480e262a13bd4a6e66376d3c17b3d3a889d40ab
VASM_URL=http://sun.hasenbraten.de/vasm/release/vasm.tar.gz   # opcional (ensamblador 68000 sintaxis Motorola); la cadena C usa as68
clonar() { # nombre url rev
  [ -d "$1/.git" ] || git clone -q "$2" "$1"; ( cd "$1" && git checkout -q "$3" ); }
parchar() { # directorio nombre -> aplica parches/<nombre>-*.patch (una sola vez)
  for f in "$P"/$2-*.patch; do [ -e "$f" ] || continue
    ( cd "$1" && { git apply --check "$f" 2>/dev/null && git apply "$f" || echo "parche $f ya aplicado o no aplica"; } ); done; }
inst_xtc68() {
  [ -x "$PRE/bin/qcc" ] && [ -f "$PRE/share/qdos/lib/libc.a" ] && return 0
  clonar xtc68 $XTC68_URL $XTC68_REV; parchar xtc68 xtc68
  # gcc moderno falla con -Werror en las fuentes antiguas
  ( cd xtc68 && sed -i "s/'-Werror', *//g" src/*/meson.build 2>/dev/null || true
    meson setup build --prefix="$PRE" --strip >meson.log 2>&1 && ninja -C build install >ninja.log 2>&1 )
  clonar c68-support $C68SUP_URL $C68SUP_REV
  ( cd c68-support && bash ../xtc68/sdk-install.sh "$PRE" >../sdk-install.log 2>&1 )
  echo 'int main(void){return 0;}' > hw.c && "$PRE/bin/qcc" -o hw hw.c 2>&1 | tail -1 && [ -f hw ] && rm -f hw hw.c || { echo "FALLO: qcc no produce ejecutable (qcc devuelve 0 aunque falle)"; return 1; }
}
inst_qltools() {
  [ -x "$PRE/bin/qltools" ] && return 0
  clonar qltools $QLTOOLS_URL $QLTOOLS_REV; parchar qltools qltools
  ( cd qltools/Unix && make >../../qltools.log 2>&1 ); cp qltools/Unix/qltools "$PRE/bin/" 2>/dev/null || cp qltools/qltools "$PRE/bin/"
}
inst_qxltool() {
  [ -x "$PRE/bin/qxltool" ] && return 0
  clonar qxltool $QXLTOOL_URL $QXLTOOL_REV; parchar qxltool qxltool
  ( cd qxltool && make >../qxltool.log 2>&1 ) && cp qxltool/Unix/qxltool "$PRE/bin/"
}
inst_sqlux() {
  [ -x "$PRE/bin/sqlux" ] && return 0
  # QL_SQLUX_SRC=<ruta> (p.ej. ~/src/sQLux): usa esa copia, en su rama "profile" (la fuente de verdad del perfilado), y NO aplica parches
  if [ -n "$QL_SQLUX_SRC" ]; then [ -d sQLux/.git ] || git clone -q -b profile "$QL_SQLUX_SRC" sQLux; PARCHEAR=0
  else [ -d sQLux/.git ] || git clone -q $SQLUX_URL sQLux; PARCHEAR=1; fi
  ( cd sQLux && { [ "$PARCHEAR" = 1 ] && git checkout -q $SQLUX_REV; git submodule update --init >/dev/null 2>&1; [ "$PARCHEAR" = 1 ] && parchar . sqlux; true; }
    mkdir -p build && cd build && cmake -DSUPPORT_SHADERS=OFF .. >../cmake.log 2>&1 && make -j"$(nproc)" >../make.log 2>&1 )
  cp sQLux/build/sqlux "$PRE/bin/"; mkdir -p "$PRE/share/sqlux"; cp -r sQLux/build/roms "$PRE/share/sqlux/" 2>/dev/null || cp -r sQLux/roms "$PRE/share/sqlux/" 2>/dev/null || true
  mkdir -p "$PRE/share/sqlux/roms"; cp "$R"/herramientas/ql/recursos/* "$PRE/share/sqlux/roms/"   # ROMs propias del proyecto (Hermes2_20_rom: IPC 8049)
}
inst_mdvtool() {
  [ -x "$PRE/bin/mdvtool" ] && return 0
  clonar mdvtool $MDVTOOL_URL $MDVTOOL_REV; parchar mdvtool mdvtool
  ( cd mdvtool && make >../mdvtool.log 2>&1 ); cp mdvtool/mdvtool "$PRE/bin/"
}
inst_vasm() {
  [ -x "$PRE/bin/vasmm68k_mot" ] && return 0
  curl -sL -A "Mozilla/5.0" -o vasm.tar.gz "$VASM_URL" && tar xzf vasm.tar.gz && ( cd vasm && make CPU=m68k SYNTAX=mot >../vasm.log 2>&1 ) && cp vasm/vasmm68k_mot vasm/vobjdump "$PRE/bin/"
}
case "${1:-base}" in
  xtc68) inst_xtc68;; qltools) inst_qltools;; qxltool) inst_qxltool;; sqlux) inst_sqlux;; mdvtool) inst_mdvtool;; vasm) inst_vasm;;
  base) inst_xtc68; inst_qltools; inst_qxltool; inst_sqlux;; todo) inst_xtc68; inst_qltools; inst_qxltool; inst_sqlux; inst_mdvtool; inst_vasm;;
esac
cat > "$Q/env.sh" <<EOF
export PATH="$PRE/bin:\$PATH"
export QLINC="$PRE/share/qdos/include" QLLIB="$PRE/share/qdos/lib"
export SQLUX_ROMS="$PRE/share/sqlux/roms"
EOF
echo "ok. Siguiente: source $Q/env.sh"
