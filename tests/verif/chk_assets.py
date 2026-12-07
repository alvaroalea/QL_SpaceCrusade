import struct,sys,collections
def pk(path):
    d=open(path,'rb').read(); assert d[:4]==b'QLBD'
    n=struct.unpack('>H',d[4:6])[0]; out=[]
    for i in range(n):
        k,_,off,ln=struct.unpack('>HHII',d[8+i*12:20+i*12]); q=d[off:off+ln]
        assert q[:4]==b'QLA1',(path,k)
        tc,fl,w,h,st,mode=struct.unpack('>HHHHHB',q[4:15]); bs,bm=struct.unpack('>II',q[20:28])
        out.append((k,w,h,st,fl,bs,bm,ln,tc))
    return out
for p in sys.argv[1:]:
    r=pk(p); c=collections.Counter((w,h,st,fl&1,ln==tc+bs+bm) for k,w,h,st,fl,bs,bm,ln,tc in r)
    print(p,len(r),dict(c))
