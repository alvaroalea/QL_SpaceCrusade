from __future__ import annotations

import binascii
import hashlib
import json
import math
import os
import struct
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable, Mapping, Sequence

import numpy as np
from PIL import Image, ImageSequence


QL4_PALETTE: tuple[tuple[int, int, int], ...] = (
    (0, 0, 0),       # 00: black
    (255, 0, 0),     # 01: red
    (0, 255, 0),     # 10: green
    (255, 255, 255), # 11: white
)

QL8_PALETTE: tuple[tuple[int, int, int], ...] = (
    (0, 0, 0),       # BGR 000: black
    (0, 0, 255),     # BGR 001: blue
    (255, 0, 0),     # BGR 010: red
    (255, 0, 255),   # BGR 011: magenta
    (0, 255, 0),     # BGR 100: green
    (0, 255, 255),   # BGR 101: cyan
    (255, 255, 0),   # BGR 110: yellow
    (255, 255, 255), # BGR 111: white
)

DEFAULT_CONFIG: dict[str, Any] = {
    "version": 1,
    "paths": {
        "original": "Original",
        "ql_png": "QL-PNG",
        "ql_manual": "QL-Manual",
        "ql": "QL",
    },
    "defaults": {
        "ql4": {
            "scale": [2, 1],
            "resample": "nearest",
            "dither": "atkinson",
            "dither_strength": 1.0,
            "channel_levels": [1.0, 1.0, 0.5],
            "alpha_threshold": 128,
        },
        "ql8": {
            "scale": [1, 1],
            "resample": "nearest",
            "dither": "atkinson",
            "dither_strength": 1.0,
            "channel_levels": [1.0, 1.0, 1.0],
            "alpha_threshold": 128,
        },
    },
    "assets": {},
}

HEADER_STRUCT = struct.Struct(">4sHHHHHBBBBIIIH")
MAGIC = b"QLA1"
HEADER_SIZE = HEADER_STRUCT.size
FLAG_ALPHA_MASK = 0x0001

DIFFUSION_KERNELS: dict[str, tuple[float, tuple[tuple[int, int, float], ...]]] = {
    "floyd-steinberg": (16.0, ((1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1))),
    "atkinson": (8.0, ((1, 0, 1), (2, 0, 1), (-1, 1, 1), (0, 1, 1), (1, 1, 1), (0, 2, 1))),
    "jarvis": (48.0, ((1, 0, 7), (2, 0, 5), (-2, 1, 3), (-1, 1, 5), (0, 1, 7), (1, 1, 5), (2, 1, 3), (-2, 2, 1), (-1, 2, 3), (0, 2, 5), (1, 2, 3), (2, 2, 1))),
    "stucki": (42.0, ((1, 0, 8), (2, 0, 4), (-2, 1, 2), (-1, 1, 4), (0, 1, 8), (1, 1, 4), (2, 1, 2), (-2, 2, 1), (-1, 2, 2), (0, 2, 4), (1, 2, 2), (2, 2, 1))),
    "burkes": (32.0, ((1, 0, 8), (2, 0, 4), (-2, 1, 2), (-1, 1, 4), (0, 1, 8), (1, 1, 4), (2, 1, 2))),
    "sierra": (32.0, ((1, 0, 5), (2, 0, 3), (-2, 1, 2), (-1, 1, 4), (0, 1, 5), (1, 1, 4), (2, 1, 2), (-1, 2, 2), (0, 2, 3), (1, 2, 2))),
    "sierra2": (16.0, ((1, 0, 4), (2, 0, 3), (-2, 1, 1), (-1, 1, 2), (0, 1, 3), (1, 1, 2), (2, 1, 1))),
    "sierra-lite": (4.0, ((1, 0, 2), (-1, 1, 1), (0, 1, 1))),
}

