#!/usr/bin/env python3
"""scr_sheet.py SALIDA.png fichero.scr ... : junta volcados .scr (32 KB, modo 8) en una hoja de contacto (4 por fila) y guarda tambien cada PNG junto al .scr si se da -e."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scr2png import decode8
from PIL import Image
out = sys.argv[1]; fs = sys.argv[2:]
W = Image.new('RGB', (256 * min(4, len(fs)), 256 * ((len(fs) + 3) // 4)))
for i, f in enumerate(fs):
    W.paste(decode8(open(f, 'rb').read()), ((i % 4) * 256, (i // 4) * 256))
W.save(out)
