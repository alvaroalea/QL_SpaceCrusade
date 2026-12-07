"""ORA (OpenRaster) con capas RGBA, sin depender de GIMP. (El XCF lo escribe lab_rooms.write_xcf, de QL_SCUMM.)
ORA: zip con stack.xml + PNG por capa; GIMP lo abre y lo guarda con capas; es lo que lee `qlgfx manual-desde-ora`.

capas = lista de dicts de ABAJO a ARRIBA: {"nombre": str, "imagen": PIL.Image RGBA, "visible": bool, "opacidad": 0..1}
"""
import io
import zipfile


def escribir_ora(ruta, ancho, alto, capas):
    """Escribe `ruta`.ora (capas de abajo a arriba)."""
    with zipfile.ZipFile(ruta, "w") as z:
        z.writestr("mimetype", "image/openraster", compress_type=zipfile.ZIP_STORED)
        filas = []
        for n, c in enumerate(capas):
            src = "data/capa%02d.png" % n
            b = io.BytesIO()
            c["imagen"].convert("RGBA").save(b, "PNG")
            z.writestr(src, b.getvalue())
            nombre = c["nombre"].replace("&", "&amp;").replace('"', "&quot;").replace("<", "&lt;")
            filas.append('<layer name="%s" src="%s" x="0" y="0" opacity="%.3f" visibility="%s"/>'
                         % (nombre, src, c.get("opacidad", 1.0), "visible" if c.get("visible", True) else "hidden"))
        filas.reverse()                                                   # ORA lista la capa superior primero
        z.writestr("stack.xml", '<?xml version="1.0" encoding="UTF-8"?>\n<image version="0.0.3" w="%d" h="%d"><stack>%s</stack></image>\n'
                   % (ancho, alto, "".join(filas)))


def leer_capa_ora(ruta, nombre):
    """Devuelve la capa `nombre` de un .ora como imagen RGBA, o None."""
    import re
    from PIL import Image
    with zipfile.ZipFile(ruta) as z:
        xml = z.read("stack.xml").decode("utf-8")
        w = int(re.search(r'<image[^>]*\sw="(\d+)"', xml).group(1))
        h = int(re.search(r'<image[^>]*\sh="(\d+)"', xml).group(1))
        for m in re.finditer(r"<layer\b([^>]*)/?>", xml):
            a = dict(re.findall(r'(\w+)="([^"]*)"', m.group(1)))
            if a.get("name", "").replace("&quot;", '"').replace("&amp;", "&") == nombre:
                capa = Image.open(io.BytesIO(z.read(a["src"]))).convert("RGBA")
                lienzo = Image.new("RGBA", (w, h), (0, 0, 0, 0))
                lienzo.alpha_composite(capa, (int(a.get("x", 0)), int(a.get("y", 0))))
                return lienzo
    return None
