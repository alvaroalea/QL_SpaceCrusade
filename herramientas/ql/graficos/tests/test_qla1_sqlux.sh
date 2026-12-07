#!/bin/bash
# Compila plantillas/qla1.c con qcc y lo ejecuta en sQLux (SPEED=1.0, IPC_ROM=Hermes2_20_rom, Minerva 1.98): blit con mascara en Mode 4 y 8,
# volcado de pantalla y comparacion con la codificacion de Python. Necesita herramientas/ql/instalar.sh (xtc68, qxltool, sqlux), qlgfx (Pillow, numpy)
# (la ROM Hermes2_20_rom sale de herramientas/ql/recursos/). Uso: herramientas/ql/graficos/tests/test_qla1_sqlux.sh
set -e
R=$(cd "$(dirname "$0")/../../../.." && pwd); cd "$R"; . tmp/ql/env.sh
G=herramientas/ql/graficos; WR=tmp/ql/t_qla1; W=$R/$WR;   # qcc/qcpp necesitan rutas relativas para sus temporales
 rm -rf "$W"; mkdir -p "$W"
[ -f "$SQLUX_ROMS/Hermes2_20_rom" ] || cp herramientas/ql/recursos/Hermes2_20_rom "$SQLUX_ROMS/"
python3 -I - "$W" <<'PY'
import sys, random, struct
sys.path.insert(0, 'herramientas/ql/graficos')
from PIL import Image
from qlassets import core as qc
W = sys.argv[1]; random.seed(3)
for modo, x, y, k in (('ql8', 12, 5, 8), ('ql4', 16, 9, 4)):
    w, h = 19, 11
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); pal = qc.palette_for_mode(modo)
    for i in range(w):
        for j in range(h):
            if random.random() < .7: im.putpixel((i, j), pal[random.randrange(len(pal))] + (255,))
    d = qc.encode_ql_asset(im, modo)
    bd = b'QLBD' + struct.pack('>HH', 2, 1) + struct.pack('>HHII', 0, 0, 32, 3) + struct.pack('>HHII', 7, 0, 35, len(d)) + b'xyz' + d
    can = Image.new('RGBA', (256 if modo == 'ql8' else 512, 256), (0, 0, 0, 255)); can.alpha_composite(im, (x, y))
    open(W + '/exp%d.bin' % k, 'wb').write(qc.encode_ql_asset(can, modo)[32:32 + 32768])
    open(W + '/t%d.h' % k, 'w').write('static const unsigned char BD[] = {%s};\n#define BDLEN %d\n#define PX %d\n#define PY %d\n' % (','.join(map(str, bd)), len(bd), x, y))
PY
cat > "$W/t.c" <<'EOT'
#include <stdlib.h>
#include <string.h>
#include "qla1.h"
#ifdef CASE8
#include "t8.h"
#else
#include "t4.h"
#endif
int main()
{
    long l;
    const qla_u8 *p;
    QlaImg im;
    qla_u8 *buf = (qla_u8 *)malloc(32768);
    if (!buf) return 1;
    memset(buf, 0, 32768);
    l = qla_bundle_find(BD, (long)BDLEN, 7, &p);
    if (!l || qla_parse(p, l, &im) || qla_blit(&im, buf, PX, PY)) return 2;
    memcpy((void *)0x20000L, buf, 32768);
    for (;;) ;
}
EOT
export SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=offscreen
for c in 4 8; do
  qcc -O $([ $c = 8 ] && echo -DCASE8) -I herramientas/ql/plantillas -I $WR -o $WR/t$c.exe $WR/t.c herramientas/ql/plantillas/qla1.c
  [ -s "$W/t$c.exe" ] || { echo "qcc no genero t$c.exe"; exit 1; }
  printf 'EXEC win1_t%s\n' $c > "$W/boot$c"
  ( echo "wr $W/boot$c boot"; echo "wr $W/t$c.exe t$c"; echo quit ) | qxltool -w "$W/t$c.win" 2 QLA1T >/dev/null
  printf 'SYSROM = Minerva_1.98a1.bin\nROMDIR = %s\nRAMTOP = 768\nSPEED = 1.0\nIPC_ROM = Hermes2_20_rom\nSOUND = 0\nDEVICE = WIN1,%s/t%s.win,qdos-native\nBOOT_DEVICE = win1\nSKIP_BOOT = 1\nCPU_HOG = 1\n' "$SQLUX_ROMS" "$W" $c > "$W/t$c.ini"
  SQLUX_DUMP=$W/dump$c.bin sqlux -f "$W/t$c.ini" -w 1x > "$W/log$c.txt" 2>&1 & P=$!
  sleep ${BOOT_WAIT:-25}; kill -USR1 $P; sleep 2; kill $P 2>/dev/null; wait $P 2>/dev/null || true
done
python3 -I - "$W" <<'PY'
import sys
W = sys.argv[1]; ok = True
for k in (4, 8):
    d = open('%s/dump%d.bin' % (W, k), 'rb').read(); e = open('%s/exp%d.bin' % (W, k), 'rb').read()
    # el cursor de la consola de QDOS (filas 206-215, byte 1) no es del sprite
    dif = [i for i in range(32768) if d[i] != e[i] and not (206 <= i // 128 <= 215 and i % 128 == 1)]
    print('Mode %d: %s (%d bytes distintos fuera del cursor)' % (k, 'OK' if not dif else 'FALLA', len(dif))); ok &= not dif
sys.exit(0 if ok else 1)
PY
