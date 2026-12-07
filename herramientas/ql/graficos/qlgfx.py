#!/usr/bin/env python3
"""qlgfx: PNG (p. ej. los de zx-analizador) -> gráficos del Sinclair QL (Mode 4 y Mode 8).

Carpetas del proyecto de assets (ROOT, normalmente `assets/`):
  Original/            PNG RGBA de partida (no se modifican)
  QL-PNG/QL4|QL8/      conversión AUTOMÁTICA (solo colores QL), regenerable
  QL-PNG/variantes/QL8/<tramado>/   la misma imagen con cada tramado, para elegir o retocar
  QL-Manual/QL4|QL8/   retoques a mano: MANDAN sobre QL-PNG y nunca se escriben desde aquí
  GIMP/QL4|QL8/        .xcf y .ora con capas: original, variantes, QL-Auto y QL-Manual (la que se edita)
  QL/QL4|QL8/*.ql      binarios QLA1 (cabecera + pantalla + máscara) y manifest.json
  build/               paquetes (.bin + .h + .json) y Makefile generados

Uso: python3 -I qlgfx.py <orden> [--root ROOT] ...    (orden --help para cada una)
  init  importar-zx  convertir  variantes  gimp  manual-desde-ora  codificar  paquetes  makefile  construir  informe  decodificar  iso
"""
import argparse
import fnmatch
import hashlib
import json
import math
import os
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np                                    # noqa: E402
from PIL import Image                                 # noqa: E402
from qlassets import core as qc                       # noqa: E402
import lab_rooms as lab                               # noqa: E402  (de QL_SCUMM: tramados en CIELAB y escritor XCF)
import xcfwrite                                       # noqa: E402  (solo ORA)

MODOS = ("ql4", "ql8")
# Relación alto/ancho del PÍXEL del QL en una pantalla 4:3: Mode 8 = 256 px (más ancho que alto), Mode 4 = 512 px
PAR_DESTINO = {"ql4": 1.5, "ql8": 0.75}
MULT_ANCHO = {"ql4": 8, "ql8": 4}                     # un grupo = 1 palabra de pantalla
TRAMADOS_DEF = ["NONE", "ORD=4", "ORD=8", "ATK=8", "ATK=50", "ATK", "FLOYD=50", "FLOYD"]   # sintaxis de lab_rooms (cada una es una capa en GIMP)

CONFIG_BASE = {
    "version": 1,
    "paths": {"original": "Original", "ql_png": "QL-PNG", "ql_manual": "QL-Manual", "ql": "QL"},
    "origen": {"par": 1.0, "nota": "alto/ancho del píxel del original en pantalla 4:3: Spectrum 256x192 = 1.0; VGA 320x200 = 1.2; EGA 320x200 = 1.2"},
    "defaults": {
        "ql4": {"escala_x": 2, "resample": "lanczos", "dither": "ATK=8", "sigma": 0.6, "alpha_threshold": 128, "multiplo_ancho": True},
        "ql8": {"escala_x": 1, "resample": "lanczos", "dither": "ATK=8", "sigma": 0.6, "alpha_threshold": 128, "multiplo_ancho": True},
    },
    "variantes": TRAMADOS_DEF,
    "perfiles": {
        "pixelart": {"resample": "nearest", "dither": "NONE", "sigma": 0},
        "iso": {"par_origen": 1.2, "escala": [0.75, 1.125], "multiplo_ancho": True, "resample": "box", "dither": "ATK=8", "sigma": 0},
    },
    "assets": {},
    "paquetes": {},
}


# ------------------------------------------------------------------ configuración ----
def cargar(root, ruta=None):
    p = Path(ruta) if ruta else Path(root) / "assets.json"
    cfg = json.loads(json.dumps(CONFIG_BASE))
    if p.exists():
        cfg = qc.deep_merge(cfg, json.loads(p.read_text(encoding="utf-8")))
    cfg["_dir"] = {k: Path(root) / v for k, v in cfg["paths"].items()}
    return cfg


