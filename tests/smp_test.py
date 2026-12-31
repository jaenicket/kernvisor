"""Mehrere Prozessorkerne: VMs rechnen gleichzeitig, Ein- und Ausschalten unter Last, Netzwerk zwischen VMs auf verschiedenen Kernen.
Aufruf: smp_test.py [Kerne]   (Vorgabe 4, der Testrechner braucht ebenso viele)"""
import sys;K=int((sys.argv+['4'])[1]);sys.argv=['smp_test.py',f'e1000-smp{K}'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
exec(src.replace("q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi)","q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi,smp=K)"))
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
ck(f'{K} Kerne in Betrieb',K==1 or f'{K} Prozessorkerne in Betrieb' in req('GET','/api/log')[1].decode())
do=lambda i,o:req('POST',f'/api/vm?op={o}&i={i}',b'');mk=100
def go(i,c):global mk;mk+=1;typ(i,f'clear; {c}; echo M$(({mk}+0))M\r');return mk
def fin(i,m,p='',t=60):
    ok=see(i,f'(?m)^M{m}M',t);x=text(i);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
free0=st()['mfree'] if 'mfree' in st() else None
I=[json.loads(req('POST',f'/api/new?name=v{n}&mem=128&disk=64&guest=0',b'')[1])['i'] for n in range(3)]
until(lambda:all(vm(f'v{n}')['prep']<0 for n in range(3)),60)
for i in I:do(i,'start')
ck('drei VMs gestartet',all(see(i,r'Start Nr\. 1[^0-9]',90) for i in I));time.sleep(1.5)
W='i=0; while [ $i -lt 120000 ]; do i=$((i+1)); done'
t=time.time();fin(I[0],go(I[0],W));eins=time.time()-t
t=time.time();ms=[(i,go(i,W)) for i in I];ok=all(fin(i,m,'',90) for i,m in ms);drei=time.time()-t
print(f'       eine VM {eins:.1f} s, drei gleichzeitig {drei:.1f} s');ck('drei VMs rechnen gleichzeitig',ok and (K<4 or drei<eins*1.8))
a=re.search(r'10\.0\.2\.\d+',(fin(I[1],go(I[1],"ip -4 addr show dev eth0 | grep inet")),text(I[1]))[1])
if ck('Adresse der zweiten VM',a):
    m=go(I[1],'nc -l -p 99 | md5sum');time.sleep(1);x=go(I[0],f'dd if=/dev/urandom of=/tmp/z bs=1M count=20 2>/dev/null; md5sum /tmp/z; nc {a[0]} 99 < /tmp/z');t=time.time()
    ok=fin(I[0],x,'[0-9a-f]{32}') and fin(I[1],m,'[0-9a-f]{32}');h=lambda i:re.search('[0-9a-f]{32}',text(i))[0];ck('20 MB von VM zu VM, Prüfsumme gleich',ok and h(I[0])==h(I[1]));print(f'       {time.time()-t:.1f} s')
ms=[(i,go(i,'dd if=/dev/urandom of=fest bs=1M count=12 2>/dev/null; md5sum fest > fest.md5; sync')) for i in I];ck('Dateien angelegt',all(fin(i,m) for i,m in ms))
# Ausschalten und Starten, während alle rechnen und schreiben
B='while :; do dd if=/dev/zero of=b bs=64k count=100 conv=fsync 2>/dev/null; i=0; while [ $i -lt 3000 ]; do i=$((i+1)); done; done'
random.seed(5);bad1=0
for i in I:typ(i,B+'\r')
for r in range(24):
    i=random.choice(I);time.sleep(random.random()*.5);a=do(i,'stop')[0];
    if random.random()<.3:time.sleep(.2)
    b=do(i,'start')[0];bad1+=a!=200 or b!=200
    if random.random()<.6 and see(i,r'Start Nr\. \d+',40):time.sleep(1.5);typ(i,B+'\r')
ck('24-mal unter Last aus- und eingeschaltet',not bad1)
for i in I:do(i,'stop');do(i,'start')
ck('danach starten alle VMs normal',all(see(i,r'Start Nr\. \d+',60) for i in I));time.sleep(1.5)
ck('vorher gesicherte Dateien sind unversehrt',all(fin(i,go(i,'md5sum -c fest.md5'),'fest: OK') for i in I))      # ext2 ohne Journal: die gerade geschriebene Datei darf leiden
for i in I:do(i,'reboot') if 0 else do(i,'down')
ck('alle fahren gleichzeitig herunter',until(lambda:all(vm(f'v{n}')['state']==0 for n in range(3)),40))
for i in I:do(i,'delete')
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
