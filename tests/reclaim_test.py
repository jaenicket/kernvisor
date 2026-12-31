"""Gastspeicher in 4-KiB-Seiten: leere Seiten laufender VMs kommen zurück, und jeder Inhalt bleibt dabei erhalten.
Aufruf: reclaim_test.py [Kerne]   (Vorgabe 2)
 1. Nullen belegen erst Speicher und geben ihn von selbst wieder her, auch aus zusammengelegten Rahmen.
 2. Verstreute einzelne Seiten belegen nur wenig mehr als ihre eigene Größe.
 3. Bei knappem Speicher holt der Host leere Seiten, während andere VMs ihre Daten laufend prüfen.
 4. Neustart und Ausschalten geben alles zurück."""
import sys;K=int((sys.argv+['2'])[1]);sys.argv=['reclaim_test.py',f'e1000-reclaim{K}'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
exec(src.replace("q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi)","q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi,smp=K)"))
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda i,o:req('POST',f'/api/vm?op={o}&i={i}',b'');mk=100;used=lambda n:vm(n)['used'];frei=lambda:st()['memfree']
def go(i,c):global mk;mk+=1;typ(i,f'clear; {c}; echo M$(({mk}+0))M\r');return mk
def fin(i,m,p='',t=60):
    ok=see(i,f'(?m)^M{m}M',t);x=text(i);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
def run(i,c,p='',t=90):return fin(i,go(i,c),p,t)
def neu(n,m):
    i=json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk=0&guest=0',b'')[1])['i'];do(i,'start');see(i,r'root@'+n,90);time.sleep(1.5);run(i,f'mount -o remount,size={m-60}m /tmp');return i
f0=frei();a=neu('a',1024);time.sleep(20);u0=used('a');print('       nach dem Start',u0,'MB');ck('kleiner Bedarf nach dem Start',u0<60)
# 1
ck('Zufallsdaten angelegt',run(a,'dd if=/dev/urandom of=/tmp/r bs=1M count=60 2>/dev/null; md5sum /tmp/r > /tmp/r.md5'))
u1=used('a');print('       mit 60 MB Daten',u1,'MB');ck('Daten belegen Speicher',u1>=u0+55)
m=go(a,'dd if=/dev/zero of=/tmp/z bs=1M count=500 2>/dev/null');h=0;t=time.time()
while time.time()-t<60 and not re.search(f'(?m)^M{m}M',text(a)):h=max(h,used('a'));time.sleep(.2)
h=max(h,used('a'));print('       höchstens',h,'MB');ck('500 MB Nullen beanspruchen erst Speicher',h>u1+200)
t=time.time();until(lambda:used('a')<u1+25,90);u2=used('a');print(f'       {time.time()-t:.0f} s später {u2} MB');ck('leere Seiten kommen bei laufender VM von selbst zurück',u2<u1+25)
ck('Daten unverändert',run(a,'md5sum -c /tmp/r.md5; cmp -n 524288000 /tmp/z /dev/zero && echo gleich','(?s)r: OK.*gleich'))
time.sleep(1);ck('Lesen belegt nichts',used('a')<u1+30)
# 2: in die leere Datei alle 2 MB eine Seite schreiben
ck('verstreut geschrieben',run(a,'i=0; while [ $i -lt 250 ]; do echo wort$i | dd of=/tmp/z bs=4096 seek=$((i*512)) conv=notrunc 2>/dev/null; i=$((i+1)); done'))
u3=used('a');print('       nach 250 verstreuten Seiten',u3,'MB statt früher mindestens',u2+500);ck('verstreute Seiten bleiben klein',u3<u2+60)
ck('Inhalte stimmen',run(a,'tr -d "\\0" < /tmp/z | sort -u | grep -c wort','(?m)^250\\b'))
# 3
b,c,d=neu('b',1024),neu('c',1700),neu('d',1500)
PR='while :; do dd if=/dev/urandom of=/tmp/x bs=64k count=300; md5sum /tmp/x > /tmp/y; dd if=/dev/zero of=/tmp/n bs=1M count=40; md5sum -c /tmp/y || echo x >> /tmp/s; cmp -n 41943040 /tmp/n /dev/zero || echo x >> /tmp/s; echo >> /tmp/k; done'
for i in(a,b):typ(i,f'({PR}) >/dev/null 2>&1 &\r')
lo=1<<30;ok=True;ck('eine VM füllt 1200 MB mit echtem Inhalt',run(d,'dd if=/dev/urandom of=/tmp/w bs=1M count=20 2>/dev/null; n=0; while [ $n -lt 60 ]; do cat /tmp/w; n=$((n+1)); done > /tmp/v; md5sum /tmp/v > /tmp/v.md5','',240));print('       frei',frei(),'MB')
for n in range(4):
    m=go(c,f'dd if=/dev/zero of=/tmp/g{n%2} bs=1M count=700 2>/dev/null; ls /tmp | wc -l');t=time.time()
    while time.time()-t<150 and not re.search(f'(?m)^M{m}M',text(c)):lo=min(lo,frei());time.sleep(.3)
    ok&=fin(c,m,'',5)
print('       zuletzt frei',frei(),'MB, mindestens',lo,'MB')
ck('großer Bedarf nacheinander gedeckt, alle VMs laufen',ok and all(vm(n)['state']==1 for n in 'abcd'));ck('der Speicher war dabei wirklich knapp',lo<768)
for i,n in((a,'a'),(b,'b')):
    ck(f'VM {n}: laufende Prüfungen ohne Abweichung',run(i,'kill %1; echo runden $(wc -l < /tmp/k) fehler $(cat /tmp/s 2>/dev/null | wc -l)','runden [1-9][0-9]* fehler 0'));print('      ',re.search('runden.*',text(i))[0])
ck('VM a: alte Daten unverändert',run(a,'md5sum -c /tmp/r.md5','r: OK'))
ck('VM d: Inhalt unverändert',run(d,'md5sum -c /tmp/v.md5','v: OK',200))
# 4
z=vm('a')['runs'];typ(a,'clear; reboot\r');time.sleep(8);ck('Neustart',vm('a')['state']==1 and see(a,r'root@a',90));time.sleep(2);print('       nach dem Neustart',used('a'),'MB');ck('Neustart gibt den Speicher zurück',used('a')<u0+30)
for i in(a,b,c,d):do(i,'stop')
time.sleep(2);f1=frei();print('       frei vorher',f0,'MB, nachher',f1,'MB');ck('Ausschalten gibt alles zurück',f1>=f0-30)
q.kill();print('Fehler:',bad);sys.exit(bad>0)