BAYER: dict[str, np.ndarray] = {
    "ordered2": np.array([[0, 2], [3, 1]], dtype=np.float32),
    "ordered4": np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], dtype=np.float32),
    "ordered8": np.array([
        [0, 32, 8, 40, 2, 34, 10, 42], [48, 16, 56, 24, 50, 18, 58, 26],
        [12, 44, 4, 36, 14, 46, 6, 38], [60, 28, 52, 20, 62, 30, 54, 22],
        [3, 35, 11, 43, 1, 33, 9, 41], [51, 19, 59, 27, 49, 17, 57, 25],
        [15, 47, 7, 39, 13, 45, 5, 37], [63, 31, 55, 23, 61, 29, 53, 21],
    ], dtype=np.float32),
}

SUPPORTED_DITHER = ("none", *DIFFUSION_KERNELS.keys(), *BAYER.keys())
SUPPORTED_IMAGE_SUFFIXES = {".png", ".gif", ".bmp", ".tif", ".tiff", ".webp"}


@dataclass(frozen=True)
class QLHeader:
    flags: int
    width: int
    height: int
    stride: int
    mode: int
    bits_per_pixel: int
    palette_count: int
    transparent_index: int
    payload_size: int
    mask_size: int
    crc32: int


class QLAssetError(ValueError):
    pass


def palette_for_mode(mode: str | int) -> tuple[tuple[int, int, int], ...]:
    normalized = normalize_mode(mode)
    return QL4_PALETTE if normalized == "ql4" else QL8_PALETTE


def normalize_mode(mode: str | int) -> str:
    text = str(mode).lower().replace("mode", "").replace("-", "")
    if text in {"4", "ql4"}:
        return "ql4"
    if text in {"8", "ql8"}:
        return "ql8"
    raise QLAssetError(f"Modo no válido: {mode!r}; use ql4 o ql8")


def deep_merge(base: Mapping[str, Any], override: Mapping[str, Any]) -> dict[str, Any]:
    result: dict[str, Any] = dict(base)
    for key, value in override.items():
        if isinstance(value, Mapping) and isinstance(result.get(key), Mapping):
            result[key] = deep_merge(result[key], value)
        else:
            result[key] = value
    return result


def load_config(root: Path, config_path: Path | None = None) -> dict[str, Any]:
    path = config_path or root / "assets.json"
    if not path.exists():
        return json.loads(json.dumps(DEFAULT_CONFIG))
    raw = json.loads(path.read_text(encoding="utf-8"))
    config = deep_merge(DEFAULT_CONFIG, raw)
    if config.get("version") != 1:
        raise QLAssetError(f"Versión de configuración no soportada: {config.get('version')}")
    return config


def atomic_write_bytes(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=f".{path.name}.", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as handle:
            handle.write(data)
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temporary, path)
    except Exception:
        try:
            os.unlink(temporary)
        except FileNotFoundError:
            pass
        raise


def atomic_save_png(image: Image.Image, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=f".{path.name}.", suffix=".png", dir=path.parent)
    os.close(fd)
    try:
        image.save(temporary, format="PNG", optimize=False)
        os.replace(temporary, path)
    except Exception:
        try:
            os.unlink(temporary)
        except FileNotFoundError:
            pass
        raise


def _nearest_palette_index(pixel: np.ndarray, palette: np.ndarray) -> int:
    # Weight perceptual luminance without converting the deliberately small QL palette.
    delta = (palette - pixel) * np.array([0.299, 0.587, 0.114], dtype=np.float32)
    return int(np.argmin(np.sum(delta * delta, axis=1)))


