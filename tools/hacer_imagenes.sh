#!/bin/bash
# hacer_imagenes.sh - crea en build/final/ la imagen de disco (720 KB) spacecrusade.img y la de disco duro (QXL.WIN) spacecrusade.win, UNICAS para los
# dos idiomas: llevan los ficheros comunes y los de espanol (game_s_bin, spacecrusade_s_cam, _s_sc1..scC) e ingles (game_e_bin, spacecrusade_e_...).
# El idioma y el raton se eligen al arrancar el juego (menus de app_main.c), asi que el boot es unico y no fija L$ ni M$.
# Si los ficheros no caben en un disco de 720 KB, el disco se parte en spacecrusade_1.img, spacecrusade_2.img... (el .win, de 2 MB, siempre es uno).
# Uso: make dist (o: source tmp/ql/env.sh; tools/hacer_imagenes.sh)
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
command -v qltools >/dev/null && command -v qxltool >/dev/null || { echo "haz: source tmp/ql/env.sh"; exit 2; }
F=build/final
for f in spacecrusade sonido_bin musica_bin; do [ -s $F/$f ] || { echo "falta $F/$f (make app)"; exit 2; }; done
cp tools/LEEME.txt $F/LEEME.txt
COMUN="spacecrusade boot sonido_bin musica_bin tiles_bin unidades2d_bin fuente_bin ui_bin comp_bin bitmaps_bin iso_bin"
IDIOMAS=""
for L in s e; do
  [ -s $F/game_${L}_bin ] || { echo "falta $F/game_${L}_bin (make campana)"; exit 2; }
  [ -s $F/spacecrusade_${L}_cam ] || { echo "falta $F/spacecrusade_${L}_cam (make campana)"; exit 2; }
  IDIOMAS="$IDIOMAS game_${L}_bin spacecrusade_${L}_cam $(for n in 1 2 3 4 5 6 7 8 9 A B C; do printf 'spacecrusade_%s_sc%s ' $L $n; done)"
done
cp tools/boot.bas $F/boot
FILES="$COMUN $IDIOMAS"
for f in $FILES; do [ -s $F/$f ] || { echo "falta $F/$f"; exit 2; }; done

# espacio en un disco de 720 KB: los ficheros ocupan grupos de 3 sectores (1536 B) mas su cabecera; ~10 grupos de mapa y directorio
CAP=$((470 * 1536))
uso() { local t=0 f s; for f in "$@"; do s=$(stat -c %s $F/$f); t=$((t + (s + 64 + 1535) / 1536 * 1536)); done; echo $t; }
rm -f $F/spacecrusade.img $F/spacecrusade.win $F/spacecrusade_[0-9].img $F/spacecrusade_[se].img $F/spacecrusade_[se].win
if [ "$(uso $FILES)" -le $CAP ]; then
  tests/mkimg.sh $F/spacecrusade.img SPACECRUSADE $F $FILES
else
  # no cabe: disco 1 = programa, datos comunes y espanol; los siguientes, lo que quede (cada fichero entero en un solo disco)
  n=1; cur=""; for f in $FILES; do
    if [ -n "$cur" ] && [ "$(uso $cur $f)" -gt $CAP ]; then tests/mkimg.sh $F/spacecrusade_$n.img SPACECRUSADE$n $F $cur; n=$((n + 1)); cur=""; fi
    cur="$cur $f"
  done
  tests/mkimg.sh $F/spacecrusade_$n.img SPACECRUSADE$n $F $cur
  echo "AVISO: no cabe en un disco de 720 KB: $n discos (spacecrusade_1.img ...); el juego lee todo de la unidad D\$"
fi
{ for f in $FILES; do echo "wr $F/$f $f"; done; echo ls; echo quit; } | qxltool -w $F/spacecrusade.win 2 SPACECRUSADE
ls -l $F/spacecrusade*.img $F/spacecrusade.win
rm -f $F/boot       # lo regenera cada ejecucion
