"""VMs als OVA ausgeben und einlesen: Gegenprobe mit qemu-img, tarfile und hashlib, fremde und beschädigte Dateien, Sperren, Abbrüche.
Aufruf: ova_test.py [e1000 | e1000e | igb]   (braucht qemu-img)"""
import sys;dev=(sys.argv+['e1000'])[1];sys.argv=['ova_test.py',dev+'-ova'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")];exec(src)
import zlib,tarfile,io,tempfile,shutil,xml.etree.ElementTree as ET
T=tempfile.mkdtemp(dir='/tmp')
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda op,i,**k:req('POST',f'/api/vm?op={op}&i={i}'+''.join(f'&{a}={b}' for a,b in k.items()),b'')
st=lambda:json.loads(req('GET','/api/state')[1])
BASE=135168*512
def super_():
    best=None
    with open(disk,'rb') as f:
        for j in(0,1):
            f.seek(BASE+j*4096);b=f.read(4096)
            if b[:8]==b'KVSTORE1' and (best is None or struct.unpack_from('<I',b,28)[0]>struct.unpack_from('<I',best,28)[0]):best=b
    return best
def lage(n,k=0):                                # Lage der ersten (k=0) oder zweiten Festplatte im Abbild.
    b=super_();DSK=2572 if k else 32                # Stelle von dsk[] in struct super
    for j in range(16):
        if b[32+j*64] and b[32+j*64+24:32+j*64+56].split(b'\0')[0].decode()==n:a,l=struct.unpack_from('<QQ',b,DSK+j*64+8);return BASE+a*512,l*512
def lies(n,k=0):
    a,l=lage(n,k)
    with open(disk,'rb') as f:f.seek(a);return f.read(l)
def schreib(n,d,at=0,k=0):
    a,l=lage(n,k)
    with open(disk,'r+b') as f:f.seek(a+at);f.write(d)
def fertig(n,t=120):return until(lambda:(v:=vm(n)) and v['prep']<0,t)
def neu(n,mem,d,**k):
    r=req('POST',f'/api/new?name={n}&mem={mem}&disk={d}'+''.join(f'&{a}={b}' for a,b in k.items()),b'');i=json.loads(r[1])['i'];fertig(n);return i
def ein(n,b,t=120,**k):return req('POST',f'/api/import?name={n}'+''.join(f'&{a}={c}' for a,c in k.items()),b,t=t)
def bereit(i,t=120):return until(lambda:st().get('ova',{}).get('pct')==100,t)
def raus(i):
    r=do('ova',i)
    if json.loads(r[1])['text']:return r
    bereit(i);return req('GET',f'/api/export?i={i}&ova=1',t=200)
def raw(b,n='x'):                                 # qemu-img liest die VMDK
    p=f'{T}/{n}.vmdk';open(p,'wb').write(b);r=subprocess.run(['qemu-img','convert','-f','vmdk','-O','raw',p,p+'.raw'],capture_output=True,text=True);return (open(p+'.raw','rb').read() if not r.returncode else b'',r.stderr)
def so(d,**k):                                   # qemu-img schreibt eine VMDK
    open(T+'/s.raw','wb').write(d);subprocess.run(['qemu-img','convert','-f','raw','-O','vmdk','-o','subformat='+k.get('f','streamOptimized'),T+'/s.raw',T+'/s.vmdk'],check=True);return open(T+'/s.vmdk','rb').read()
def vmw(d,mix=False,cap=None,bad=None,g=128):     # VMDK in der Anordnung von VMware, auf Wunsch mit gemischter Reihenfolge und eingebauten Fehlern
    cap=cap or len(d)//512;h=lambda gd:struct.pack('<4sIIQQQQIQQQB4sH433x',b'KDMV',3,0x30001,cap,g,1,20,512,0,gd,128,0,b'\n \r\n',1);o=bytearray(h(2**64-1)+b'# Disk DescriptorFile\n'.ljust(127*512,b'\0'))
    n=len(d)//(g*512)+(len(d)%(g*512)>0);ix=list(range(n));mix and random.Random(3).shuffle(ix);gds=[0]*((n+511)//512);tab={}
    pad=lambda b:b+bytes(-len(b)%512);mk=lambda v,t:struct.pack('<QII496x',v,0,t)
    for c,j in enumerate(ix):
        s=d[j*g*512:(j+1)*g*512]
        if any(s):z=zlib.compress(s,c%10);lba=j*g;z,lba=bad(c,z,lba) if bad else (z,lba);tab[j]=len(o)//512;o+=pad(struct.pack('<QI',lba,len(z))+z)
        if not mix and (c%512==511 or c==n-1):
            t=[tab.get(k,0) for k in range(c//512*512,c//512*512+512)];o+=mk(4,1);gds[c//512]=len(o)//512;o+=struct.pack('<512I',*t)
    e=pad(struct.pack(f'<{len(gds)}I',*gds));o+=mk(len(e)//512,2);p=len(o)//512;o+=e+mk(1,3)+h(p)+bytes(512);return bytes(o)
def ovf(disks,mem='1024',un='byte * 2^20',cpu=2,ctl=(20,'AHCI'),efi=False,nic=1,extra='',ns=True,files=None):
    f=''.join(f'<ovf:File ovf:href="{n}" ovf:id="file{k}"{x}/>' for k,(n,c,x) in enumerate(disks));d=''.join(f'<Disk ovf:capacity="{c}" ovf:diskId="vmdisk{k}" ovf:fileRef="file{k}"/>' for k,(n,c,x) in enumerate(disks))
    it=lambda t,i,**k:'<Item>'+''.join(f'<rasd:{a}>{b}</rasd:{a}>' for a,b in sorted({**k,'InstanceID':i,'ResourceType':t,'ElementName':'<x>'.replace('<','&lt;')}.items()))+'</Item>'
    return ('<?xml version="1.0"?>\n<!-- <Item> --><Envelope xmlns="http://schemas.dmtf.org/ovf/envelope/1" xmlns:ovf="http://schemas.dmtf.org/ovf/envelope/1" xmlns:rasd="r" xmlns:vmw="v"><References>'+f+'</References><DiskSection><Info/>'+d+'</DiskSection><VirtualSystem ovf:id="vm"><Name>n</Name><VirtualHardwareSection>'
      +it(3,1,VirtualQuantity=cpu)+it(4,2,VirtualQuantity=mem,AllocationUnits=un)+it(ctl[0],3,ResourceSubType=ctl[1])+it(15,9,Parent=3)+''.join(it(17,20+k,Parent=3,HostResource=f'ovf:/disk/vmdisk{k}') for k in range(len(disks)))+''.join(it(10,40+k,Connection='VM Network') for k in range(nic))
      +(f'<vmw:Config ovf:required="false" vmw:key="firmware" vmw:value="efi"/>' if efi else '')+extra+'</VirtualHardwareSection></VirtualSystem></Envelope>').encode()
def ar(l,fmt=tarfile.USTAR_FORMAT):
    b=io.BytesIO();t=tarfile.open(fileobj=b,mode='w',format=fmt)
    for n,d in l:i=tarfile.TarInfo(n);i.size=len(d);t.addfile(i,io.BytesIO(d))
    t.close();return b.getvalue()
def mf(l,a='SHA1'):return ''.join(f'{a}({n})= {hashlib.new(a.lower(),d).hexdigest()}\r\n' for n,d in l).encode()
R=random.Random(5)
def inhalt(mb):                                   # Text, Zufall, leere Bereiche und einzelne Sektoren
    d=bytearray(mb<<20);t=open('../README.md','rb').read()*30
    for k in range(0,len(d)-(4<<20),8<<20):a=k+R.randrange(0,1<<20,512);n=R.randrange(1<<19,2<<20,512);d[a:a+n]=(R.randbytes(n) if k>>20&8 else (t[k%99999:]+t)[:n])
    d[:512]=b'KOPF'*128;d[-512:]=b'ENDE'*128;return bytes(d)
m=neu('muell',128,600,guest=1);a,l=lage('muell')
with open(disk,'r+b') as f:f.seek(a);[f.write(b'\xA5'*1048576) for _ in range(l>>20)]
frei0=st()['dsfree'];do('delete',m)
i=neu('quelle',1024,101,guest=1,dev=0,uefi=1,vcpu=(KERNE:=min(2,st()['cores'])));r=do('disk2',i,to=67);fertig('quelle');do('net2',i,to=0);d1=inhalt(101);d2=inhalt(67);schreib('quelle',d1);schreib('quelle',d2,k=1)
ck('Schreiben im Abbild trifft beide Platten',lies('quelle')==d1 and lies('quelle',1)==d2)
# ---- Ausgeben
frei1=st()['dsfree']
r=do('ova',i);ck('Export beginnt',not json.loads(r[1])['text']);ck('VM ist währenddessen gesperrt',do('start',i)[0]==409 and do('delete',i)[0]==409 and do('backup',i)[0]==409)
ck('fertig vorbereitet',bereit(i));ck('andere VM kann nicht mit ihm verwechselt werden',req('GET',f'/api/export?i={i+1}&ova=1')[0]!=200)
g=st()['ova']['size'];r=req('GET',f'/api/export?i={i}&ova=1',t=200);b=r[1];ck(f'Länge stand vorher fest ({len(b)>>20} MB)',r[0]==200 and len(b)==g)
open(T+'/a.ova','wb').write(b);t=tarfile.open(T+'/a.ova');N=t.getnames();F={n:t.extractfile(n).read() for n in N};ck('tar liest das Archiv, die Beschreibung steht vorn',N==['quelle.ovf','quelle.mf','quelle-disk1.vmdk','quelle-disk2.vmdk'])
ck('Prüfsummen stimmen',len(l:=re.findall(r'SHA256\((.*?)\)= (\w+)\n',F['quelle.mf'].decode()))==3 and all(hashlib.sha256(F[n]).hexdigest()==h for n,h in l))
ox=ET.fromstring(F['quelle.ovf']);tx=F['quelle.ovf'].decode();ck('Beschreibung ist gültiges XML mit allen Angaben',tx.count('<Item>')==7 and 'vmw:value="efi"' in tx and '<rasd:VirtualQuantity>1024<' in tx and f'<rasd:VirtualQuantity>{KERNE}<' in tx and f'ovf:capacity="{101<<20}"' in tx and all(f'ovf:size="{len(F[n])}"' in tx for n in N[2:]))
x,y=raw(F['quelle-disk1.vmdk'],'1'),raw(F['quelle-disk2.vmdk'],'2');ck('qemu-img liest beide Platten Byte für Byte gleich'+x[1][:200],x[0]==d1 and y[0]==d2)
ck('nach dem Abholen ist die VM wieder frei',until(lambda:'ova' not in st(),5) and req('GET',f'/api/export?i={i}&ova=1')[0]==409)
c=subprocess.run(['qemu-img','check',T+'/1.vmdk'],capture_output=True,text=True);ck('qemu-img check findet nichts',c.returncode in(0,63));print('      ',c.stdout.strip()[:200],c.stderr.strip()[:200])
# ---- eigene Datei wieder einlesen
def drin(n,b,*soll,**k):
    r=ein(n,b,**k);ok=r[0]==200 and fertig(n)
    if not ok:print('      ',r[:2]);return False
    ist=[lies(n,j) for j in range(len(soll))];return all(z[:len(s)]==s and not any(z[len(s):]) for z,s in zip(ist,soll))
ck('Rundreise: beide Platten sind gleich',drin('rund',b,d1,d2));u=vm('rund');ck('Rundreise: RAM, Prozessoren, UEFI, zweite Karte',u['mem']==1024 and u['vcpu']==KERNE and u['uefi']==1 and u['net2']>=0 and u['fw']==3);do('delete',u['i'])
def weg(n):
    v=vm(n);v and do('delete',v['i']);return not vm(n)
# ---- fremde Dateien
e1=inhalt(40);D=[('platte.vmdk',40<<20,'')]
for n,z in(('qemu-img',so(e1)),('VMware',vmw(e1)),('gemischte Reihenfolge',vmw(e1,mix=True)),('kleine Stücke',vmw(e1,g=16)),('große Stücke',vmw(e1,g=256,mix=True))):ck(f'VMDK von {n}',drin('f',ar([('x.ovf',ovf(D)),('platte.vmdk',z)]),e1));weg('f')
z=vmw(e1);o=ovf(D);l=[('x.ovf',o),('platte.vmdk',z)]
ck('Prüfsummen SHA-1 am Ende (wie VirtualBox)',drin('f',ar(l+[('x.mf',mf(l))]),e1));weg('f')
ck('Prüfsummen SHA-256 vorn (wie ESXi)',drin('f',ar([l[0],('x.mf',mf(l,'SHA256')),l[1]]),e1));weg('f')
lang='ein-sehr-langer-name-'*7+'.vmdk'
for n,f in(('GNU',tarfile.GNU_FORMAT),('pax',tarfile.PAX_FORMAT)):ck(f'langer Name im tar-Format {n}',drin('f',ar([('ordner/x.ovf',ovf([(lang,40<<20,'')])),('ordner/'+lang,z)],f),e1));weg('f')
ck('IDE wird erkannt, 4 GB RAM in GigaBytes, 1 Karte',drin('f',ar([('x.ovf',ovf(D,mem=4,un='GigaBytes',ctl=(5,'PIIX4'),cpu=1)),l[1]]),e1) and (u:=vm('f'))['fw']==2 and u['mem']==4096 and u['vcpu']==1 and not u['uefi'] and u['net2']<0);weg('f')
ck('Geräteart lässt sich vorgeben',drin('f',ar(l),e1,dev=1) and vm('f')['fw']==1);weg('f')
ck('Platte mit ungerader Größe, Rest ist leer',drin('f',ar([('x.ovf',ovf([('platte.vmdk',(40<<20)-512*77,'')])),('platte.vmdk',vmw(e1[:-512*77]))]),e1[:-512*77]));weg('f')
ck('leere Platte und ISO daneben',drin('f',ar([('x.ovf',ovf(D)),('cd.iso',b'x'*70000),('platte.vmdk',vmw(bytes(40<<20)))]),bytes(40<<20)));weg('f')
ck('VM ohne Festplatte',ein('f',ar([('x.ovf',ovf([]))]))[0]==200 and vm('f')['disk']==0);weg('f')
# ---- was nicht passt oder beschädigt ist
F0=st()['dsfree']
def nein(n,b,wort,**k):
    r=ein('schlecht',b,**k);t=json.loads(r[1])['text'] if r[0]==409 else str(r[:2]);ck(f'abgelehnt: {n}',r[0]==409 and wort in t and until(lambda:not vm('schlecht') and st()['dsfree']==F0,10)) or print('       ',t[:200])
B='beschädigt'
nein('Archiv ohne VM',ar([('a.txt',b'x'*9000)]),'keine VM');nein('Platte vor der Beschreibung',ar(l[::-1]),'nicht am Anfang');nein('fehlende Platte',ar(l[:1]),'fehlt eine')
nein('drei Platten',ar([('x.ovf',ovf([(f'{k}.vmdk',40<<20,'') for k in range(3)]))]),'zwei Festplatten');nein('zwei VMs',ar([('x.ovf',o.replace(b'</Envelope>',b'<VirtualSystem ovf:id="b"/></Envelope>')),l[1]]),'mehrere VMs')
nein('gepackte Platte',ar([('x.ovf',ovf([('platte.vmdk',40<<20,' ovf:compression="gzip"')])),l[1]]),'zusätzlich gepackt');nein('monolithicSparse',ar([l[0],('platte.vmdk',so(e1,f='monolithicSparse'))]),'liest KernVisor nicht')
nein('Platte größer als angegeben',ar([('x.ovf',ovf([('platte.vmdk',20<<20,'')])),l[1]]),'größer als in der');nein('3 TB',ar([('x.ovf',ovf([('platte.vmdk',3<<40,'')])),l[1]]),'2 TB');nein('kein Platz',ar([('x.ovf',ovf([('platte.vmdk',1<<40,'')])),l[1]]),'Platz')
nein('Zahlen ohne Sinn',ar([('x.ovf',ovf([('platte.vmdk','9'*40,'')])),l[1]]),'gültige Größe');nein('kein XML',ar([('x.ovf',b'\0'*999),l[1]]),B);nein('XML bricht ab',ar([('x.ovf',o[:len(o)//2]),l[1]]),'')
nein('falsche Prüfsumme',ar([l[0],('x.mf',mf([l[0],('platte.vmdk',b'anders')])),l[1]]),'Prüfsumme')
def kaputt(j,w):return lambda c,z,lba:((z[:40]+bytes([z[40]^1])+z[41:] if w=='bit' else z[:-9] if w=='kurz' else zlib.compress(bytes(70000)) if w=='bombe' else z),(lba+(1<<40) if w=='weit' else lba+1 if w=='schief' else 40*2048 if w=='ende' else lba)) if c==j else (z,lba)
for n,w in(('Bitfehler','bit'),('zu kurzes Stück','kurz'),('Stück entpackt zu groß','bombe'),('Stück weit außerhalb','weit'),('Stück schief','schief'),('Stück hinter dem Ende','ende')):nein(n,ar([l[0],('platte.vmdk',vmw(e1,bad=kaputt(3,w)))]),B)
A=ar(l)
for k in(700,3000,60000,len(z)//2):nein(f'bricht nach {k} Bytes ab',A[:k],'')
zz=bytearray(A);zz[300]^=1;nein('Archivkopf verändert',bytes(zz),'')
h=random.Random(9);n=0
for k in range(60):                              # zufällige Schäden: nie Absturz, nie eine unbemerkt falsche Platte
    y=bytearray(A);p=h.choice([h.randrange(512,4096),h.randrange(4096,9000),h.randrange(len(A))]);w=h.choice([1,2,8]);y[p:p+w]=h.randbytes(w);r=ein('schlecht',bytes(y));n+=r[0]==409
    if r[0]==200:fertig('schlecht')
    u=vm('schlecht');u and do('delete',u['i'])
ck(f'60 zufällig beschädigte Dateien überstanden ({n} abgelehnt)',n>10 and st()['dsfree']==F0)
s=socket.create_connection(('127.0.0.1',P));cx=ssl._create_unverified_context().wrap_socket(s);cx.sendall(f'POST /api/import?name=schlecht HTTP/1.1\r\nHost: x\r\nCookie: kvsitzung={jar["k"]}\r\nX-KernVisor: 1\r\nContent-Length: {len(A)}\r\n\r\n'.encode()+A[:len(A)//2]);ck('halb übertragen: VM ist in Arbeit',until(lambda:vm('schlecht'),20));cx.close();ck('Verbindung getrennt: nichts bleibt zurück',until(lambda:not vm('schlecht') and st()['dsfree']==F0,30))
# ---- Export abbrechen
do('ova',i);ck('Export lässt sich beenden',do('ovaend',i)[0]==200 and 'ova' not in st())
do('ova',i);bereit(i);s=socket.create_connection(('127.0.0.1',P));cx=ssl._create_unverified_context().wrap_socket(s);cx.sendall(f'GET /api/export?i={i}&ova=1 HTTP/1.1\r\nHost: x\r\nCookie: kvsitzung={jar["k"]}\r\n\r\n'.encode());cx.recv(50000);cx.close();ck('Abbruch beim Herunterladen gibt die VM frei',until(lambda:'ova' not in st(),30))
ck('mitgeliefertes Linux wird nicht als OVA angeboten',(k:=neu('klein',128,20)) is not None and do('ova',k)[0]==409)
do('ova',i);bereit(i);t0=time.time();ck('nicht abgeholt: nach zwei Minuten wieder frei',until(lambda:'ova' not in st(),140) and time.time()-t0>100)
ck('Quelle ist unverändert',lies('quelle')==d1 and lies('quelle',1)==d2)
q.kill();shutil.rmtree(T);print('Fehler:',bad);sys.exit(bad>0)
