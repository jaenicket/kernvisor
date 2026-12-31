"""Festplatte vergrößern, auch mit Umzug und Stromausfall, VMs umbenennen und Verlauf der Auslastung.   Aufruf: grow_test.py"""
import sys;sys.argv=['grow_test.py','e1000-grow'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda n,o:req('POST',f"/api/vm?op={o}&i={vm(n)['i']}",b'');tx=lambda r:json.loads(r[1])['text']
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
mk=100
def sh(n,c,p='',t=60):
    global mk;mk+=1;typ(vm(n)['i'],f'clear; {c}; echo M$(({mk}+0))M\r');ok=see(vm(n)['i'],f'(?m)^M{mk}M',t);x=text(vm(n)['i']);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
def boot(n):do(n,'start');return see(vm(n)['i'],r'Start Nr\. \d+',60) and time.sleep(2) is None
def off(n):
    do(n,'down');return until(lambda:vm(n)['state']==0,40)
ready=lambda n,t=120:until(lambda:vm(n)['prep']<0,t)
def slot(i):                                        # Lage der Festplatte aus dem Verwaltungsblock lesen
    with open(disk,'rb') as f:
        a=[]
        for k in(0,8):f.seek((135168+k)*512);a.append(f.read(2048))
    b=max(a,key=lambda b:struct.unpack_from('<I',b,28)[0]);return struct.unpack_from('<QQ',b,32+64*i+8)
def raw(at,n):
    with open(disk,'rb') as f:f.seek((135168+at)*512);return f.read(n*512)
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:not login(),10)
# Bereich hinter der ersten VM mit alten Daten füllen, die später nicht sichtbar werden dürfen
i=new_('eins',300);j=new_('alt',400);ready('alt')
ck('VM ohne Vergrößerung läuft',boot('eins') and sh('eins','dd if=/dev/urandom of=a bs=1M count=80 2>/dev/null; md5sum a > a.md5; sync; md5sum -c a.md5','a: OK',90))
ck('fremde Daten dahinter',boot('alt') and sh('alt','yes GEHEIMNIS | dd of=/dev/vda bs=1M count=400 2>/dev/null; sync','',120));do('alt','stop')
ck('laufende VM behält ihre Größe',do('eins','grow&to=600')[0]==409 and vm('eins')['disk']==300);off('eins')
s0=slot(i);z=slot(j);ck('alte Daten liegen dahinter',b'GEHEIMNIS' in raw(z[0],4096));do('alt','delete')
ck('kleiner, gleich und zu groß lehnt der Host ab',all(do('eins',f'grow&to={n}')[0]==409 for n in(0,200,300,99999999,'x')) and vm('eins')['disk']==300)
f0=st()['dsfree'];r=do('eins','grow&to=600');p=vm('eins')['prep'];ck('Platz ist sofort reserviert',r[0]==200 and p>=0 and st()['dsfree']==f0-300)
ck('Snapshot, Klon und Sicherung warten',[do('eins',o)[0] for o in('snap&name=x','clone&name=y','backup','grow&to=700')]==[409]*4)
r=do('eins','start');ck('Start folgt nach dem Vergrößern von selbst',r[0]==200 and 'danach' in tx(r).lower() and until(lambda:vm('eins')['state']==1,120) and vm('eins')['disk']==600)
s1=slot(i);ck('an Ort und Stelle gewachsen',s1==(s0[0],600*2048))
ck('Dateisystem nutzt den neuen Platz, Daten heil',see(i,r'Start Nr\. 2',60) and time.sleep(2) is None and sh('eins','md5sum -c a.md5; df -m /root',r'a: OK[\s\S]*/dev/vda +5[5-9]\d '))
ck('neuer Platz trägt 400 MB Daten',sh('eins','dd if=/dev/urandom of=b bs=1M count=400 2>/dev/null; md5sum b > b.md5; sync; echo 3 > /proc/sys/vm/drop_caches; md5sum -c b.md5','b: OK',200));off('eins')
# Umzug: dahinter liegt jetzt eine andere VM
k=new_('zwei',200);ready('zwei');ck('zweite VM',boot('zwei') and sh('zwei','dd if=/dev/urandom of=c bs=1M count=100 2>/dev/null; md5sum c > c.md5; sync','',90));off('zwei');zz=slot(k);h0=hashlib.md5(raw(*zz)).hexdigest()
w=new_('muster',750);ready('muster');boot('muster');sh('muster','yes GEHEIMNIS | dd of=/dev/vda bs=1M count=750 2>/dev/null; sync','',200);do('muster','stop');do('muster','delete')
f0=st()['dsfree'];ck('Umzug beginnt',do('eins','grow&to=800')[0]==200 and st()['dsfree']==f0-800);ck('mitten im Umzug',until(lambda:20<=vm('eins')['prep']<90,60));x=vm('eins')['prep'];restart();print(f'       Stromausfall bei {x} %')
ck('nach dem Stromausfall gilt die alte Festplatte',vm('eins')['disk']==600 and vm('eins')['prep']<0 and slot(i)==s1 and st()['dsfree']==f0)
ck('Daten nach dem Stromausfall heil',boot('eins') and sh('eins','md5sum -c a.md5 b.md5',r'a: OK\s+b: OK',90));off('eins')
ck('neuer Anlauf',do('eins','grow&to=800')[0]==200 and ready('eins') and vm('eins')['disk']==800);s2=slot(i);ck('umgezogen, alter Platz wieder frei',s2[0]!=s1[0] and st()['dsfree']==f0-200)
t=raw(s2[0]+600*2048,200*2048);ck('neuer Bereich ist leer',not any(t));ck('Nachbar unverändert',hashlib.md5(raw(*zz)).hexdigest()==h0)
ck('Daten nach dem Umzug heil',boot('eins') and sh('eins','md5sum -c a.md5 b.md5; df -m /root',r'a: OK\s+b: OK[\s\S]*/dev/vda +7[4-9]\d ',90));off('eins')
do('eins','snap&name=s');r=do('eins','grow&to=900');ck('mit Snapshot bleibt die Größe',r[0]==409 and 'Snapshots' in tx(r));do('eins',f"snapdel&s={vm('eins')['snaps'][0]['s']}")
n=new_('ohne',0);ck('Festplatte hinzufügen',do('ohne','grow&to=8')[0]==409 and do('ohne','grow&to=100')[0]==200 and ready('ohne') and vm('ohne')['disk']==100 and not any(raw(*slot(n))) and boot('ohne') and sh('ohne','df -m /root',r'/dev/vda +9\d '))
f0=st()['dsfree'];do('ohne','stop');do('ohne','grow&to=1500');ck('Löschen beendet das Vergrößern',do('ohne','delete')[0]==200 and st()['dsfree']==f0+100)
# Umbenennen
ck('Umbenennen',do('eins','rename&name=server-1')[0]==200 and vm('server-1')['i']==i and not vm('eins'));ck('ungültige Namen',[do('server-1','rename&name='+x)[0] for x in('','a%20b','<b>')]==[409]*3)
q.send('\x1b[A'*3);time.sleep(.5);q.send('u');q.wait('umbenennen',5);q.send([b'\x08']*12);q.send('konsole\r');ck('Umbenennen am Host',until(lambda:vm('konsole') is not None,10))
q.send('g');q.wait('Neue Größe',5);q.send([b'\x08']*5);q.send('820\r');ck('Vergrößern am Host',until(lambda:vm('konsole')['disk']==820,60) or print(q.text()))
restart();ck('Name und Größe bleiben nach einem Neustart',vm('konsole') and vm('konsole')['disk']==820)
# Auslastung
def stats(i,r=0):
    c,b,_=req('GET',f'/api/stats?i={i}&r={r}');h=struct.unpack_from('<4I',b);return h,[struct.unpack_from('<6I',b,16+24*k) for k in range(h[1])],len(b)
