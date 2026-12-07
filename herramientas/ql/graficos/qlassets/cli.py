from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Sequence

from .core import (
    QLAssetError,
    convert_project,
    decode_ql_asset,
    encode_project,
    import_images,
    init_project,
    normalize_mode,
    parse_ql_header,
)


def _modes(values: Sequence[str]) -> list[str]:
    if not values or "both" in values:
        return ["ql4", "ql8"]
    return [normalize_mode(value) for value in values]


def _print_results(title: str, results: list[dict]) -> None:
    print(f"{title}: {len(results)}")
    for item in results:
        mode = f" [{item['mode'].upper()}]" if "mode" in item else ""
        source_kind = f" ({item['source_kind']})" if "source_kind" in item else ""
        print(f"  {item.get('asset', item.get('source'))}{mode}{source_kind} -> {item['output']}")


def _add_common_project(parser: argparse.ArgumentParser, *, modes: bool = True) -> None:
    parser.add_argument("--root", type=Path, default=Path.cwd(), help="Raíz del proyecto (por defecto, directorio actual)")
    parser.add_argument("--config", type=Path, help="JSON de configuración; por defecto ROOT/assets.json")
    if modes:
        parser.add_argument("--mode", action="append", choices=["ql4", "ql8", "both"], default=[], help="Modo de salida; repetible (por defecto: both)")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="ql-assets", description="Pipeline PNG -> QL-PNG -> QLA1 para Sinclair QL")
    sub = parser.add_subparsers(dest="command", required=True)

    init = sub.add_parser("init", help="Crear la estructura de carpetas y assets.json")
    init.add_argument("root", type=Path, nargs="?", default=Path.cwd())
    init.add_argument("--force", action="store_true", help="Reemplazar assets.json si existe")

    imp = sub.add_parser("import", help="Convertir imágenes comunes/animadas a PNG RGBA en Original")
    imp.add_argument("inputs", type=Path, nargs="+", help="Archivos o directorios de entrada")
    imp.add_argument("--root", type=Path, default=Path.cwd())
    imp.add_argument("--columns", type=int, help="Columnas para animaciones; por defecto se calcula")
    imp.add_argument("--separator", type=int, default=1, help="Grosor de la línea negra entre celdas")

    convert = sub.add_parser("convert", help="Generar QL-PNG desde Original")
    _add_common_project(convert)

    encode = sub.add_parser("encode", help="Generar QLA1 eligiendo QL-Manual antes que QL-PNG")
    _add_common_project(encode)
    encode.add_argument("--requantize-manual", action="store_true", help="Recuantizar manuales con colores no válidos en vez de fallar")

    build = sub.add_parser("build", help="Ejecutar convert y encode")
    _add_common_project(build)
    build.add_argument("--requantize-manual", action="store_true")

    inspect = sub.add_parser("inspect", help="Validar y mostrar la cabecera de uno o más .ql")
    inspect.add_argument("files", type=Path, nargs="+")
    inspect.add_argument("--json", action="store_true", help="Emitir JSON")

    decode = sub.add_parser("decode", help="Decodificar un .ql a PNG para verificación")
    decode.add_argument("input", type=Path)
    decode.add_argument("output", type=Path)
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        if args.command == "init":
            init_project(args.root.resolve(), args.force)
            print(f"Proyecto inicializado en {args.root.resolve()}")
            return 0
        if args.command == "import":
            root = args.root.resolve()
            results = import_images(args.inputs, root / "Original", args.columns, args.separator)
            _print_results("PNG importados", results)
            return 0
        if args.command == "convert":
            results = convert_project(args.root.resolve(), _modes(args.mode), args.config)
            _print_results("QL-PNG generados", results)
            return 0
        if args.command == "encode":
            results = encode_project(args.root.resolve(), _modes(args.mode), args.config, args.requantize_manual)
            _print_results("Assets QLA1 generados", results)
            return 0
        if args.command == "build":
            root = args.root.resolve()
            modes = _modes(args.mode)
            converted = convert_project(root, modes, args.config)
            encoded = encode_project(root, modes, args.config, args.requantize_manual)
            _print_results("QL-PNG generados", converted)
            _print_results("Assets QLA1 generados", encoded)
            return 0
        if args.command == "inspect":
            values = []
            for path in args.files:
                header = parse_ql_header(path.read_bytes())
                values.append({"file": str(path), **header.__dict__})
            if args.json:
                print(json.dumps(values, indent=2, ensure_ascii=False))
            else:
                for value in values:
                    print(f"{value['file']}: QL{value['mode']} {value['width']}x{value['height']}, stride={value['stride']}, payload={value['payload_size']}, mask={value['mask_size']}, crc32={value['crc32']:08x}")
            return 0
        if args.command == "decode":
            image, header = decode_ql_asset(args.input.read_bytes())
            args.output.parent.mkdir(parents=True, exist_ok=True)
            image.save(args.output, "PNG")
            print(f"Decodificado QL{header.mode} {header.width}x{header.height} -> {args.output}")
            return 0
    except (QLAssetError, OSError, json.JSONDecodeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    return 1


def main_import(argv: Sequence[str] | None = None) -> int:
    return main(["import", *(list(argv) if argv is not None else sys.argv[1:])])


def main_convert(argv: Sequence[str] | None = None) -> int:
    return main(["convert", *(list(argv) if argv is not None else sys.argv[1:])])


def main_encode(argv: Sequence[str] | None = None) -> int:
    return main(["encode", *(list(argv) if argv is not None else sys.argv[1:])])


def main_build(argv: Sequence[str] | None = None) -> int:
    return main(["build", *(list(argv) if argv is not None else sys.argv[1:])])


if __name__ == "__main__":
    raise SystemExit(main())
