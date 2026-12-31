"""ISO-Dateien von USB-Sticks mit FAT16, FAT32 und exFAT übernehmen, auch zerstückelt und in Unterordnern.
Aufruf: fat_test.py   benötigt /tmp/testos.iso (mktestos.sh), /tmp/apict.iso (apicguest/build.sh), mtools, dosfstools, exfatprogs"""
from h import Q;import subprocess,os,struct,time,sys,re
bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
sh=lambda *a,**k:subprocess.run(a,check=True,capture_output=True,text=True,**k).stdout
A=open('/tmp/testos.iso','rb').read();B=open('/tmp/apict.iso','rb').read();P='/tmp/fatt-';E={**os.environ,'MTOOLS_SKIP_CHECK':'1'}
# FAT32 in einer MBR-Partition, große Datei zerstückelt in einem Unterordner mit langem Namen
f=P+'32.img';open(f,'wb').truncate(300<<20);off=1<<20;subprocess.run(['sfdisk','-q',f],input='2048,,0c\n',text=True,check=True)
sh('mkfs.vfat','-F','32','-s','8','--offset','2048',f,str((300-1)*1024));im=f'{f}@@{off}'
open(P+'fill','wb').write(os.urandom(300000));sh('mmd','-i',im,'::/Betriebssysteme und Werkzeuge','::/Betriebssysteme und Werkzeuge/Linux',env=E)
for i in range(160):sh('mcopy','-i',im,P+'fill',f'::/f{i}',env=E)
sh('mdel','-i',im,*[f'::/f{i}' for i in range(0,160,2)],env=E)
sh('mcopy','-i',im,'/tmp/testos.iso','::/Betriebssysteme und Werkzeuge/Linux/Ein Testsystem mit sehr langem Namen 24.04 LTS.iso',env=E);sh('mcopy','-i',im,P+'fill','::/kaputt.iso',env=E)
# FAT16 ohne Partitionstabelle, kurzer Name
g=P+'16.img';open(g,'wb').truncate(64<<20);sh('mkfs.vfat','-F','16',g);sh('mcopy','-i',g,'/tmp/apict.iso','::/KLEIN.ISO',env=E)
# exFAT: mkfs aus exfatprogs, Einträge von Hand, danach mit fsck geprüft
x=P+'ex.img';open(x,'wb').truncate(200<<20);sh('mkfs.exfat','-c','32K',x);d=bytearray(open(x,'rb').read())
u=lambda o,n=4:int.from_bytes(d[o:o+n],'little');ss=1<<d[108];cs=ss<<d[109];fat=u(80)*ss;heap=u(88)*ss;root=u(96);cl=lambda c:heap+(c-2)*cs
r=cl(root);bmc=next(u(r+i+20) for i in range(0,cs,32) if d[r+i]==0x81);bm=cl(bmc);use=lambda c:d.__setitem__(bm+(c-2)//8,d[bm+(c-2)//8]|1<<(c-2)%8)
upc=next((u(r+i+20),u(r+i+24,8)) for i in range(0,cs,32) if d[r+i]==0x82);t=d[cl(upc[0]):cl(upc[0])+upc[1]]
up={};c=0;i=0                                        # Großbuchstabentabelle von exFAT
while i<len(t):
    w=t[i]|t[i+1]<<8;i+=2
    if w==0xFFFF and i<len(t):c+=t[i]|t[i+1]<<8;i+=2
    else:up[c]=w;c+=1
free=max(c for c in range(2,2+u(92)) if d[bm+(c-2)//8]>>((c-2)%8)&1)+1
def chk(b,skip=()):
    s=0
    for i,v in enumerate(b):
        if i not in skip:s=((s<<15|s>>1)+v)&0xFFFF
    return s
def ent(name,first,size,flat,dirr=False):
    n=name.encode('utf-16le');h=0
    for ch in name:
        w=up.get(ord(ch),ord(ch))
        for v in(w&255,w>>8):h=((h<<15|h>>1)+v)&0xFFFF
    k=(len(name)+14)//15;b=bytearray(32*(2+k));b[0]=0x85;b[1]=1+k;b[4]=0x10 if dirr else 0x20;tm=(2026-1980)<<25|12<<21|26<<16
    for o in(8,12,16):struct.pack_into('<I',b,o,tm)
    b[32]=0xC0;b[33]=3 if flat else 1;b[35]=len(name);struct.pack_into('<HHQII Q'.replace(' ',''),b,36,h,0,size,0,first,size)
    for j in range(k):b[64+j*32]=0xC1;p=n[j*30:j*30+30];b[66+j*32:66+j*32+len(p)]=p
    struct.pack_into('<H',b,2,chk(b,(2,3)));return bytes(b)
def put(data,cls,flat):
    for i,c in enumerate(cls):
        d[cl(c):cl(c)+len(data[i*cs:i*cs+cs])]=data[i*cs:i*cs+cs];use(c)
        if not flat:struct.pack_into('<I',d,fat+c*4,cls[i+1] if i+1<len(cls) else 0xFFFFFFFF)
nA=(len(A)+cs-1)//cs;nB=(len(B)+cs-1)//cs;ca=[free+1+i for i in range(nA)];cb=[free+1+nA+i*3 for i in range(nB)];put(A,ca,True);put(B,cb,False)
sub=ent('Zerstückelt.iso',cb[0],len(B),False);use(free);d[cl(free):cl(free)+cs]=sub+bytes(cs-len(sub))
e=next(i for i in range(0,cs,32) if d[r+i]==0);new=ent('Am Stück gespeichert.ISO',ca[0],len(A),True)+ent('Ordner',free,cs,True,True);d[r+e:r+e+len(new)]=new;open(x,'wb').write(d)
z=subprocess.run(['fsck.exfat','-n',x],capture_output=True,text=True);ck('exFAT-Testabbild ist laut fsck.exfat in Ordnung',z.returncode==0) or print(z.stdout,z.stderr)
# ---- Host
disk=P+'host.img';open(disk,'wb').truncate(3<<30);D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2','-device','qemu-xhci,id=x']
S=[y for i,p in enumerate((f,g,x)) for y in('-drive',f'file={p},format=raw,if=none,id=s{i},readonly=on','-device',f'usb-storage,bus=x.0,drive=s{i}')]
def menu(q,n):
    for _ in range(12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
q=Q('fat-i',*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0');menu(q,2);q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
q=Q('fat-r',*D,*S);menu(q,1);q.wait('N Neu',50);q.send('i');ck('vier ISO-Dateien gefunden',q.wait(r'(?s)(Datei.*){4}',30));time.sleep(.5);s=q.text();print('\n'.join(l for l in s.split('\n') if 'Datei ' in l));ck('kaputte ISO wird nicht angeboten','kaputt' not in s)
for i in range(4):q.send([b'\x1b[B']*8,.05);[q.send([b'\x1b[A'],.1) for _ in range(3-i)];q.send('\r');ck(f'Datei {i+1} übernommen',q.wait('Fertig',90));q.send('\r');time.sleep(1);q.send([b'\x1b[A']*8,.05)
print(q.text());q.send('\x1b');q.wait('N Neu',5);time.sleep(.5);q.kill();h=open(disk,'rb').read();n=[0,0]
for o in range(135168*512,len(h),1<<20):
    for i,t in enumerate((A,B)):
        l=len(t)//2048*2048
        if h[o:o+4096+32768]==t[:4096+32768] and h[o:o+l]==t[:l]:n[i]+=1
ck(f'Inhalte im Datenspeicher stimmen Byte für Byte {n}',n==[2,2]);
# ---- NTFS, Abbilder aus ntfs_test.py: gewöhnlicher Stick und einer mit komprimierter Datei
S=[y for i,p in enumerate(('/tmp/ntfst-a.img','/tmp/ntfst-c.img')) for y in('-drive',f'file={p},format=raw,if=none,id=s{i},readonly=on','-device',f'usb-storage,bus=x.0,drive=s{i}')]
q=Q('fat-n',*D,*S);menu(q,1);q.wait('N Neu',50);q.send('i');ck('NTFS: vier ISO-Dateien gefunden',q.wait(r'(?s)(Datei.*){4}',30));time.sleep(.5);t=q.text();print(t);ck('NTFS: Umlaute und Hinweis zur komprimierten Datei','Übungen' in t and 'komprimiert.iso übersprungen: komprimiert' in t);q.shot('/tmp/ntfs-isos.png')
q.send([b'\x1b[B']*8,.05);z=[l for l in t.split('\n') if 'Datei ' in l];k=next(i for i,l in enumerate(z) if 'Testsystem' in l);[q.send([b'\x1b[A'],.1) for _ in range(3-k)];q.send('\r');ck('NTFS: Datei übernommen',q.wait('Fertig',90));q.send('\r');time.sleep(1);q.kill()
h=open(disk,'rb').read();l=len(A)//2048*2048;ck('NTFS: Inhalt stimmt Byte für Byte',sum(h[o:o+36864]==A[:36864] and h[o:o+l]==A[:l] for o in range(135168*512,len(h),1<<20))==3);print('Fehler:',bad);sys.exit(bad>0)
