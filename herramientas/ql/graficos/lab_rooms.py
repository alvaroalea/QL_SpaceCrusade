"""(Copiado de QL_SCUMM/scripts/lab_rooms.py; aqui es el motor de tramado y de XCF de qlgfx. Cambio local: opcion resample.)
Conversor generico de graficos a la paleta del QL (4c/8c) con salida PNG + XCF de GIMP.

  python3 scripts/lab_rooms.py [-p PROYECTO] [-k rooms|costumes|...] [-o SALIDA]
        [-m ORD,ATK=50,ATK=75,FLOYD] [--vscale 1.0] [--xscale X] [--sigma 0.6]
        [--grid CxR] [--separator 1] [--alpha-threshold 128] [--no-xcf] [fichero ...]

Entrada: ficheros PNG (ruta existente) o nombres dentro de PROYECTO/Original/KIND (por defecto
todos). Pasos: 1) GaussianBlur(sigma) (con alfa premultiplicado), 2) escalado LANCZOS: horizontal
x1,6 (4c, 512 px por 320) / x0,8 (8c, 256 px) salvo --xscale, vertical --vscale (1 = sin
escalar), 3) CIELAB (D65), 4) tramado con la paleta del QL por distancia euclidea en CIELAB.

--methods: lista de metodos de tramado separados por comas; cada uno es una CAPA del XCF
(la primera queda arriba; todas visibles salvo con --hide-layers, que oculta las demas):
  NONE            sin tramado (color mas cercano)
  ORD[=N|=WxH][:A]  ordenado con matriz NxN o WxH (por omision 4x4; 2, 3, 3x2...); A = amplitud
                  en % (100 = rango completo). Bayer si es cuadrada de 2, 4 u 8; si no, una
                  matriz de puntos dispersos generada (cada nuevo umbral lo mas lejos posible)
  ATK[=N]         Atkinson; N = % del error propagado (100 = Atkinson clasico, 6/8)
  FLOYD[=N]       Floyd-Steinberg; N = % del error propagado (100 = clasico)
El PNG de salida usa el PRIMER metodo. Salida: SALIDA/QL4|QL8/KIND/nombre.png y nombre.xcf.

Transparencia: el alfa es binario (>= --alpha-threshold -> opaco, si no 0; los pixeles
transparentes no reciben ni propagan error).

Rejillas (costumes): si junto al PNG hay NOMBRE.asset.json con "grid" (columns, rows,
separator), o con --grid CxR, cada celda se convierte por separado y se recompone con
separadores negros de 1 px (como qlassets). No toca QL-PNG ni QL-Manual.
"""
import argparse
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
from qlassets.core import QL4_PALETTE, QL8_PALETTE  # noqa: E402

MODES = {"QL4": (1.6, QL4_PALETTE), "QL8": (0.8, QL8_PALETTE)}
# nucleos de difusion de error: (dx, dy, peso); con strength 1 son los clasicos
KERNELS = {
    "ATK": tuple((dx, dy, 1 / 8) for dx, dy in ((1, 0), (2, 0), (-1, 1), (0, 1), (1, 1), (0, 2))),
    "FLOYD": ((1, 0, 7 / 16), (-1, 1, 3 / 16), (0, 1, 5 / 16), (1, 1, 1 / 16)),
}
WHITE = np.array([0.95047, 1.0, 1.08883])
M = np.array([[0.4124564, 0.3575761, 0.1804375],
              [0.2126729, 0.7151522, 0.0721750],
              [0.0193339, 0.1191920, 0.9503041]])


def rgb_to_lab(rgb):
    """rgb: (..., 3) en 0..255 -> CIELAB (D65)."""
    c = np.asarray(rgb, dtype=np.float64) / 255.0
    lin = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    t = (lin @ M.T) / WHITE
    f = np.where(t > (6 / 29) ** 3, np.cbrt(t), t / (3 * (6 / 29) ** 2) + 4 / 29)
    return np.stack([116 * f[..., 1] - 16,
                     500 * (f[..., 0] - f[..., 1]),
                     200 * (f[..., 1] - f[..., 2])], axis=-1)


def nearest(pal, L, a, b):
    best, bd = 0, 1e30
    for i, (pl, pa, pb) in enumerate(pal):
        d = (pl - L) ** 2 + (pa - a) ** 2 + (pb - b) ** 2
        if d < bd:
            best, bd = i, d
    return best


