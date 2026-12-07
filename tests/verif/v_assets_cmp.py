import json,sys
from PIL import Image
def dec(path):
    d=open(path,'rb').read(); px={}
    for y in range(256):
        for xw in range(64):
            e,o=d[y*128+xw*2],d[y*128+xw*2+1]
            for k in range(4):
                s=2*(3-k); px[(xw*4+k,y)]=((o>>(s+1)&1)*255,(e>>(s+1)&1)*255,(o>>s&1)*255)
    return px
names=[i['nombre'] for i in json.load(open('assets/build/tiles.json'))['imagenes']]
for m in (0,1,2):
    px=dec('build/test/verif/tiles_%d.scr'%m); bad=[]
    for k,nm in enumerate(names):
        im=Image.open('assets/QL-PNG/QL8/%s.png'%nm).convert('RGBA'); x0=(k%12)*20;y0=(k//12)*24
        d=sum(1 for y in range(21) for x in range(16) if im.getpixel((x,y))[3]>0 and px[(x0+x,y0+y)]!=im.getpixel((x,y))[:3])
        if d: bad.append((nm,d))
    print('modo',m,'tiles con pixeles distintos al PNG:',len(bad),'de',len(names),bad[:3])