def quantize_rgba(
    image: Image.Image,
    palette: Sequence[Sequence[int]],
    dither: str = "atkinson",
    channel_levels: Sequence[float] = (1.0, 1.0, 1.0),
    dither_strength: float = 1.0,
) -> Image.Image:
    dither = dither.lower()
    if dither not in SUPPORTED_DITHER:
        raise QLAssetError(f"Dithering no soportado: {dither}; disponibles: {', '.join(SUPPORTED_DITHER)}")
    if len(channel_levels) != 3 or any(float(v) < 0 for v in channel_levels):
        raise QLAssetError("channel_levels debe contener tres valores no negativos")
    if dither_strength < 0:
        raise QLAssetError("dither_strength debe ser >= 0")

    rgba = np.asarray(image.convert("RGBA"), dtype=np.uint8)
    alpha = rgba[:, :, 3].copy()
    work = rgba[:, :, :3].astype(np.float32)
    levels = np.asarray(channel_levels, dtype=np.float32).reshape(1, 1, 3)
    work = np.clip(work * levels, 0, 255)
    pal = np.asarray(palette, dtype=np.float32)
    h, w, _ = work.shape
    output = np.zeros((h, w, 4), dtype=np.uint8)
    output[:, :, 3] = alpha

    if dither in BAYER:
        matrix = BAYER[dither]
        n = matrix.shape[0]
        threshold = ((matrix + 0.5) / (n * n) - 0.5) * (96.0 * dither_strength)
        for y in range(h):
            for x in range(w):
                if alpha[y, x] == 0:
                    output[y, x, :3] = pal[0]
                    continue
                pixel = np.clip(work[y, x] + threshold[y % n, x % n], 0, 255)
                output[y, x, :3] = pal[_nearest_palette_index(pixel, pal)]
        return Image.fromarray(output, "RGBA")

    if dither == "none":
        for y in range(h):
            for x in range(w):
                if alpha[y, x] == 0:
                    output[y, x, :3] = pal[0]
                else:
                    output[y, x, :3] = pal[_nearest_palette_index(work[y, x], pal)]
        return Image.fromarray(output, "RGBA")

    denominator, kernel = DIFFUSION_KERNELS[dither]
    # Bucle en Python puro (listas y floats): mucho mas rapido que operar con escalares de numpy
    plist = [tuple(float(c) for c in p) for p in pal]
    wts = [(dx, dy, weight / denominator * float(dither_strength)) for dx, dy, weight in kernel]
    rows = [[list(map(float, px)) for px in work[y]] for y in range(h)]
    alive = [[bool(a) for a in alpha[y]] for y in range(h)]
    out = [[None] * w for _ in range(h)]
    for y in range(h):
        row = rows[y]
        arow = alive[y]
        orow = out[y]
        for x in range(w):
            if not arow[x]:
                orow[x] = plist[0]
                continue
            r0, g0, b0 = row[x]
            r0 = 0.0 if r0 < 0 else 255.0 if r0 > 255 else r0
            g0 = 0.0 if g0 < 0 else 255.0 if g0 > 255 else g0
            b0 = 0.0 if b0 < 0 else 255.0 if b0 > 255 else b0
            best = None
            bd = 1e30
            for pc in plist:
                dr = (pc[0] - r0) * 0.299
                dg = (pc[1] - g0) * 0.587
                db = (pc[2] - b0) * 0.114
                d = dr * dr + dg * dg + db * db
                if d < bd:
                    bd = d
                    best = pc
            orow[x] = best
            er = r0 - best[0]
            eg = g0 - best[1]
            eb = b0 - best[2]
            for dx, dy, wt in wts:
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and alive[ny][nx]:
                    t = rows[ny][nx]
                    t[0] += er * wt
                    t[1] += eg * wt
                    t[2] += eb * wt
    for y in range(h):
        for x in range(w):
            output[y, x, :3] = out[y][x]
    return Image.fromarray(output, "RGBA")


def _resample(name: str) -> Image.Resampling:
    values = {
        "nearest": Image.Resampling.NEAREST,
        "bilinear": Image.Resampling.BILINEAR,
        "bicubic": Image.Resampling.BICUBIC,
        "lanczos": Image.Resampling.LANCZOS,
    }
    try:
        return values[name.lower()]
    except KeyError as exc:
        raise QLAssetError(f"Remuestreo no válido: {name}; use {', '.join(values)}") from exc


def _scaled_size(size: tuple[int, int], options: Mapping[str, Any]) -> tuple[int, int]:
    if "target_size" in options:
        target = options["target_size"]
        if len(target) != 2 or int(target[0]) <= 0 or int(target[1]) <= 0:
            raise QLAssetError("target_size debe ser [ancho, alto] con valores positivos")
        return int(target[0]), int(target[1])
    scale = options.get("scale", [1, 1])
    if len(scale) != 2 or float(scale[0]) <= 0 or float(scale[1]) <= 0:
        raise QLAssetError("scale debe ser [x, y] con valores positivos")
    return max(1, round(size[0] * float(scale[0]))), max(1, round(size[1] * float(scale[1])))


