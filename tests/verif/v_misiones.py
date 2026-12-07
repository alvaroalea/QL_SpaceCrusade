import json,re,sys
bad=0
for n in range(1,13):
    d=json.load(open('analisis/spacecrusade/assets/json/misiones/mision_%02d.json'%n))
    t=open('src/data/mision_%02d.c'%n).read()
    def arr(name):
        m=re.search(r'%s\[\d+\] = \{(.*?)\};'%name,t,re.S); return bytes(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',m.group(1)))
    c=arr('sc_m%02d_celdas'%n); cab=arr('sc_m%02d_cabecera'%n); e=arr('sc_m%02d_entidades'%n)
    ok=(list(c)==d['mapa_tiles_40x40'] and cab==bytes.fromhex(d['cabecera_A745_119B']) and e==b''.join(bytes.fromhex(x['raw']) for x in d['entidades_A9A2']))
    # tambien contra el .bin crudo de la mision si existe
    print(n,'OK' if ok else 'DIFIERE',len(c),len(cab),len(e)//15); bad+=not ok
sys.exit(bad)
