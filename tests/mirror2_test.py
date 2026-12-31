"""Gespiegelter Datenspeicher, Sonderfälle: unterbrochenes Füllen, zu kleiner Datenträger, unlesbare Stellen, Aktualisierung beider Datenträger, hängender Datenträger.
Aufruf: mirror2_test.py <sata|nvme> <sata|nvme> [uefi]"""
import sys;a,b=sys.argv[1:3];U='uefi' if 'uefi' in sys.argv else 'bios'
sys.argv=['mirror2_test.py',f'e1000e-{U}-mirror2-{a}-{b}'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("if 'update' in v:")])
import shutil
F={k:f'/tmp/mirror2-{a}-{b}-{U}-{k}.img' for k in 'abc'}
for f in F.values():open(f,'wb').truncate(2<<30)
def dv(k,typ,port,boot):return ['-drive',f'file={F[k]},format=raw,if=none,id=d{k},cache=unsafe','-device',(f'nvme,drive=d{k},serial=kv{k},bootindex={boot}' if typ=='nvme' else f'ide-hd,drive=d{k},bus=ide.{port},model=PLATTE-{k.upper()},bootindex={boot}')+K4]
A,B,C=dv('a',a,0,2),dv('b',b,1,3),dv('c','nvme' if K4 else 'sata',3,4)
D=A;fresh(inst(new))
def boot(*d,need=True):
    global q,jar;q=Q(v+'-r',*[y for x in d for y in x],*N,mem='3072',uefi=uefi);menu(q,1);ok=q.wait('N Neu',60) and q.wait(r'10\.0\.2\.15',20)
    if need and not ck('Host startet',ok):print(q.text());sys.exit(1)
    cert();jar={}
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
def post(p):return json.loads(req('POST','/api/'+p,b'')[1])['text']
dk=lambda k:next((d for d in st()['disks'] if d['n']==k),{});mir=lambda:st()['mir'];log=lambda:req('GET','/api/log')[1].decode('utf-8','replace')
al=lambda w:next((x for x in st()['alarms'] if w in x['text']),None)
nr=lambda role:next((d['n'] for d in st()['disks'] if d['mir']==role),None)
exec(src[src.index('jar={};PEM='):src.index('p0=cert()')]+src[src.index('def req('):src.index('o=lambda *a,i=None')])
open(F['c'],'wb').truncate(1<<30)
X=None;boot(A,B,C);q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
one=nr(1);small=next(d['n'] for d in st()['disks'] if d['mb']==1024);two=next(d['n'] for d in st()['disks'] if d['n'] not in(one,small))
ck('zu kleiner Datenträger wird abgelehnt','zu klein' in post(f'mirror?n={small}'))
i=json.loads(req('POST','/api/new?name=x&guest=0&mem=128&disk=96')[1])['i'];until(lambda:vm('x')['prep']<0,60);post(f'vm?op=start&i={i}');ck('VM läuft',see(i,'Start Nr. 1[^0-9]',60))
typ(i,'dd if=/dev/urandom of=fest bs=1M count=8; yes KERNVISOR-MARKE-7 | head -c 65536 > marke; md5sum fest marke > summe; sync; echo FE""RTIG\n');ck('Daten liegen in der VM',see(i,'FERTIG',60))
heil=lambda:(typ(i,'clear; md5sum -c summe\n'),see(i,'fest: OK',60) and see(i,'marke: OK',30))[1]
# Füllen wird unterbrochen und geht nach dem Neustart weiter
q.cmd('block_set_io_throttle db 9000000 0 0 0 0 0');ck('Spiegel einrichten',post(f'mirror?n={two}')=='');ck('Fortschritt',until(lambda:10<mir()['pct']<90,60));q.kill()
boot(A,B);login();ck('Füllen geht weiter',mir()['st']==1 or 'wird weiter gefüllt' in log());ck('Spiegel ist gefüllt',until(lambda:mir()['st']==2,120));one=nr(1);two=nr(2)
time.sleep(1);q.kill()
# unlesbare Stelle auf dem ersten: Die Daten kommen vom zweiten
img=open(F['a'],'rb').read();o=img.find(b'KERNVISOR-MARKE-7\n'*20)&~4095;del img;ck('Marke gefunden',o>135168*512);open(f'/tmp/mirror2-{a}-{b}.cfg','w').write('\n'.join(f'[inject-error]\nevent = "read_aio"\niotype = "read"\nerrno = "5"\nsector = "{o//512+k}"\nonce = "off"\n' for k in(16,40)))
E_=[x.replace(f"file={F['a']},",f"file=blkdebug:/tmp/mirror2-{a}-{b}.cfg:{F['a']},") for x in A]
boot(E_,B);login();post(f'vm?op=start&i={i}');see(i,'Start Nr. 2[^0-9]',60);ck('Daten trotz unlesbarer Stelle heil',heil());ck('Protokoll nennt die unlesbaren Stellen',until(lambda:'hatte unlesbare Stellen' in log(),10));ck('Spiegel besteht weiter',mir()['st']==2)
# hängender Datenträger: antwortet nicht, meldet auch keinen Fehler
q.cmd('block_set_io_throttle da 1 0 0 0 0 0');t=time.time();typ(i,'clear; dd if=/dev/urandom of=neu bs=1M count=4; md5sum neu >> summe; sync; echo GESI""CHERT\n');lat=0
while time.time()-t<60 and mir()['lost']==0:
    z=time.time();st();lat=max(lat,time.time()-z);time.sleep(.2)
print(f'       erkannt nach {time.time()-t:.0f} s, längste Antwortzeit der Weboberfläche {lat:.1f} s');ck('die Weboberfläche bleibt dabei bedienbar',lat<3);ck('VM übersteht einen hängenden Datenträger',see(i,'GESICHERT',60));print(f'       {time.time()-t:.0f} s')
ck('Alarm',until(lambda:al('nicht mehr gespiegelt'),30));ck('Daten heil',heil());ck('erneutes Spiegeln auf den hängenden Datenträger abgelehnt',post(f'mirror?n={one}')!='');q.kill()
# neu spiegeln, dann aktualisieren: Beide bekommen das neue System. Der erste ist jetzt leer, der Rechner startet vom zweiten
A,B=[[y.replace(p,q_) for y in x] for x,p,q_ in((A,'bootindex=2','bootindex=5'),(B,'bootindex=3','bootindex=2'))]
boot(A,B);login();ck('neu gespiegelt',post(f'mirror?n={nr(0)}')=='' and until(lambda:mir()['st']==2,120));post('host?op=off');q.p.wait(100)
for k in 'ab':
    with open(F[k],'r+b') as f:f.seek(100000*512);f.write(b'alt'*1000)
q=inst(new) if 0 else Q(v+'-u',*A,*B,'-drive',f'file={new},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',mem='3072',uefi=uefi);menu(q,2);q.wait('Willkommen bei KernVisor',50);q.send('\r');q.wait('aktualisieren',5);q.send('a');ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen',90));q.kill()
def sysa(k):
    with open(F[k],'rb') as f:f.seek(1<<20);return hashlib.sha256(f.read(135168*512-(1<<20))).hexdigest()
with open(F['b'],'rb') as f:f.seek(100000*512);w=f.read(3000)
ck('beide Datenträger haben das neue System',sysa('a')==sysa('b') and w!=b'alt'*1000)
boot(A,B);login();ck('danach gespiegelt',mir()['st']==2);post(f'vm?op=start&i={i}');ck('Daten heil',see(i,'Start Nr. 3[^0-9]',60) and heil())
q.kill();[os.unlink(f) for f in F.values()] if not bad else 0;print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
