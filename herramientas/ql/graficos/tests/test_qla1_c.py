"""El lector C (plantillas/qla1.c) dibuja igual que la codificacion de Python, con mascara, en Mode 4 y 8.
   python3 -I herramientas/ql/graficos/tests/test_qla1_c.py   (necesita gcc)"""
import random, struct, subprocess, sys, tempfile
from pathlib import Path
AQUI = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(AQUI))
from PIL import Image
from qlassets import core as qc
PL = AQUI.parent / "plantillas"
C = r'''#include <stdio.h>
#include <stdlib.h>
#include "qla1.h"
static qla_u8 *rd(const char *f, long *n)
{
    FILE *q = fopen(f, "rb");
    qla_u8 *b;
    fseek(q, 0, SEEK_END); *n = ftell(q); fseek(q, 0, SEEK_SET);
    b = malloc(*n);
    if (fread(b, 1, *n, q) != (size_t)*n) exit(2);
    fclose(q);
    return b;
}
int main(int c, char **v)
{
    long nb, l;
    qla_u8 *bd;
    const qla_u8 *p;
    QlaImg im;
    static qla_u8 scr[32768];
    FILE *o;
    if (c < 7) return 3;
    bd = rd(v[2], &nb);
    l = qla_bundle_find(bd, nb, atoi(v[5]), &p);
    if (!l || qla_parse(p, l, &im) || qla_blit(&im, scr, atoi(v[3]), atoi(v[4]))) return 1;
    o = fopen(v[6], "wb"); fwrite(scr, 1, 32768, o); fclose(o);
    return 0;
}
'''
t = Path(tempfile.mkdtemp(prefix="qla1_"))
(t / "t.c").write_text(C)
subprocess.check_call(["gcc", "-std=c89", "-pedantic", "-Wall", "-Wextra", "-Werror", "-I", str(PL), "-o", str(t / "t"), str(t / "t.c"), str(PL / "qla1.c")])
random.seed(3)
for modo, x, y in (("ql8", 12, 5), ("ql4", 16, 9), ("ql8", 0, 250)):
    w, h = 19, 11
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    pal = qc.palette_for_mode(modo)
    for i in range(w):
        for j in range(h):
            if random.random() < .7: im.putpixel((i, j), pal[random.randrange(len(pal))] + (255,))
    data = qc.encode_ql_asset(im, modo)
    (t / "a.ql").write_bytes(data)
    (t / "b.bin").write_bytes(b"QLBD" + struct.pack(">HH", 2, 1) + struct.pack(">HHII", 0, 0, 32, 3) + struct.pack(">HHII", 7, 0, 35, len(data)) + b"xyz" + data)
    subprocess.check_call([str(t / "t"), str(t / "a.ql"), str(t / "b.bin"), str(x), str(y), "7", str(t / "s.bin")])
    can = Image.new("RGBA", (256 if modo == "ql8" else 512, 256), (0, 0, 0, 255)); can.alpha_composite(im, (x, y))
    assert qc.encode_ql_asset(can, modo)[32:32 + 32768] == (t / "s.bin").read_bytes(), (modo, x, y)
print("test_qla1_c OK")
