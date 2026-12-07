"""Hojas unicas de graficos: cuadricula de celdas de tamano fijo separadas por lineas negras de 1 px (tambien el borde superior/izquierdo).
Celda (c,r) -> origen del contenido en x = 1 + c*(cw+1), y = 1 + r*(ch+1). Fondo de celda transparente (alfa 0), separadores opacos negros.
hoja(items, cols, cw, ch) -> (Canvas, lista de dicts con x,y,w,h). items: lista de (nombre, Canvas, meta_dict)."""
import json, os
from sc_png import Canvas

def hoja(items, cols, cw=None, ch=None, minimo_celda=(1, 1)):
    cw = cw or max([c.w for _, c, _ in items] + [minimo_celda[0]])
    ch = ch or max([c.h for _, c, _ in items] + [minimo_celda[1]])
    rows = (len(items) + cols - 1) // cols
    W = 1 + cols * (cw + 1); H = 1 + rows * (ch + 1)
    S = Canvas(W, H, (0, 0, 0, 0))
    black = (0, 0, 0, 255)
    for x in range(W):
        for r in range(rows + 1): S.set(x, r * (ch + 1), black)
    for y in range(H):
        for c in range(cols + 1): S.set(c * (cw + 1), y, black)
    out = []
    for i, (nombre, cv, meta) in enumerate(items):
        c, r = i % cols, i // cols
        x, y = 1 + c * (cw + 1), 1 + r * (ch + 1)
        S.blit(cv, x, y)
        d = dict(id=i, nombre=nombre, col=c, fila=r, x=x, y=y, w=cv.w, h=cv.h)
        d.update(meta or {})
        out.append(d)
    return S, dict(celda_w=cw, celda_h=ch, separador=1, columnas=cols, filas=rows, ancho=W, alto=H), out

def guardar(png_path, json_path, items, cols, descripcion, extra=None, cw=None, ch=None):
    S, geo, out = hoja(items, cols, cw, ch)
    os.makedirs(os.path.dirname(png_path), exist_ok=True); os.makedirs(os.path.dirname(json_path), exist_ok=True)
    S.save(png_path)
    d = dict(descripcion=descripcion, png=os.path.basename(png_path), **geo)
    if extra: d.update(extra)
    d['items'] = out
    json.dump(d, open(json_path, 'w'), indent=1, ensure_ascii=False)
    return geo