def diffuse_lab(lab, alive, pal_lab, kernel, strength):
    """Tramado por difusion de error en Lab; devuelve los indices de paleta. Los pixeles no
    vivos (transparentes) ni propagan ni reciben error. strength multiplica el error."""
    h, w, _ = lab.shape
    work = lab.tolist()
    live = alive.tolist()
    pal = [tuple(p) for p in pal_lab.tolist()]
    kern = [(dx, dy, wt * strength) for dx, dy, wt in kernel]
    out = np.zeros((h, w), dtype=np.uint8)
    for y in range(h):
        row, arow = work[y], live[y]
        for x in range(w):
            if not arow[x]:
                continue
            L, a, b = row[x]
            best = nearest(pal, L, a, b)
            out[y, x] = best
            pl, pa, pb = pal[best]
            eL, ea, eb = L - pl, a - pa, b - pb
            for dx, dy, wt in kern:
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and ny < h and live[ny][nx]:
                    t = work[ny][nx]
                    t[0] += eL * wt
                    t[1] += ea * wt
                    t[2] += eb * wt
    return out


_MATRICES = {}


def threshold_matrix(w, h):
    """Matriz de umbrales h x w con rangos 0..w*h-1. Bayer si es cuadrada de lado 2, 4 u 8;
    si no, orden de puntos dispersos: cada celda nueva se elige lo mas lejos posible (distancia
    toroidal) de las ya elegidas; empates por orden de lectura."""
    key = (w, h)
    if key in _MATRICES:
        return _MATRICES[key]
    if w == h and w in (2, 4, 8):
        m = [[0]]
        while len(m) < w:
            n = len(m)
            m = [[4 * m[y % n][x % n] + (0, 2, 3, 1)[(y // n) * 2 + (x // n)]
                  for x in range(2 * n)] for y in range(2 * n)]
        mat = np.array(m)
    else:
        cells = [(x, y) for y in range(h) for x in range(w)]
        chosen = [cells[0]]
        mat = np.zeros((h, w), dtype=np.int64)
        for rank in range(1, w * h):
            best, bd = None, -1
            for c in cells:
                if c in chosen:
                    continue
                d = min(min(abs(c[0] - q[0]), w - abs(c[0] - q[0])) ** 2 +
                        min(abs(c[1] - q[1]), h - abs(c[1] - q[1])) ** 2 for q in chosen)
                if d > bd:
                    best, bd = c, d
            chosen.append(best)
            mat[best[1], best[0]] = rank
    _MATRICES[key] = mat
    return mat


def ordered_lab(rgb, alive, pal_lab, params):
    """Tramado ordenado: el desplazamiento se suma en RGB. params = (ancho, alto, amplitud)."""
    mw, mh, amp = params
    h, w, _ = rgb.shape
    mat = threshold_matrix(mw, mh)
    bias = (mat + 0.5) / (mw * mh) - 0.5
    bias = np.tile(bias, (h // mh + 1, w // mw + 1))[:h, :w]
    shifted = np.clip(rgb.astype(np.float64) + (bias * amp * 255.0)[..., None], 0, 255)
    lab = rgb_to_lab(shifted)
    pal = pal_lab[None, None, :, :]
    idx = np.argmin(((lab[:, :, None, :] - pal) ** 2).sum(axis=3), axis=2).astype(np.uint8)
    idx[~alive] = 0
    return idx


def parse_methods(text):
    """'ORD=3,ATK=50,FLOYD' -> [(etiqueta, nombre, valor)]; ORD: (ancho, alto, amplitud)."""
    aliases = {"ORD": "ORD", "ORDERED": "ORD", "ATK": "ATK", "ATKINSON": "ATK",
               "FLOYD": "FLOYD", "FS": "FLOYD", "FLOYD-STEINBERG": "FLOYD", "NONE": "NONE"}
    result = []
    for item in text.split(","):
        item = item.strip()
        if not item:
            continue
        name, _, val = item.partition("=")
        key = aliases.get(name.strip().upper())
        if key is None:
            raise SystemExit("metodo de tramado desconocido: %s (usa NONE, ORD, ATK, FLOYD)" % name)
        if key == "ORD":
            size, _, amp = val.partition(":")
            sw, _, sh = size.lower().partition("x")
            mw = int(sw) if sw else 4
            mh = int(sh) if sh else mw
            if mw < 1 or mh < 1:
                raise SystemExit("matriz de ORD no valida: %s" % val)
            value = (mw, mh, float(amp) / 100.0 if amp else 1.0)
        else:
            value = float(val) / 100.0 if val else 1.0
        label = key + ("=%s" % val.strip() if val else "")
        result.append((label, key, value))
    if not result:
        raise SystemExit("--methods vacio")
    return result


def dither(rgb, alive, palette, method):
    _, key, value = method
    pal = np.asarray(palette, dtype=np.uint8)
    pal_lab = rgb_to_lab(pal)
    if key == "ORD":
        idx = ordered_lab(rgb, alive, pal_lab, value)
    elif key == "NONE":
        idx = diffuse_lab(rgb_to_lab(rgb), alive, pal_lab, (), 0.0)
    else:
        idx = diffuse_lab(rgb_to_lab(rgb), alive, pal_lab, KERNELS[key], value)
    out = np.zeros(idx.shape + (4,), dtype=np.uint8)
    out[..., :3] = pal[idx]
    out[..., 3] = np.where(alive, 255, 0)
    out[~alive, :3] = 0
    return out


def prepare(cell, mode, sigma, xscale, vscale, resample="lanczos"):
    """Desenfoque (alfa premultiplicado) y escalado; devuelve (rgb uint8, alfa uint8)."""
    scale = xscale if xscale else MODES[mode][0]
    im = cell.convert("RGBa")
    if sigma > 0:
        im = im.filter(ImageFilter.GaussianBlur(sigma))
    size = (max(1, round(im.width * scale)), max(1, round(im.height * vscale)))
    im = im.resize(size, {"lanczos": Image.Resampling.LANCZOS, "nearest": Image.Resampling.NEAREST, "box": Image.Resampling.BOX}[resample]).convert("RGBA")
    arr = np.asarray(im)
    return arr[..., :3], arr[..., 3]


def grid_cells(im, columns, rows, sep):
    uw, uh = im.width - sep * (columns - 1), im.height - sep * (rows - 1)
    if uw <= 0 or uh <= 0 or uw % columns or uh % rows:
        raise SystemExit("la imagen %s no encaja en rejilla %dx%d con separador %d"
                         % (im.size, columns, rows, sep))
    cw, ch = uw // columns, uh // rows
    return [im.crop((c * (cw + sep), r * (ch + sep), c * (cw + sep) + cw, r * (ch + sep) + ch))
            for r in range(rows) for c in range(columns)]


def convert(im, mode, methods, sigma, vscale, xscale=None, alpha_threshold=128,
            grid=None, sep=1, resample="lanczos"):
    """Devuelve una imagen RGBA por metodo. grid=(columnas, filas) para hojas de animacion."""
    palette = MODES[mode][1]
    im = im.convert("RGBA")
    cells = grid_cells(im, grid[0], grid[1], sep) if grid else [im]
    prepared = []
    for cell in cells:
        rgb, a = prepare(cell, mode, sigma, xscale, vscale, resample)
        prepared.append((rgb, a >= alpha_threshold))
    layers = []
    for method in methods:
        done = [Image.fromarray(dither(rgb, alive, palette, method), "RGBA")
                for rgb, alive in prepared]
        if not grid:
            layers.append(done[0])
            continue
        cw, ch = done[0].size
        columns, rows = grid
        sheet = Image.new("RGBA", (columns * cw + (columns - 1) * sep, rows * ch + (rows - 1) * sep),
                          (0, 0, 0, 0))
        if sep:
            black = (0, 0, 0, 255)
            for c in range(1, columns):
                sheet.paste(black, (c * cw + (c - 1) * sep, 0, c * (cw + sep), sheet.height))
            for r in range(1, rows):
                sheet.paste(black, (0, r * ch + (r - 1) * sep, sheet.width, r * (ch + sep)))
        for i, cell in enumerate(done):
            r, c = divmod(i, columns)
            sheet.alpha_composite(cell, (c * (cw + sep), r * (ch + sep)))
        layers.append(sheet)
    return layers


# ---------------------------------------------------------------- XCF (GIMP)

def _u32(v):
    return struct.pack(">I", v)


def _xstr(s):
    b = s.encode("utf-8") + b"\0"
    return _u32(len(b)) + b


def _prop(pid, payload=b""):
    return _u32(pid) + _u32(len(payload)) + payload


def _xcf_layer(base, name, img, visible, active):
    """Bytes de una capa RGBA (estructura + jerarquia + nivel + teselas 64x64 sin comprimir)
    colocada en el desplazamiento absoluto base."""
    w, h = img.size
    props = _prop(8, _u32(1 if visible else 0))
    if active:
        props += _prop(2)
    props += _prop(0)
    layer = _u32(w) + _u32(h) + _u32(1) + _xstr(name) + props
    hier_off = base + len(layer) + 8
    layer += _u32(hier_off) + _u32(0)
    nx, ny = math.ceil(w / 64), math.ceil(h / 64)
    level_off = hier_off + 20
    hier = _u32(w) + _u32(h) + _u32(4) + _u32(level_off) + _u32(0)
    tiles_off = level_off + 8 + 4 * nx * ny + 4
    arr = np.asarray(img.convert("RGBA"))
    ptrs, data, pos = b"", b"", tiles_off
    for ty in range(ny):
        for tx in range(nx):
            tile = arr[ty * 64:(ty + 1) * 64, tx * 64:(tx + 1) * 64].tobytes()
            ptrs += _u32(pos)
            data += tile
            pos += len(tile)
    level = _u32(w) + _u32(h) + ptrs + _u32(0)
    return layer + hier + level + data


def write_xcf(path, layers, hide_others=False):
    """layers: [(nombre, imagen RGBA)], la primera arriba; todas visibles salvo hide_others."""
    w, h = layers[0][1].size
    head = b"gimp xcf file\0" + _u32(w) + _u32(h) + _u32(0) + _prop(17, b"\0") + _prop(0)
    table = 4 * (len(layers) + 1) + 4
    pos = len(head) + table
    blobs, ptrs = [], b""
    for i, (name, img) in enumerate(layers):
        blob = _xcf_layer(pos, name, img, i == 0 or not hide_others, i == 0)
        ptrs += _u32(pos)
        blobs.append(blob)
        pos += len(blob)
    Path(path).write_bytes(head + ptrs + _u32(0) + _u32(0) + b"".join(blobs))


# ---------------------------------------------------------------- principal

def find_grid(f, args):
    if args.grid:
        c, _, r = args.grid.lower().partition("x")
        return (int(c), int(r)), args.separator
    meta = f.with_suffix(".asset.json")
    if meta.exists():
        g = json.loads(meta.read_text()).get("grid")
        if g:
            return (int(g["columns"]), int(g["rows"])), int(g.get("separator", args.separator))
    return None, args.separator


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*", help="PNG (ruta) o nombre en Original/KIND (por defecto todos)")
    ap.add_argument("-p", "--project", default="projects/maniac_es")
    ap.add_argument("-k", "--kind", default="rooms", help="subcarpeta de Original y de la salida")
    ap.add_argument("-o", "--out", default="tmp/lab_rooms")
    ap.add_argument("-m", "--methods", default="ATK=8", help="p. ej. ORD,ATK=50,ATK=75,FLOYD")
    ap.add_argument("--vscale", type=float, default=1.0, help="escalado vertical (1 = sin escalar)")
    ap.add_argument("--xscale", type=float, default=None, help="escalado horizontal (por defecto 1,6 en QL4 / 0,8 en QL8)")
    ap.add_argument("--sigma", type=float, default=0.6, help="radio del GaussianBlur (0 = sin desenfoque)")
    ap.add_argument("--grid", help="rejilla CxR de la hoja de animacion (si no, se lee NOMBRE.asset.json)")
    ap.add_argument("--separator", type=int, default=1, help="separador de la rejilla en px")
    ap.add_argument("--alpha-threshold", type=int, default=128)
    ap.add_argument("--modes", default="QL4,QL8")
    ap.add_argument("--hide-layers", action="store_true", help="en el XCF solo la primera capa visible")
    ap.add_argument("--no-xcf", action="store_true", help="solo el PNG")
    args = ap.parse_args()
    methods = parse_methods(args.methods)
    modes = [m.strip().upper() for m in args.modes.split(",")]
    src = Path(args.project) / "Original" / args.kind
    files = []
    for name in args.files or sorted(p.name for p in src.glob("*.png")):
        f = Path(name)
        files.append(f if f.exists() else src / f.name)
    for f in files:
        grid, sep = find_grid(f, args)
        with Image.open(f) as im:
            for mode in modes:
                layers = convert(im, mode, methods, args.sigma, args.vscale, args.xscale,
                                 args.alpha_threshold, grid, sep)
                dst = Path(args.out) / mode / args.kind / f.name
                dst.parent.mkdir(parents=True, exist_ok=True)
                layers[0].save(dst)
                if not args.no_xcf:
                    write_xcf(dst.with_suffix(".xcf"),
                              [(m[0], img) for m, img in zip(methods, layers)], args.hide_layers)
        print(f.name)


if __name__ == "__main__":
    main()