def _convert_cell(cell: Image.Image, mode: str, options: Mapping[str, Any]) -> Image.Image:
    target_size = _scaled_size(cell.size, options)
    resized = cell.convert("RGBA").resize(target_size, _resample(str(options.get("resample", "nearest"))))
    return quantize_rgba(
        resized,
        palette_for_mode(mode),
        dither=str(options.get("dither", "atkinson")),
        channel_levels=options.get("channel_levels", [1.0, 1.0, 1.0]),
        dither_strength=float(options.get("dither_strength", 1.0)),
    )


def convert_png(image: Image.Image, mode: str, options: Mapping[str, Any]) -> Image.Image:
    mode = normalize_mode(mode)
    grid = options.get("grid")
    if not grid:
        return _convert_cell(image, mode, options)

    columns = int(grid.get("columns", 0))
    rows = int(grid.get("rows", 0))
    separator = int(grid.get("separator", 1))
    output_separator = int(grid.get("output_separator", separator))
    if columns <= 0 or rows <= 0 or separator < 0 or output_separator < 0:
        raise QLAssetError("grid requiere columns/rows > 0 y separadores >= 0")

    source = image.convert("RGBA")
    usable_w = source.width - separator * (columns - 1)
    usable_h = source.height - separator * (rows - 1)
    if usable_w <= 0 or usable_h <= 0 or usable_w % columns or usable_h % rows:
        raise QLAssetError(
            f"La imagen {source.size} no encaja en grid {columns}x{rows} con separador {separator}"
        )
    cell_w, cell_h = usable_w // columns, usable_h // rows
    cells: list[list[Image.Image]] = []
    for row in range(rows):
        converted_row: list[Image.Image] = []
        y = row * (cell_h + separator)
        for column in range(columns):
            x = column * (cell_w + separator)
            cell = source.crop((x, y, x + cell_w, y + cell_h))
            converted_row.append(_convert_cell(cell, mode, options))
        cells.append(converted_row)

    widths = {cell.width for row in cells for cell in row}
    heights = {cell.height for row in cells for cell in row}
    if len(widths) != 1 or len(heights) != 1:
        raise QLAssetError("Todas las celdas convertidas deben tener el mismo tamaño")
    out_cell_w, out_cell_h = widths.pop(), heights.pop()
    output_width = columns * out_cell_w + (columns - 1) * output_separator
    output_height = rows * out_cell_h + (rows - 1) * output_separator
    output = Image.new("RGBA", (output_width, output_height), (0, 0, 0, 0))
    if output_separator:
        black = (0, 0, 0, 255)
        for column in range(1, columns):
            x = column * out_cell_w + (column - 1) * output_separator
            output.paste(black, (x, 0, x + output_separator, output_height))
        for row in range(1, rows):
            y = row * out_cell_h + (row - 1) * output_separator
            output.paste(black, (0, y, output_width, y + output_separator))
    for row in range(rows):
        for column in range(columns):
            output.alpha_composite(
                cells[row][column],
                (column * (out_cell_w + output_separator), row * (out_cell_h + output_separator)),
            )
    return output


def validate_palette(image: Image.Image, mode: str) -> None:
    allowed = set(palette_for_mode(mode))
    rgba = np.asarray(image.convert("RGBA"), dtype=np.uint8)
    colors = {tuple(map(int, value)) for value in rgba[:, :, :3][rgba[:, :, 3] > 0]}
    invalid = sorted(colors - allowed)
    if invalid:
        preview = ", ".join(str(color) for color in invalid[:8])
        extra = "..." if len(invalid) > 8 else ""
        raise QLAssetError(f"La imagen contiene {len(invalid)} colores fuera de la paleta {mode}: {preview}{extra}")