def pngs(carpeta):
    if not carpeta.exists():
        return []
    return sorted(p.relative_to(carpeta) for p in carpeta.rglob("*.png") if not p.name.startswith("."))


def opciones(cfg, rel, modo):
    """defaults[modo] <- perfil <- assets (patrones glob, de más general a más específico) <- assets[modo]."""
    o = dict(cfg["defaults"][modo])
    claves = sorted((k for k in cfg["assets"] if fnmatch.fnmatch(rel.as_posix(), k) or k == rel.as_posix()), key=len)
    for k in claves:
        a = cfg["assets"][k]
        if "perfil" in a:
            o = qc.deep_merge(o, cfg["perfiles"][a["perfil"]])
        o = qc.deep_merge(o, {x: y for x, y in a.items() if x not in MODOS})
        o = qc.deep_merge(o, a.get(modo, {}))
    return o


def tam_destino(tam, modo, o, par_origen):
    """Tamaño final respetando la relación de aspecto del píxel. Devuelve (ancho, alto, (sx, sy))."""
    if "target_size" in o:
        return int(o["target_size"][0]), int(o["target_size"][1]), None
    if "escala" in o:
        sx, sy = float(o["escala"][0]), float(o["escala"][1])
    else:
        sx = float(o.get("escala_x", 1))
        p = float(o.get("par_origen", par_origen))
        sy = sx * p / PAR_DESTINO[modo]                     # imagen igual de proporcionada en pantalla
    w, h = max(1, round(tam[0] * sx)), max(1, round(tam[1] * sy))
    if o.get("multiplo_ancho", True):
        m = MULT_ANCHO[modo]
        w = ((w + m - 1) // m) * m
    return w, h, (sx, sy)


ALIAS = {"none": "NONE", "atkinson": "ATK", "floyd-steinberg": "FLOYD", "floyd": "FLOYD", "ordered2": "ORD=2",
         "ordered4": "ORD=4", "ordered8": "ORD=8", "bayer4": "ORD=4", "bayer8": "ORD=8"}


def metodo(txt):
    """'atkinson' (nombre antiguo) o sintaxis de lab_rooms ('ATK=50', 'ORD=3x2:50', 'FLOYD') -> lista de metodos."""
    return lab.parse_methods(ALIAS.get(str(txt).lower(), str(txt)))


def convertir_img(im, modo, o, par_origen, dither=None):
    """Original RGBA -> imagen solo con colores QL, escalada respetando el aspecto. Motor: lab_rooms (CIELAB, desenfoque
    con alfa premultiplicado, tramados NONE/ORD/ATK/FLOYD)."""
    im = im.convert("RGBA")
    g = o.get("grid")
    cols, rows, sep = (int(g["columns"]), int(g["rows"]), int(g.get("separator", 1))) if g else (1, 1, 0)
    celda = ((im.width - sep * (cols - 1)) // cols, (im.height - sep * (rows - 1)) // rows)
    w, h, _ = tam_destino(celda, modo, o, par_origen)
    return lab.convert(im, modo.upper(), metodo(dither or o.get("dither", "ATK=8")), float(o.get("sigma", 0.6)),
                       h / celda[1], w / celda[0], int(o.get("alpha_threshold", 128)),
                       (cols, rows) if g else None, sep, str(o.get("resample", "lanczos")))[0]


def guardar(im, ruta):
    ruta.parent.mkdir(parents=True, exist_ok=True)
    qc.atomic_save_png(im, ruta)


# ------------------------------------------------------------------ órdenes ----
def cmd_init(a):
    root = Path(a.root)
    for d in ("Original", "QL-PNG", "QL-Manual", "QL", "GIMP", "build"):
        (root / d).mkdir(parents=True, exist_ok=True)
    f = root / "assets.json"
    if f.exists() and not a.force:
        print("ya existe %s (usa --force para reemplazarlo)" % f)
        return 0
    cfg = {k: v for k, v in CONFIG_BASE.items()}
    f.write_text(json.dumps(cfg, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("proyecto de assets en %s" % root)
    return 0


def cmd_importar_zx(a):
    """Copia assets/graficos/*.png de zx-analizador a Original/ y apunta su origen (ruta y sha256)."""
    src = Path(a.analisis) / "assets" / "graficos"
    if not src.is_dir():
        sys.exit("no existe %s" % src)
    dst = Path(a.root) / "Original"
    reg = []
    for p in sorted(src.rglob("*.png")):
        rel = p.relative_to(src)
        d = dst / rel
        d.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, d)
        reg.append({"png": rel.as_posix(), "origen": str(p), "sha256": qc.sha256_file(p), "tam": list(Image.open(p).size)})
    for extra in ("indice.txt",):
        if (src / extra).exists():
            shutil.copyfile(src / extra, dst / extra)
    json_src = Path(a.analisis) / "assets" / "json"
    if json_src.is_dir():
        (dst / "json").mkdir(exist_ok=True)
        for j in sorted(json_src.glob("*.json")):
            shutil.copyfile(j, dst / "json" / j.name)
    (dst / "origen.json").write_text(json.dumps(reg, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print("%d PNG importados a %s (origen.json guarda ruta y hash)" % (len(reg), dst))
    return 0


def _modos(a):
    return list(MODOS) if not a.mode or "both" in a.mode else [qc.normalize_mode(m) for m in a.mode]


def cmd_convertir(a):
    cfg = cargar(a.root, a.config)
    d = cfg["_dir"]
    n = 0
    for modo in _modos(a):
        for rel in pngs(d["original"]):
            o = opciones(cfg, rel, modo)
            im = Image.open(d["original"] / rel).convert("RGBA")
            out = convertir_img(im, modo, o, cfg["origen"]["par"])
            guardar(out, d["ql_png"] / modo.upper() / rel)
            n += 1
            if a.verbose:
                print("%s %s %s -> %s %s" % (modo, rel, im.size, out.size, o.get("dither")))
    print("QL-PNG: %d imágenes" % n)
    return 0


def cmd_variantes(a):
    cfg = cargar(a.root, a.config)
    d = cfg["_dir"]
    n = 0
    for modo in _modos(a):
        for rel in pngs(d["original"]):
            o = opciones(cfg, rel, modo)
            im = Image.open(d["original"] / rel).convert("RGBA")
            for tr in cfg["variantes"]:
                out = convertir_img(im, modo, o, cfg["origen"]["par"], dither=tr)
                guardar(out, d["ql_png"] / "variantes" / modo.upper() / tr / rel)
                n += 1
    print("variantes: %d imágenes" % n)
    return 0


def cmd_gimp(a):
    """GIMP/<MODO>/<rel>.xcf|.ora con capas (abajo→arriba): original, una por tramado (ocultas), QL-Auto, QL-Manual."""
    cfg = cargar(a.root, a.config)
    d = cfg["_dir"]
    n = 0
    for modo in _modos(a):
        for rel in pngs(d["original"]):
            base = Path(a.root) / "GIMP" / modo.upper() / rel.with_suffix("")
            if (base.with_suffix(".xcf").exists() or base.with_suffix(".ora").exists()) and not a.forzar:
                print("se conserva %s (trabajo de GIMP; --forzar para regenerar)" % base)
                continue
            o = opciones(cfg, rel, modo)
            im = Image.open(d["original"] / rel).convert("RGBA")
            auto = convertir_img(im, modo, o, cfg["origen"]["par"])
            w, h = auto.size
            capas = [{"nombre": "original", "imagen": im.convert("RGBa").resize((w, h), Image.LANCZOS).convert("RGBA"), "visible": False}]
            for tr in cfg["variantes"]:
                capas.append({"nombre": "tramado-" + tr.replace("=", ""), "imagen": convertir_img(im, modo, o, cfg["origen"]["par"], dither=tr), "visible": False})
            capas.append({"nombre": "QL-Auto", "imagen": auto, "visible": False})
            man = d["ql_manual"] / modo.upper() / rel
            capas.append({"nombre": "QL-Manual", "imagen": Image.open(man).convert("RGBA") if man.exists() else auto.copy(), "visible": True})
            base.parent.mkdir(parents=True, exist_ok=True)
            lab.write_xcf(str(base) + ".xcf", [(c["nombre"], c["imagen"]) for c in reversed(capas)], hide_others=True)
            xcfwrite.escribir_ora(str(base) + ".ora", w, h, capas)
            n += 1
    print("GIMP: %d imágenes con capas (.xcf y .ora)" % n)
    return 0


def cmd_manual_desde_ora(a):
    """Extrae la capa «QL-Manual» de GIMP/<MODO>/**/*.ora a QL-Manual/<MODO>/** (comprueba la paleta)."""
    cfg = cargar(a.root, a.config)
    n = 0
    for modo in _modos(a):
        raiz = Path(a.root) / "GIMP" / modo.upper()
        for ora in sorted(raiz.rglob("*.ora")) if raiz.exists() else []:
            rel = ora.relative_to(raiz).with_suffix(".png")
            capa = xcfwrite.leer_capa_ora(ora, "QL-Manual")
            if capa is None:
                print("sin capa QL-Manual: %s" % ora)
                continue
            auto = cfg["_dir"]["ql_png"] / modo.upper() / rel
            if auto.exists() and np.array_equal(np.asarray(capa), np.asarray(Image.open(auto).convert("RGBA"))) and not a.todo:
                continue                                    # sin cambios respecto al automático: no es un retoque
            try:
                qc.validate_palette(capa, modo)
            except qc.QLAssetError as e:
                print("AVISO %s: %s (colores fuera de la paleta QL; no se exporta)" % (ora, e))
                continue
            guardar(capa, cfg["_dir"]["ql_manual"] / modo.upper() / rel)
            n += 1
    print("QL-Manual: %d retoques exportados" % n)
    return 0


def cmd_codificar(a):
    r = qc.encode_project(Path(a.root).resolve(), _modos(a), a.config, a.requantize_manual)
    print("QLA1: %d ficheros (%d desde QL-Manual)" % (len(r), sum(x["source_kind"] == "manual" for x in r)))
    return 0


def cmd_paquetes(a):
    """Paquetes con directorio: 'QLBD', u16 n, u16 1, n x (u16 clave, u16 0, u32 desplazamiento, u32 longitud), blobs QLA1."""
    cfg = cargar(a.root, a.config)
    root = Path(a.root)
    for nombre, p in cfg["paquetes"].items():
        modo = qc.normalize_mode(p.get("modo", "ql8"))
        ql = cfg["_dir"]["ql"] / modo.upper()
        sel = sorted(f for f in ql.rglob("*.ql") if any(fnmatch.fnmatch(f.relative_to(ql).with_suffix(".png").as_posix(), g) for g in p["incluye"]))
        if not sel:
            print("paquete %s: sin ficheros (¿falta codificar?)" % nombre)
            continue
        ents, cuerpo = [], bytearray()
        off = 8 + 12 * len(sel)
        for k, f in enumerate(sel):
            b = f.read_bytes()
            ents.append((k, off + len(cuerpo), len(b), f.relative_to(ql).with_suffix("").as_posix()))
            cuerpo += b
        cab = bytearray(b"QLBD" + struct.pack(">HH", len(sel), 1))
        for k, o, ln, _ in ents:
            cab += struct.pack(">HHII", k, 0, o, ln)
        salida = root / p.get("salida", "build/%s.bin" % nombre)
        salida.parent.mkdir(parents=True, exist_ok=True)
        salida.write_bytes(bytes(cab) + bytes(cuerpo))
        macro = "QLA_%s_" % nombre.upper()
        h = ["/* Generado por qlgfx paquetes: no editar. Paquete %s (%s), %d imágenes, %d bytes. */" % (nombre, modo.upper(), len(sel), len(cab) + len(cuerpo)),
             "#ifndef %sH\n#define %sH" % (macro, macro)]
        for k, o, ln, nm in ents:
            ident = "".join(c if c.isalnum() else "_" for c in nm).upper()
            h.append("#define %s%s %d" % (macro, ident, k))
        h.append("#define %sCOUNT %d\n#endif" % (macro, len(sel)))
        (root / p["cabecera"] if "cabecera" in p else salida.with_suffix(".h")).write_text("\n".join(h) + "\n", encoding="utf-8")
        salida.with_suffix(".json").write_text(json.dumps(
            {"paquete": nombre, "modo": modo, "formato": "QLBD1", "bytes": len(cab) + len(cuerpo),
             "imagenes": [{"clave": k, "nombre": nm, "desplazamiento": o, "longitud": ln} for k, o, ln, nm in ents]},
            indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
        print("paquete %s: %s (%d imágenes, %d bytes)" % (nombre, salida, len(sel), len(cab) + len(cuerpo)))
    return 0


MAKEFILE = r"""# Generado por qlgfx makefile (no editar a mano: edita assets.json y regenera). Uso: make [all|ql-png|variantes|gimp|codificar|paquetes|verificar|clean]
PY      ?= python3 -I
QLGFX   ?= {qlgfx}
ROOT    := $(CURDIR)
ORIG    := $(shell find Original -type f \( -name '*.png' -o -name '*.json' \) 2>/dev/null)
MANUAL  := $(shell find QL-Manual -type f -name '*.png' 2>/dev/null)
STAMP   := build/.stamp
BINS    := {bins}

all: paquetes
.PHONY: all ql-png variantes gimp manual codificar paquetes verificar clean
ql-png: $(STAMP)/convertir
variantes: $(STAMP)/variantes
gimp: $(STAMP)/gimp
codificar: $(STAMP)/codificar
paquetes: $(BINS)

$(STAMP)/convertir: assets.json $(ORIG)
	@mkdir -p $(STAMP)
	$(PY) $(QLGFX) convertir --root $(ROOT)
	@touch $@
$(STAMP)/variantes: $(STAMP)/convertir
	$(PY) $(QLGFX) variantes --root $(ROOT)
	@touch $@
# la capa «QL-Manual» de los .ora de GIMP -> QL-Manual/ (los .xcf/.ora existentes no se pisan)
manual:
	$(PY) $(QLGFX) manual-desde-ora --root $(ROOT)
$(STAMP)/gimp: $(STAMP)/variantes
	$(PY) $(QLGFX) gimp --root $(ROOT)
	@touch $@
$(STAMP)/codificar: $(STAMP)/convertir $(MANUAL)
	$(PY) $(QLGFX) codificar --root $(ROOT)
	@touch $@
{reglas}
verificar: $(STAMP)/codificar
	$(PY) $(QLGFX) informe --root $(ROOT)
# no borra Original, QL-Manual ni GIMP (trabajo del usuario)
clean:
	rm -rf build QL QL-PNG
"""


def cmd_makefile(a):
    """Makefile de assets + assets.mk (para incluir desde el Makefile del programa)."""
    cfg = cargar(a.root, a.config)
    root = Path(a.root)
    bins, reglas = [], []
    for nombre, p in cfg["paquetes"].items():
        out = p.get("salida", "build/%s.bin" % nombre)
        bins.append(out)
        reglas.append("%s %s: $(STAMP)/codificar\n\t$(PY) $(QLGFX) paquetes --root $(ROOT)\n" % (out, str(Path(out).with_suffix(".h"))))
    ruta = os.path.relpath(os.path.abspath(__file__), root.resolve())
    (root / "Makefile").write_text(MAKEFILE.format(qlgfx=ruta, bins=" ".join(bins), reglas="\n".join(reglas)), encoding="utf-8")
    d = os.path.basename(str(root.resolve()))
    (root / "assets.mk").write_text(
        "# Generado por qlgfx makefile. En el Makefile del programa: include assets/assets.mk y depende de $(ASSET_BINS).\n"
        "ASSET_DIR ?= %s\nASSET_BINS := %s\n$(ASSET_BINS): assets-build\n.PHONY: assets-build\nassets-build:\n\t$(MAKE) -C $(ASSET_DIR) paquetes\n"
        % (d, " ".join("$(ASSET_DIR)/" + b for b in bins)), encoding="utf-8")
    print("Makefile y assets.mk en %s (%d paquetes)" % (root, len(bins)))
    return 0


def cmd_construir(a):
    for f in (cmd_convertir, cmd_variantes, cmd_gimp, cmd_codificar, cmd_paquetes):
        r = f(a)
        if r:
            return r
    return 0


def cmd_informe(a):
    """Tabla de tamaños (bytes) por asset y modo, desde QL/manifest.json, y avisos de ancho/alineación."""
    cfg = cargar(a.root, a.config)
    mf = cfg["_dir"]["ql"] / "manifest.json"
    if not mf.exists():
        sys.exit("falta %s (codifica antes)" % mf)
    m = json.loads(mf.read_text(encoding="utf-8"))
    tot = {}
    print("%-40s %-4s %9s %6s %7s %s" % ("asset", "modo", "tam", "bytes", "origen", "alineado"))
    for x in m["assets"]:
        tot[x["mode"]] = tot.get(x["mode"], 0) + x["file_bytes"]
        ok = x["width"] % MULT_ANCHO[x["mode"]] == 0
        print("%-40s %-4s %4dx%-4d %6d %7s %s" % (x["asset"], x["mode"], x["width"], x["height"], x["file_bytes"], x["source_kind"], "sí" if ok else "NO"))
    for k, v in sorted(tot.items()):
        print("total %s: %d bytes" % (k, v))
    return 0


def cmd_decodificar(a):
    """Un .ql (QLA1) -> PNG, para comprobar a ojo lo que cargará el QL."""
    im, h = qc.decode_ql_asset(Path(a.entrada).read_bytes())
    guardar(im, Path(a.salida))
    print("QL%d %dx%d -> %s" % (h.mode, h.width, h.height, a.salida))
    return 0


def cmd_iso(a):
    """Plan de escalado isométrico: dado el rombo del original, qué tamaño da y si cuadra a palabras de pantalla."""
    modo = qc.normalize_mode(a.modo)
    w, h = a.celda
    dw, dh = a.rombo
    if a.escala:
        sx, sy = a.escala
    else:
        sx = a.escala_x
        sy = sx * a.par_origen / PAR_DESTINO[modo]
    rw, rh = dw * sx, dh * sy
    cw, ch = w * sx, h * sy
    print("modo %s, píxel destino h/w=%.2f, origen h/w=%.2f" % (modo.upper(), PAR_DESTINO[modo], a.par_origen))
    print("escala x=%.4f y=%.4f; celda %dx%d -> %.2fx%.2f; rombo %dx%d -> %.2fx%.2f" % (sx, sy, w, h, cw, ch, dw, dh, rw, rh))
    avisos = []
    if abs(cw - round(cw)) > 1e-6 or abs(ch - round(ch)) > 1e-6:
        avisos.append("la celda no queda en enteros (se redondea: acumula error entre tiles)")
    if round(cw) % MULT_ANCHO[modo]:
        avisos.append("ancho %d no es múltiplo de %d: el copiado por palabras exige alinear (rellena a %d)" % (round(cw), MULT_ANCHO[modo], MULT_ANCHO[modo]))
    if abs(rw - round(rw)) > 1e-6 or abs(rh - round(rh)) > 1e-6:
        avisos.append("el rombo no cae en enteros: los tiles no encajarán sin huecos ni solapes")
    if round(rw) % 2 or round(rh) % 2:
        avisos.append("rombo con dimensión impar: no hay vértice central de píxel")
    print("AVISOS: " + "; ".join(avisos) if avisos else "sin avisos: encaja")
    print("para fijarlo en assets.json: \"assets\": {\"patron/*\": {\"perfil\": \"iso\", \"escala\": [%g, %g]}}" % (sx, sy))
    return 0


# ------------------------------------------------------------------ main ----
def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    def comun(p, modos=True):
        p.add_argument("--root", default="assets", help="carpeta del proyecto de assets (def. assets)")
        p.add_argument("--config", help="assets.json alternativo")
        if modos:
            p.add_argument("--mode", action="append", choices=["ql4", "ql8", "both"], default=[], help="repetible (def. both)")
        p.add_argument("-v", "--verbose", action="store_true")
    p = sub.add_parser("init"); comun(p, False); p.add_argument("--force", action="store_true"); p.set_defaults(f=cmd_init)
    p = sub.add_parser("importar-zx"); comun(p, False); p.add_argument("analisis", help="analisis/<juego>"); p.set_defaults(f=cmd_importar_zx)
    p = sub.add_parser("convertir"); comun(p); p.set_defaults(f=cmd_convertir)
    p = sub.add_parser("variantes"); comun(p); p.set_defaults(f=cmd_variantes)
    p = sub.add_parser("gimp"); comun(p); p.add_argument("--forzar", action="store_true", help="regenera aunque exista (pierde el trabajo en GIMP)"); p.set_defaults(f=cmd_gimp)
    p = sub.add_parser("manual-desde-ora"); comun(p); p.add_argument("--todo", action="store_true", help="exporta aunque no difiera del automático"); p.set_defaults(f=cmd_manual_desde_ora)
    p = sub.add_parser("codificar"); comun(p); p.add_argument("--requantize-manual", action="store_true"); p.set_defaults(f=cmd_codificar)
    p = sub.add_parser("paquetes"); comun(p, False); p.set_defaults(f=cmd_paquetes)
    p = sub.add_parser("makefile"); comun(p, False); p.set_defaults(f=cmd_makefile)
    p = sub.add_parser("construir"); comun(p); p.add_argument("--forzar", action="store_true"); p.add_argument("--requantize-manual", action="store_true"); p.set_defaults(f=cmd_construir)
    p = sub.add_parser("informe"); comun(p, False); p.set_defaults(f=cmd_informe)
    p = sub.add_parser("decodificar"); p.add_argument("entrada"); p.add_argument("salida"); p.set_defaults(f=cmd_decodificar)
    p = sub.add_parser("iso", help="plan de escalado isométrico")
    p.add_argument("--modo", default="ql8")
    p.add_argument("--celda", type=int, nargs=2, metavar=("W", "H"), required=True, help="tamaño del tile original")
    p.add_argument("--rombo", type=int, nargs=2, metavar=("W", "H"), required=True, help="rombo del suelo en el original (p. ej. 32 16)")
    p.add_argument("--par-origen", type=float, default=1.2, help="alto/ancho del píxel original (VGA 320x200 = 1.2)")
    p.add_argument("--escala-x", type=float, default=0.75)
    p.add_argument("--escala", type=float, nargs=2, metavar=("SX", "SY"), help="fija ambas escalas (p. ej. 0.75 1.125)")
    p.set_defaults(f=cmd_iso)
    a = ap.parse_args(argv)
    try:
        return a.f(a) or 0
    except (qc.QLAssetError, OSError, json.JSONDecodeError) as e:
        print("error: %s" % e, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
