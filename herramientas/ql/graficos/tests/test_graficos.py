"""Prueba de extremo a extremo de qlgfx en un directorio temporal:  python3 -I herramientas/ql/graficos/tests/test_graficos.py"""
import json, os, subprocess, sys, tempfile
from pathlib import Path
AQUI = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(AQUI))
from PIL import Image
import numpy as np
import qlgfx, xcfwrite
from qlassets import core as qc

def run(*a):
    r = subprocess.run([sys.executable, "-I", str(AQUI / "qlgfx.py")] + list(a), capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
    return r.stdout

def main():
    t = Path(tempfile.mkdtemp(prefix="qlgfx_"))
    ana = t / "analisis" / "j" / "assets" / "graficos"; ana.mkdir(parents=True)
    # sprite Spectrum 16x16: azul, rojo, blanco y fondo transparente
    im = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    for x in range(16):
        for y in range(16):
            if x < 4: im.putpixel((x, y), (0, 0, 215, 255))
            elif x < 8: im.putpixel((x, y), (215, 0, 0, 255))
            elif x < 12: im.putpixel((x, y), (215, 215, 215, 255))
    im.save(ana / "spr.png")
    Image.new("RGBA", (256, 192), (0, 215, 0, 255)).save(ana / "pantalla.png")
    root = t / "assets"
    run("init", "--root", str(root))
    run("importar-zx", str(t / "analisis" / "j"), "--root", str(root))
    cfg = json.loads((root / "assets.json").read_text())
    cfg["assets"] = {"spr.png": {"perfil": "pixelart", "escala_x": 1}}
    cfg["paquetes"] = {"todo": {"modo": "ql8", "incluye": ["*"], "salida": "build/todo.bin"}}
    (root / "assets.json").write_text(json.dumps(cfg))
    run("construir", "--root", str(root))
    # aspecto: 256x192 -> 256x256 (QL8) y 512x256 (QL4)
    assert Image.open(root / "QL-PNG/QL8/pantalla.png").size == (256, 256)
    assert Image.open(root / "QL-PNG/QL4/pantalla.png").size == (512, 256)
    # pixelart sin tramado: colores puros (azul y rojo del Spectrum -> azul y rojo QL)
    q = Image.open(root / "QL-PNG/QL8/spr.png").convert("RGBA")
    assert q.size[0] == 16 and q.getpixel((1, 1))[:3] == (0, 0, 255) and q.getpixel((5, 1))[:3] == (255, 0, 0) and q.getpixel((9, 1))[:3] == (255, 255, 255)
    assert q.getpixel((14, 1))[3] == 0, "fondo transparente"
    # variantes y capas
    assert (root / "QL-PNG/variantes/QL8/ATK=8/spr.png").exists()
    ora = root / "GIMP/QL8/spr.ora"
    assert ora.exists() and (root / "GIMP/QL8/spr.xcf").exists()
    # retoque en GIMP simulado: se pinta la capa QL-Manual en el .ora y se exporta
    caps = []
    import zipfile, re
    capa = xcfwrite.leer_capa_ora(ora, "QL-Manual"); capa.putpixel((0, 0), (0, 255, 0, 255))
    w, h = capa.size
    caps = [{"nombre": "QL-Manual", "imagen": capa}]
    xcfwrite.escribir_ora(str(ora), w, h, caps)
    run("manual-desde-ora", "--root", str(root))
    assert (root / "QL-Manual/QL8/spr.png").exists()
    run("codificar", "--root", str(root)); run("paquetes", "--root", str(root))
    man = json.loads((root / "QL/manifest.json").read_text())
    assert any(x["asset"] == "spr.png" and x["mode"] == "ql8" and x["source_kind"] == "manual" for x in man["assets"])
    data = (root / "QL/QL8/spr.ql").read_bytes()
    dec, hd = qc.decode_ql_asset(data)
    assert dec.getpixel((0, 0))[:3] == (0, 255, 0)
    b = (root / "build/todo.bin").read_bytes()
    assert b[:4] == b"QLBD" and (root / "build/todo.h").exists()
    # Makefile generado: make y make otra vez no rehace nada
    run("makefile", "--root", str(root))
    r = subprocess.run(["make", "-C", str(root), "paquetes"], capture_output=True, text=True); assert r.returncode == 0, r.stderr
    r = subprocess.run(["make", "-q", "-C", str(root), "paquetes"], capture_output=True, text=True); assert r.returncode == 0, "make rehace trabajo ya hecho: " + r.stdout
    # iso: el caso de X-COM (32x16 -> 24x18)
    out = run("iso", "--celda", "32", "40", "--rombo", "32", "16", "--escala", "0.75", "1.125")
    assert "24.00x45.00" in out and "24x18" not in out and "rombo 32x16 -> 24.00x18.00" in out, out
    print("test_graficos OK (%s)" % t)

main()
