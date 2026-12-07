"""Escritura/lectura de ficheros .psg (volcado AY 50 Hz, formato PSG estandar):
cabecera 'PSG' 0x1A + version(0) + 10 bytes a 0; despues, por cada cuadro (1/50 s): pares (registro, valor) y 0xFF fin de cuadro;
0xFE n = n*4 cuadros vacios."""
def psg_write(path, frames):
    """frames: lista de listas [(reg,val),...] (escrituras en orden, una lista por cuadro de 1/50 s)"""
    out = bytearray(b'PSG\x1a' + bytes(12))
    empty = 0
    def flush_empty():
        nonlocal empty
        while empty >= 4:
            n = min(empty // 4, 255); out.extend([0xFE, n]); empty -= n * 4
        while empty: out.append(0xFF); empty -= 1
    for fr in frames:
        if not fr: empty += 1; continue
        flush_empty()
        for r, v in fr: out.extend([r, v])
        out.append(0xFF)
    flush_empty()
    open(path, 'wb').write(out)

def psg_read(path):
    d = open(path, 'rb').read(); i = 16; frames = [[]]
    while i < len(d):
        b = d[i]; i += 1
        if b == 0xFF: frames.append([])
        elif b == 0xFE:
            for _ in range(d[i] * 4): frames.append([])
            i += 1
        else: frames[-1].append((b, d[i])); i += 1
    if not frames[-1]: frames.pop()
    return frames