def _indices_from_image(image: Image.Image, mode: str) -> tuple[np.ndarray, np.ndarray]:
    validate_palette(image, mode)
    rgba = np.asarray(image.convert("RGBA"), dtype=np.uint8)
    palette = palette_for_mode(mode)
    lookup = {color: index for index, color in enumerate(palette)}
    h, w = rgba.shape[:2]
    indices = np.zeros((h, w), dtype=np.uint8)
    for color, index in lookup.items():
        match = np.all(rgba[:, :, :3] == np.asarray(color, dtype=np.uint8), axis=2)
        indices[match] = index
    indices[rgba[:, :, 3] == 0] = 0
    return indices, rgba[:, :, 3]


def encode_ql_asset(image: Image.Image, mode: str, alpha_threshold: int = 128) -> bytes:
    mode = normalize_mode(mode)
    if not 0 <= alpha_threshold <= 255:
        raise QLAssetError("alpha_threshold debe estar entre 0 y 255")
    indices, alpha = _indices_from_image(image, mode)
    height, width = indices.shape
    if width > 65535 or height > 65535:
        raise QLAssetError("El formato QLA1 limita ancho y alto a 65535")

    if mode == "ql4":
        stride = math.ceil(width / 8) * 2
        payload = bytearray(stride * height)
        for y in range(height):
            for group in range(math.ceil(width / 8)):
                green_byte = 0
                red_byte = 0
                for position in range(8):
                    x = group * 8 + position
                    if x >= width:
                        break
                    index = int(indices[y, x])
                    bit = 7 - position
                    red_byte |= (index & 1) << bit
                    green_byte |= ((index >> 1) & 1) << bit
                offset = y * stride + group * 2
                payload[offset] = green_byte
                payload[offset + 1] = red_byte
        numeric_mode, bpp, palette_count = 4, 2, 4
    else:
        stride = math.ceil(width / 4) * 2
        payload = bytearray(stride * height)
        for y in range(height):
            for group in range(math.ceil(width / 4)):
                byte0 = byte1 = 0                     # hardware: byte 0 = G,F y byte 1 = R,B; el pixel p en los bits 7-2p (G, R) y 6-2p (F, B)
                for position in range(4):
                    x = group * 4 + position
                    if x >= width:
                        break
                    index = int(indices[y, x])
                    high = 7 - 2 * position
                    byte0 |= ((index >> 2) & 1) << high
                    byte1 |= (((index >> 1) & 1) << high) | ((index & 1) << (high - 1))
                offset = y * stride + group * 2
                payload[offset] = byte0
                payload[offset + 1] = byte1
        numeric_mode, bpp, palette_count = 8, 4, 8

    has_alpha = bool(np.any(alpha < 255))
    mask = bytearray()
    flags = 0
    if has_alpha:
        flags |= FLAG_ALPHA_MASK
        mask_stride = math.ceil(width / 8)
        mask = bytearray(mask_stride * height)
        for y in range(height):
            for x in range(width):
                if int(alpha[y, x]) >= alpha_threshold:
                    mask[y * mask_stride + x // 8] |= 1 << (7 - (x % 8))

    crc = binascii.crc32(payload + mask) & 0xFFFFFFFF
    header = HEADER_STRUCT.pack(
        MAGIC, HEADER_SIZE, flags, width, height, stride,
        numeric_mode, bpp, palette_count, 0xFF,
        len(payload), len(mask), crc, 0,
    )
    return header + payload + mask


def parse_ql_header(data: bytes) -> QLHeader:
    if len(data) < HEADER_SIZE:
        raise QLAssetError("Archivo QL truncado: falta la cabecera")
    (magic, header_size, flags, width, height, stride, mode, bpp, palette_count,
     transparent_index, payload_size, mask_size, crc32_value, _reserved) = HEADER_STRUCT.unpack_from(data)
    if magic != MAGIC:
        raise QLAssetError(f"Magic no reconocido: {magic!r}")
    if header_size != HEADER_SIZE:
        raise QLAssetError(f"Tamaño de cabecera no soportado: {header_size}")
    if mode not in {4, 8}:
        raise QLAssetError(f"Modo QL no soportado en cabecera: {mode}")
    expected = header_size + payload_size + mask_size
    if len(data) != expected:
        raise QLAssetError(f"Longitud incorrecta: {len(data)}; se esperaban {expected} bytes")
    actual_crc = binascii.crc32(data[header_size:]) & 0xFFFFFFFF
    if actual_crc != crc32_value:
        raise QLAssetError(f"CRC incorrecto: {actual_crc:08x}; cabecera {crc32_value:08x}")
    expected_stride = math.ceil(width / (8 if mode == 4 else 4)) * 2
    if stride != expected_stride or payload_size != stride * height:
        raise QLAssetError("Stride o tamaño de payload incoherente")
    expected_mask = math.ceil(width / 8) * height if flags & FLAG_ALPHA_MASK else 0
    if mask_size != expected_mask:
        raise QLAssetError("Tamaño de máscara alpha incoherente")
    return QLHeader(flags, width, height, stride, mode, bpp, palette_count,
                    transparent_index, payload_size, mask_size, crc32_value)


def decode_ql_asset(data: bytes) -> tuple[Image.Image, QLHeader]:
    header = parse_ql_header(data)
    payload = memoryview(data)[HEADER_SIZE:HEADER_SIZE + header.payload_size]
    mode = "ql4" if header.mode == 4 else "ql8"
    palette = palette_for_mode(mode)
    output = np.zeros((header.height, header.width, 4), dtype=np.uint8)
    output[:, :, 3] = 255

    if header.mode == 4:
        for y in range(header.height):
            for group in range(math.ceil(header.width / 8)):
                offset = y * header.stride + group * 2
                green_byte, red_byte = int(payload[offset]), int(payload[offset + 1])
                for position in range(8):
                    x = group * 8 + position
                    if x >= header.width:
                        break
                    bit = 7 - position
                    index = (((green_byte >> bit) & 1) << 1) | ((red_byte >> bit) & 1)
                    output[y, x, :3] = palette[index]
    else:
        for y in range(header.height):
            for group in range(math.ceil(header.width / 4)):
                offset = y * header.stride + group * 2
                byte0, byte1 = int(payload[offset]), int(payload[offset + 1])
                for position in range(4):
                    x = group * 4 + position
                    if x >= header.width:
                        break
                    high = 7 - 2 * position
                    index = (((byte0 >> high) & 1) << 2) | (((byte1 >> high) & 1) << 1) | ((byte1 >> (high - 1)) & 1)
                    output[y, x, :3] = palette[index]

    if header.flags & FLAG_ALPHA_MASK:
        mask = memoryview(data)[HEADER_SIZE + header.payload_size:]
        mask_stride = math.ceil(header.width / 8)
        for y in range(header.height):
            for x in range(header.width):
                opaque = int(mask[y * mask_stride + x // 8]) & (1 << (7 - x % 8))
                output[y, x, 3] = 255 if opaque else 0
    return Image.fromarray(output, "RGBA"), header


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def project_paths(root: Path, config: Mapping[str, Any]) -> dict[str, Path]:
    return {key: root / value for key, value in config["paths"].items()}


def init_project(root: Path, force: bool = False) -> None:
    root.mkdir(parents=True, exist_ok=True)
    for folder in DEFAULT_CONFIG["paths"].values():
        (root / folder).mkdir(parents=True, exist_ok=True)
    for mode in ("QL4", "QL8"):
        (root / "QL-PNG" / mode).mkdir(parents=True, exist_ok=True)
        (root / "QL-Manual" / mode).mkdir(parents=True, exist_ok=True)
        (root / "QL" / mode).mkdir(parents=True, exist_ok=True)
    config_path = root / "assets.json"
    if config_path.exists() and not force:
        raise QLAssetError(f"Ya existe {config_path}; use --force para reemplazarlo")
    config_path.write_text(json.dumps(DEFAULT_CONFIG, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def _asset_options(root: Path, config: Mapping[str, Any], relative: Path, mode: str) -> dict[str, Any]:
    rel_key = relative.as_posix()
    asset = config.get("assets", {}).get(rel_key, {})
    sidecar = project_paths(root, config)["original"] / relative.with_suffix(".asset.json")
    if sidecar.exists():
        asset = deep_merge(asset, json.loads(sidecar.read_text(encoding="utf-8")))
    common = {key: value for key, value in asset.items() if key not in {"ql4", "ql8"}}
    options = deep_merge(config["defaults"][mode], common)
    options = deep_merge(options, asset.get(mode, {}))
    return options


def convert_project(root: Path, modes: Sequence[str] = ("ql4", "ql8"), config_path: Path | None = None) -> list[dict[str, Any]]:
    config = load_config(root, config_path)
    paths = project_paths(root, config)
    source_root = paths["original"]
    if not source_root.exists():
        raise QLAssetError(f"No existe la carpeta de originales: {source_root}")
    sources = sorted(
        path for path in source_root.rglob("*")
        if path.is_file() and path.suffix.lower() == ".png" and not path.name.startswith(".")
    )
    results: list[dict[str, Any]] = []
    for requested_mode in modes:
        mode = normalize_mode(requested_mode)
        for source in sources:
            relative = source.relative_to(source_root)
            options = _asset_options(root, config, relative, mode)
            with Image.open(source) as opened:
                converted = convert_png(opened, mode, options)
            destination = paths["ql_png"] / mode.upper() / relative
            atomic_save_png(converted, destination)
            results.append({
                "asset": relative.as_posix(), "mode": mode, "source": str(source),
                "output": str(destination), "size": list(converted.size),
                "dither": options.get("dither", "atkinson"),
                "channel_levels": options.get("channel_levels"),
            })
    return results


def _iter_png_relative(root: Path) -> set[Path]:
    if not root.exists():
        return set()
    return {
        path.relative_to(root) for path in root.rglob("*")
        if path.is_file() and path.suffix.lower() == ".png" and not path.name.startswith(".")
    }


def encode_project(
    root: Path,
    modes: Sequence[str] = ("ql4", "ql8"),
    config_path: Path | None = None,
    requantize_manual: bool = False,
) -> list[dict[str, Any]]:
    config = load_config(root, config_path)
    paths = project_paths(root, config)
    results: list[dict[str, Any]] = []
    for requested_mode in modes:
        mode = normalize_mode(requested_mode)
        auto_root = paths["ql_png"] / mode.upper()
        manual_root = paths["ql_manual"] / mode.upper()
        relative_paths = sorted(_iter_png_relative(auto_root) | _iter_png_relative(manual_root))
        for relative in relative_paths:
            manual = manual_root / relative
            automatic = auto_root / relative
            source = manual if manual.exists() else automatic
            source_kind = "manual" if manual.exists() else "automatic"
            if not source.exists():
                raise QLAssetError(f"No se encontró la fuente de {relative} para {mode}")
            options = _asset_options(root, config, relative, mode)
            with Image.open(source) as opened:
                image = opened.convert("RGBA")
            try:
                validate_palette(image, mode)
            except QLAssetError:
                if not (source_kind == "manual" and requantize_manual):
                    raise
                image = quantize_rgba(
                    image, palette_for_mode(mode),
                    dither=str(options.get("dither", "atkinson")),
                    channel_levels=[1.0, 1.0, 1.0],
                    dither_strength=float(options.get("dither_strength", 1.0)),
                )
            alpha_threshold = int(options.get("alpha_threshold", 128))
            encoded = encode_ql_asset(image, mode, alpha_threshold)
            destination = paths["ql"] / mode.upper() / relative.with_suffix(".ql")
            atomic_write_bytes(destination, encoded)

            # Round-trip verification catches packing, truncation and CRC errors immediately.
            decoded, header = decode_ql_asset(destination.read_bytes())
            expected = np.asarray(image, dtype=np.uint8)
            actual = np.asarray(decoded, dtype=np.uint8)
            expected_opaque = expected[:, :, 3] >= alpha_threshold
            if not np.array_equal(expected_opaque, actual[:, :, 3] == 255):
                raise QLAssetError(f"Falló la verificación de máscara alpha para {destination}")
            if not np.array_equal(expected[:, :, :3][expected_opaque], actual[:, :, :3][expected_opaque]):
                raise QLAssetError(f"Falló la verificación de píxeles para {destination}")

            results.append({
                "asset": relative.as_posix(), "mode": mode, "source_kind": source_kind,
                "source": str(source), "output": str(destination),
                "width": header.width, "height": header.height, "stride": header.stride,
                "payload_bytes": header.payload_size, "mask_bytes": header.mask_size,
                "file_bytes": len(encoded), "crc32": f"{header.crc32:08x}",
                "sha256": sha256_file(destination),
            })
    manifest = {
        "format": "QLA1", "generated_assets": len(results), "assets": results,
        "manual_overrides": sum(item["source_kind"] == "manual" for item in results),
    }
    manifest_path = paths["ql"] / "manifest.json"
    manifest_path.parent.mkdir(parents=True, exist_ok=True)
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return results


def _compose_animation_sheet(frames: Sequence[Image.Image], columns: int | None, separator: int) -> tuple[Image.Image, dict[str, Any]]:
    if not frames:
        raise QLAssetError("No hay fotogramas")
    if separator < 0:
        raise QLAssetError("separator debe ser >= 0")
    columns = columns or math.ceil(math.sqrt(len(frames)))
    if columns <= 0:
        raise QLAssetError("columns debe ser > 0")
    rows = math.ceil(len(frames) / columns)
    cell_w = max(frame.width for frame in frames)
    cell_h = max(frame.height for frame in frames)
    sheet_width = columns * cell_w + (columns - 1) * separator
    sheet_height = rows * cell_h + (rows - 1) * separator
    sheet = Image.new("RGBA", (sheet_width, sheet_height), (0, 0, 0, 0))
    if separator:
        black = (0, 0, 0, 255)
        for column in range(1, columns):
            x = column * cell_w + (column - 1) * separator
            sheet.paste(black, (x, 0, x + separator, sheet_height))
        for row in range(1, rows):
            y = row * cell_h + (row - 1) * separator
            sheet.paste(black, (0, y, sheet_width, y + separator))
    for index, frame in enumerate(frames):
        row, column = divmod(index, columns)
        x, y = column * (cell_w + separator), row * (cell_h + separator)
        sheet.alpha_composite(frame.convert("RGBA"), (x, y))
    metadata = {
        "kind": "animation",
        "frames": len(frames),
        "grid": {"columns": columns, "rows": rows, "separator": separator, "output_separator": separator},
    }
    return sheet, metadata


def import_images(
    inputs: Sequence[Path],
    destination_root: Path,
    columns: int | None = None,
    separator: int = 1,
) -> list[dict[str, Any]]:
    files: list[tuple[Path, Path]] = []
    for item in inputs:
        item = item.resolve()
        if item.is_dir():
            for path in sorted(item.rglob("*")):
                if path.is_file() and path.suffix.lower() in SUPPORTED_IMAGE_SUFFIXES:
                    files.append((path, path.relative_to(item)))
        elif item.is_file() and item.suffix.lower() in SUPPORTED_IMAGE_SUFFIXES:
            files.append((item, Path(item.stem + ".png")))
        else:
            raise QLAssetError(f"Entrada no válida o formato no soportado: {item}")

    results: list[dict[str, Any]] = []
    for source, relative in files:
        relative = relative.with_suffix(".png")
        destination = destination_root / relative
        with Image.open(source) as opened:
            frames = [frame.convert("RGBA").copy() for frame in ImageSequence.Iterator(opened)]
        if len(frames) > 1:
            image, metadata = _compose_animation_sheet(frames, columns, separator)
            sidecar = destination.with_suffix(".asset.json")
            sidecar.parent.mkdir(parents=True, exist_ok=True)
            sidecar.write_text(json.dumps(metadata, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        else:
            image = frames[0]
            metadata = {"kind": "static", "frames": 1}
        atomic_save_png(image, destination)
        results.append({"source": str(source), "output": str(destination), **metadata})
    return results
