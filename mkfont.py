"""Erzeugt font.h aus der freien Schrift Terminus (SIL OFL) in CP437-Reihenfolge."""
import gzip,struct,sys
d=gzip.open('/usr/share/consolefonts/Uni2-Terminus16.psf.gz').read()
m=[]
if d[:4]==b'\x72\xb5\x4a\x86':
    _,h,fl,n,sz,H,W=struct.unpack('<7I',d[4:32]);g=[d[h+i*sz:h+(i+1)*sz] for i in range(n)]
    t=d[h+n*sz:];ent=t.split(b'\xff')[:n];tab={}
    for i,e in enumerate(ent):
        for ch in e.split(b'\xfe')[0].decode('utf8'):tab.setdefault(ord(ch),i)
else:
    mode,sz=d[2],d[3];n=512 if mode&1 else 256;g=[d[4+i*sz:4+(i+1)*sz] for i in range(n)]
    tab={};p=4+n*sz
    for i in range(n):
        seq=False
        while True:
            v=struct.unpack_from('<H',d,p)[0];p+=2
            if v==0xffff:break
            if v==0xfffe:seq=True
            if not seq:tab.setdefault(v,i)
cp=[ord(c) for c in ' ☺☻♥♦♣♠•◘○◙♂♀♪♫☼►◄↕‼¶§▬↨↑↓→←∟↔▲▼']+[ord(bytes([i]).decode('cp437')) for i in range(32,256)]
# Blockzeichen, die Terminus hier nicht mitbringt
B={0x2580:[255]*8+[0]*8,0x2584:[0]*8+[255]*8,0x258c:[0xF0]*16,0x2590:[0x0F]*16,0x2593:[0xDD,0x77]*8,0x7f:[0,0,0,0,0x10,0x38,0x6C,0xC6,0xC6,0xFE,0,0,0,0,0,0]}
for c,r in B.items():
    if c not in tab:tab[c]=len(g);g.append(bytes(r))
miss=[c for c in cp[32:] if c not in tab]
print('fehlende Zeichen:',[hex(x) for x in miss],file=sys.stderr)
with open(sys.argv[1],'w') as f:
    f.write('static const u8 font8x16[256][16]={\n')
    for i,c in enumerate(cp):
        b=g[tab[c]] if c in tab else (g[tab[63]] if i>127 else bytes(16))
        f.write('{'+','.join(map(str,b[:16]))+'},\n')
    f.write('};\nconst u16 cp437[128]={'+','.join(map(str,cp[128:]))+'};\n')