h,s,l=stats(i);ck('Aufbau der Werte',h[0]==5 and h[3]==720 and l==16+24*h[1] and stats(i,1)[0][0]==300);ck('ausgeschaltete VM zeigt keine Last',all(x==(0,)*6 for x in s))
boot('konsole');t0=time.time();sh('konsole','for k in 1 2 3; do dd if=/dev/zero of=d bs=1M count=100 2>/dev/null; sync; done');time.sleep(6);h,s,l=stats(i);wr=sum(x[2] for x in s)*5/1048576;ck(f'geschriebene Menge stimmt ({wr:.0f} von 300 MB)',290<wr<345 and s[-1][5]==128)
typ(i,'while :; do :; done\r');time.sleep(17);until(lambda:abs(stats(16)[1][-1][5]-(st()['memtotal']-st()['memfree']))<=16,20);h,s,l=stats(i);H=stats(16)[1];ck(f'Rechenlast sichtbar (VM {s[-1][0]/10} %, Host {H[-1][0]/10} %)',s[-1][0]>800 and H[-1][0]>800/int(os.environ.get('KV_SMP','1')) and abs(H[-1][5]-(st()['memtotal']-st()['memfree']))<=16);typ(i,'\x03')
ck('Lesen zählt getrennt',sh('konsole','echo 3 > /proc/sys/vm/drop_caches; md5sum b >/dev/null') and time.sleep(6) is None and sum(x[1] for x in stats(i)[1])*5/1048576>380)
m=vm('konsole')['rx'];ck('Netzwerk zählt',m>0 and sum(x[3] for x in stats(i)[1])>0);off('konsole');time.sleep(6);ck('nach dem Ausschalten aus',until(lambda:stats(i)[1][-1]==(0,)*6,12))
ck('unbekannte VM und fremder Bereich',req('GET','/api/stats?i=9')[0]==409 and req('GET','/api/stats?i=17')[0]==409 and req('GET',f'/api/stats?i={i}&r=2')[0]==409);jar_=jar;jar={};ck('nur nach Anmeldung',req('GET','/api/stats?i=16')[0]==401);jar=jar_
do('konsole','delete');i=new_('neu',0);ck('neue VM beginnt ohne alte Werte',not any(any(x) for x in stats(i)[1]))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
