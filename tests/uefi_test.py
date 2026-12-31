"""VMs mit UEFI-Start: das Testsystem aus mkuefios.sh startet mit OVMF von CD, installiert sich auf eine EFI-Systempartition,
startet von dort, wird neu gestartet und schaltet sich aus. Aufruf: uefi_test.py virtio | ide [RAM in MB] [Prozessoren]"""
import sys;av=sys.argv;mode=av[1];sys.argv=['uefi_test.py','e1000e-uefigast'+mode];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")].replace("uefi='uefi' in v","uefi=False");exec(src)
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
from PIL import Image

MB=int(av[2]) if len(av)>2 else 1024;NV=int(av[3]) if len(av)>3 else 2
b=open('/tmp/uefios.iso','rb').read();ck('ISO hochgeladen',req('POST','/api/iso?name=uefios',b,t=200)[0]==200)
r=req('POST',f'/api/new?name=u&mem={MB}&disk=300&guest=2&compat={int(mode=="ide")}&uefi=1',b'');i=json.loads(r[1])['i'];ck('VM mit UEFI angelegt',vm('u')['uefi']==1)
until(lambda:vm('u')['prep']<0,60);req('POST',f'/api/vm?op=vcpu&to={NV}&i={i}',b'');ck('UEFI bleibt beim Ändern der Prozessoren',vm('u')['uefi']==1)
G={};src=open('../build/linux-source-6.8.0/lib/fonts/font_8x16.c').read();z=bytes(int(x,16) for x in re.findall(r'^\s*0x([0-9a-f]{2}),',src,re.M))
for n in range(32,127):G[z[n*16:n*16+16]]=chr(n)
def bild():
    d=req('GET',f'/api/screen?i={i}&v=9&full=1')[1];w=struct.unpack(f'<{len(d)//2}H',d)
    if w[0]!=2:return None
    im=Image.new('L',(w[1],w[2]));p=6
    for _ in range(w[5]):
        x,y,n=w[p]*32,w[p+1]*32,w[p+2];p+=3;a=b''
        for k in range(p,p+n,2):a+=bytes([255 if w[k+1]&0x8410 else 0])*w[k]
        p+=n;tw=min(32,w[1]-x);im.paste(Image.frombytes('L',(tw,len(a)//tw),a),(x,y))
    return im
def lies():                                                 # Text der Linux-Konsole im Grafikbild erkennen
    im=bild()
    if not im:return ''
    W,H=im.size;by=im.convert('1').tobytes();st=(W+7)//8
    return '\n'.join(''.join(G.get(bytes(by[(r*16+k)*st+c] for k in range(16)),'?') for c in range(W//8)).rstrip() for r in range(H//16)).strip()
def warte(s,t):
    warte.n=getattr(warte,'n',0)+1
    e=time.time()+t;a=''
    while time.time()<e:
        a=lies()
        if s in a:return a
        if vm('u')['state']!=1:break
        time.sleep(1)
    print(re.sub(r'[? \n]{9,}',' ',a),vm('u')['err']);im=bild();im and im.save(f'/tmp/uefi-fehler-{mode}-{warte.n}.png');print(req('GET','/api/log')[1].decode()[-500:]);return ''
def taste(k):req('POST',f'/api/keys?i={i}',bytes([k,0,k|128,0,28,0,156,0]))
req('POST',f'/api/vm?op=start&i={i}',b'');t0=time.time()
a=warte('INSTALLATION FERTIG',200);print(a,f'{time.time()-t0:.0f} s')
ck('Start von CD per UEFI und Installation','UEFI AKTIV 64 BIT' in a);ck('alle Prozessoren sichtbar',f'PROZESSOREN {NV} ' in a)
m=re.search(r'SPEICHER (\d+)',a);ck('Arbeitsspeicher vollständig',bool(m) and int(m[1])>MB*.9-60);ck('keine Meldungen über Fehler der Firmware',not re.search('(?i)error|bug|trace|lockup',a) or print([z for z in a.splitlines() if re.search('(?i)error|bug|trace|lockup',z)][:9]))
taste(19);a=warte('START 1 DATEN UNVERSEHRT',150);print(a);ck('Neustart und Start von der Festplatte',bool(a));ck('UEFI-Variable geschrieben',bool(warte('GEMERKT 1 merker1',20)))
req('POST',f'/api/vm?op=stop&i={i}',b'');until(lambda:vm('u')['state']!=1,10);req('POST',f'/api/vm?op=start&i={i}',b'')
ck('Ausschalten und erneuter Start',bool(warte('START 2 DATEN UNVERSEHRT',150)))
a=warte('GEMERKT',15);print(a);ck('UEFI-Variablen überstehen das Ausschalten','GEMERKT 2 merker1' in a)
taste(24);ck('Das Gastsystem schaltet die VM aus',until(lambda:vm('u')['state']!=1,30) and not vm('u')['err'])
req('POST',f'/api/vm?op=clone&i={i}&name=k',b'');until(lambda:vm('k')['prep']<0,90);al,i=i,vm('k')['i'];ck('Klon behält UEFI',vm('k')['uefi']==1)
req('POST',f'/api/vm?op=start&i={i}',b'');u_=vm;vm=lambda n:u_('k' if n=='u' else n)
ck('Klon startet von seiner Festplatte',bool(warte('START 3 DATEN UNVERSEHRT',150)));a=warte('GEMERKT',15);ck('Klon kennt die UEFI-Variablen','GEMERKT 3 merker1' in a)
req('POST',f'/api/vm?op=stop&i={i}',b'');vm=u_;fr=lambda:json.loads(req('GET','/api/state')[1])['dsfree'];f0=fr();req('POST',f'/api/vm?op=delete&i={i}',b'');ck('Löschen gibt Platte und UEFI-Speicher frei',fr()-f0==301);i=al
req('POST',f'/api/vm?op=uefi&to=0&i={i}',b'');ck('zurück auf BIOS gestellt',vm('u')['uefi']==0)
q.kill();print(f"[{mode}] Fehler: {bad}");sys.exit(bad>0)
