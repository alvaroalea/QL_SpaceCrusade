#!/usr/bin/env python3
"""Extrae los textos de la edicion inglesa (ref/Space Crusade - 128k.tzx) igual que sc_extract.py con la espanola:
cadenas bank3:C000..CCE7, mensajes de la barra de estado, informes (bank3:CCE8, comprimido) y briefings (bank3:D12D).
Uso: sc_textos_en.py 'ref/Space Crusade - 128k.tzx' directorio_trabajo salida_textos.json"""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sc_tzx2z80 import construir
from sc_unpack import unpack

tzx, work, out = sys.argv[1:4]
construir(tzx, work)
b3 = open(os.path.join(work, 'bank3.bin'), 'rb').read()
CH = {0x7F: '©', 0x80: 'á', 0x81: 'í', 0x82: 'é', 0x83: 'ó', 0x84: 'ú', 0x85: 'ñ'}
def txt(b): return ''.join(CH.get(c, chr(c)) if c >= 0x20 or c in (0x0d,) else '\\x%02x' % c for c in b).replace('\r', '\n')
def zstrs(lo, hi):
    o = []; cur = bytearray(); st = lo
    for a in range(lo, hi):
        c = b3[a - 0xC000]
        if c == 0:
            if cur: o.append(dict(addr='%04X' % st, texto=txt(cur)))
            cur = bytearray(); st = a + 1
        else: cur.append(c)
    return o
def tabla(data, n):
    offs = [data[2 * i] | data[2 * i + 1] << 8 for i in range(n)]
    return [txt(data[offs[i]: (offs[i + 1] if i + 1 < n else len(data))].rstrip(b'\0')) for i in range(n)]
# Las direcciones difieren de la edicion espanola (textos mas cortos): cadenas C000..CCE7, informes comprimidos en CCE8 y los briefings
# justo detras (en la espanola: CDB6 y CDB6 + 0x45E = D214). Los 22 mensajes de la barra de estado son las cadenas 34..55 (19 B, sin tabla aparte).
INF = 0xCCE8
deb, n = unpack(b3, INF - 0xC000); bri, _ = unpack(b3, INF - 0xC000 + n)
cad = zstrs(0xC000, INF)
msg = [x['texto'].strip(' ').replace('\\x13', '') for x in cad[34:56]]
json.dump(dict(charset='ASCII + 0x7F=(c); 0x0D = salto de linea; edicion inglesa',
               cadenas_bank3_C000_CCE7=cad, mensajes_barra_estado_C568_19B=msg,
               informes_fin_mision_bank3_CDB6_comprimido=tabla(deb, deb[0] // 2), briefings_bank3_D214_comprimido=tabla(bri, bri[0] // 2)),
          open(out, 'w'), indent=1, ensure_ascii=False)
