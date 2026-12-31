"""Zweite Festplatte und zweite Netzwerkkarte: Einbau, Trennung, Snapshots über beide Festplatten, Klon, Sicherung, Stromausfall, Bedienung am Host.
Aufruf: second_test.py"""
import sys;sys.argv=['second_test.py','e1000-zweit'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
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
def boot(n):r=do(n,'start');return r[0]==200 and see(vm(n)['i'],r'Start Nr\. \d+',90) and time.sleep(2) is None
def off(n):
    do(n,'down');return until(lambda:vm(n)['state']==0,40)
ready=lambda n,t=120:until(lambda:vm(n)['prep']<0,t)
def slot(i,k=0):                                    # Lage der Festplatte k aus dem Verwaltungsblock
    with open(disk,'rb') as f:
        a=[]
        for c in(0,8):f.seek((135168+c)*512);a.append(f.read(4096))
    b=max(a,key=lambda b:struct.unpack_from('<I',b,28)[0]);o=(32+64*i) if not k else DSK+64*i;return struct.unpack_from('<QQ',b,o+8)
DSK=32+16*64+8*64+4+12+4+16+32+32+8+8*24+16*4+16*2+8*76
def raw(at,n):
    with open(disk,'rb') as f:f.seek((135168+at)*512);return f.read(n*512)
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:not login(),10)
# alte Daten in den freien Bereich legen, sie dürfen auf der zweiten Festplatte nicht auftauchen
i=new_('eins',200);z=new_('alt',500);ready('alt');a,l=slot(z)
with open(disk,'r+b') as f:f.seek((135168+a)*512);[f.write(b'\xA5'*1048576) for _ in range(500)]
do('alt','delete')
x=vm('eins');ck('VM beginnt ohne Zweitgeräte',x['disk2']==0 and x['net2']==-1 and 'mac2' not in x)
n0=new_('leer',0);ck('zweite Festplatte braucht eine erste',do('leer','disk2&to=100')[0]==409);do('leer','delete')
ck('unpassende Größen',[do('eins','disk2&to='+s)[0] for s in('0','15','x','99999999','')]==[409]*5 and vm('eins')['disk2']==0)
ck('nichts zu entfernen oder zu vergrößern',[do('eins',s)[0] for s in('disk2del','grow&k=1&to=400')]==[409]*2 and do('eins','net2del')[0]==200)
f0=st()['dsfree'];r=do('eins','disk2&to=300');ck('zweite Festplatte',r[0]==200 and vm('eins')['disk2']==300 and st()['dsfree']==f0-300 and do('eins','disk2&to=300')[0]==409)
r=do('eins','net2&to=0');m=vm('eins');ck('zweite Netzwerkkarte mit eigener MAC',r[0]==200 and m['net2']==0 and m['mac2']!=m['mac'] and m['mac2'].startswith('02:4b:56'));ck('unbekanntes Netzwerk',do('eins','net2&to=5')[0]==409)
ck('fertig vorbereitet',ready('eins'));s1,s2=slot(i),slot(i,1);ck('neue Festplatte ist leer',s2[1]==300*2048 and not any(raw(*s2)))
ck('beide Festplatten im Gast',boot('eins') and see(i,'/dev/vdb auf /daten',5) and sh('eins','cat /sys/block/vda/size /sys/block/vdb/size; df -m /root /daten',r'409600\s+614400[\s\S]*/dev/vda +1[89]\d [\s\S]*/dev/vdb +2[789]\d '))
ck('beide Netzwerkkarten mit Adresse',sh('eins','ifconfig -a | grep -c HWaddr; ifconfig eth1; route -n',f"(?i)[23]\\s+eth1[^\\n]*{m['mac2']}\\s+inet addr:10\\.0\\.2\\.\\d+[\\s\\S]*0\\.0\\.0\\.0 +10\\.0\\.2\\.2 [^\\n]*0 eth0"))
ck('gemeinsame Interruptleitung',sh('eins','cat /proc/interrupts',r'11:[^\n]*virtio0, virtio1[\s\S]*|10:[^\n]*virtio\d, virtio\d'))
ck('gleichzeitiges Schreiben auf beide',sh('eins','cd /root; (dd if=/dev/urandom of=/root/a bs=1M count=100; dd if=/dev/zero of=/dev/null bs=1M count=1) 2>/dev/null & (dd if=/dev/urandom of=/daten/b bs=1M count=150) 2>/dev/null; wait; sleep 1; sync; md5sum /root/a > /daten/s; md5sum /daten/b >> /daten/s; echo A > /root/stand; echo A > /daten/stand; sync; echo 3 > /proc/sys/vm/drop_caches; md5sum -c /daten/s',r'a: OK\s+/daten/b: OK',240))
ck('Größe und Zahl der Geräte ändern sich nur im ausgeschalteten Zustand',[do('eins',s)[0] for s in('disk2del','net2del','grow&k=1&to=400')]==[409]*3)
# Netzwerkkarte 2 in ein internes Netzwerk, zweite VM als Gegenstelle
req('POST','/api/netnew?name=intern&up=0',b'');w=st()['nets'][0]['i'];ck('Netzwerkwechsel im laufenden Betrieb',do('eins',f'net2&to={w}')[0]==200 and vm('eins')['net2']==w);ck('Netzwerk ist belegt',req('POST',f'/api/netdel?n={w}',b'')[0]==409)
j=new_('gegen',0);do('gegen',f'net&to={w}');do('gegen','start');see(j,'Netzwerk:',60);time.sleep(2);sh('gegen','ifconfig eth0 172.16.0.2 netmask 255.255.255.0; ifconfig eth0','172.16.0.2')
ck('erste Karte nach außen, zweite im internen Netzwerk',sh('eins','ifconfig eth1 172.16.0.1 netmask 255.255.255.0; ping -c 2 -W 2 172.16.0.2; ping -c 2 -W 2 10.0.2.2',r'2 packets received[\s\S]*2 packets received'))
ck('das Hausnetz bleibt für die Gegenstelle verborgen',sh('gegen','ifconfig eth0:1 10.0.2.77 netmask 255.255.255.0; ping -c 2 -W 1 10.0.2.2; ping -c 2 -W 2 172.16.0.1',r' 0 packets received[\s\S]*2 packets received'))
ck('fremde Absenderadresse kommt nicht durch',sh('eins','ifconfig eth1 down; ifconfig eth1 hw ether 02:00:00:00:00:09; ifconfig eth1 172.16.0.1 up; ping -c 2 -W 1 172.16.0.2',' 0 packets received'));do('gegen','stop');do('gegen','delete')
# Snapshots halten beide Festplatten gemeinsam fest
frei=st()['dsfree'];r=do('eins','snap&name=laufend');ck('Snapshot reserviert Platz für beide',r[0]==200 and frei-st()['dsfree']>=500 and len(vm('eins')['snaps'])==1)
ck('Stand B auf beiden',sh('eins','echo B > /root/stand; echo B > /daten/stand; dd if=/dev/urandom of=/daten/b bs=1M count=150 conv=notrunc 2>/dev/null; dd if=/dev/urandom of=/root/a bs=1M count=50 conv=notrunc 2>/dev/null; md5sum /root/a /daten/b > /daten/s; sync','',200) and off('eins'))
ck('mit Snapshots bleiben die Festplatten, wie sie sind',[do('eins',s)[0] for s in('disk2del','grow&k=1&to=400','grow&to=400')]==[409]*3)
do('eins','snap&name=mitte');ck('Stand C',boot('eins') and sh('eins','echo C > /root/stand; echo C > /daten/stand; rm /daten/b /root/a; sync') and off('eins'))
SN=lambda s:next(x['s'] for x in vm('eins')['snaps'] if x['name']==s)
do('eins',f"revert&s={SN('mitte')}");ck('zurück zu „mitte“',ready('eins') and boot('eins') and sh('eins','cat /root/stand /daten/stand; md5sum -c /daten/s',r'(?m)^B\nB\n/root/a: OK\n/daten/b: OK',90));off('eins')
do('eins',f"revert&s={SN('laufend')}");time.sleep(.6);p=vm('eins')['prep'];restart();print(f'       Stromausfall bei {p} %')
ck('nach dem Stromausfall geht es für beide weiter',ready('eins') and [s['name'] for s in vm('eins')['snaps']]==['laufend'] and boot('eins') and sh('eins','cat /root/stand /daten/stand; md5sum -c /daten/s',r'(?m)^A\nA\n/root/a: OK\n/daten/b: OK',90))
do('eins',f"snapdel&s={SN('laufend')}");ck('Snapshot gelöscht, Platz wieder frei',not vm('eins')['snaps'] and st()['dsfree']==frei);off('eins')
for n in('s1','s2','s3'):do('eins','snap&name='+n);boot('eins');sh('eins',f'echo nach-{n} > /daten/stand; echo nach-{n} > /root/stand; sync');off('eins')
do('eins',f"snapdel&s={SN('s2')}");ready('eins');do('eins',f"revert&s={SN('s3')}");ck('mittlerer Snapshot gelöscht, zurück zu s3',ready('eins') and boot('eins') and sh('eins','cat /root/stand /daten/stand; md5sum -c /daten/s',r'(?m)^nach-s2\nnach-s2\n/root/a: OK\n/daten/b: OK',90));off('eins')
for n in('s3','s1'):do('eins',f"snapdel&s={SN(n)}");ready('eins')
ck('alle Snapshots weg',st()['dsfree']==frei)
# Vergrößern, Klon, Sicherung
r=do('eins','grow&k=1&to=400');ck('zweite Festplatte wächst',r[0]==200 and ready('eins') and vm('eins')['disk2']==400 and vm('eins')['disk']==200)
r=do('eins','clone&name=kopie');ck('Klon mit beiden Festplatten',r[0]==200 and do('eins','start')[0]==409 and ready('kopie') and (vm('kopie')['disk'],vm('kopie')['disk2'],vm('kopie')['net2'])==(200,400,w) and len({vm(n)[k] for n in('eins','kopie') for k in('mac','mac2')})==4)
k=vm('kopie')['i'];ck('Klon gleicht der Vorlage Sektor für Sektor',all(hashlib.md5(raw(*slot(i,d))).digest()==hashlib.md5(raw(*slot(k,d))).digest() for d in(0,1)))
b=req('GET',f'/api/export?i={i}',t=200)[1];ck('Sicherung in Dateiversion 2',struct.unpack_from('<I',b,12)[0]==2 and struct.unpack_from('<Q',b,66)[0]==400*2048 and b[65]==1)
r=req('POST','/api/import?name=zurueck',b,t=200);ck('Wiederherstellung',r[0]==200 and ready('zurueck') and vm('zurueck')['disk2']==400 and vm('zurueck')['net2']==0);y=vm('zurueck')['i'];ck('beide Festplatten gleich',all(hashlib.md5(raw(*slot(i,d))).digest()==hashlib.md5(raw(*slot(y,d))).digest() for d in(0,1)))
f0=st()['dsfree'];r=req('POST','/api/import?name=kaputt',b[:-5000]+bytes(5000),t=200);ck('beschädigte Sicherung hinterlässt nichts',r[0]==409 and not vm('kaputt') and st()['dsfree']==f0 and slot(3,1)==(0,0))
ck('Klon läuft, größeres Dateisystem',boot('kopie') and sh('kopie','cat /daten/stand; md5sum -c /daten/s; df -m /daten',r'(?m)^nach-s2\n/root/a: OK\n/daten/b: OK[\s\S]*/dev/vdb +3[789]\d ',90));do('kopie','stop')
do('kopie','delete');do('zurueck','delete');ck('Löschen gibt beide frei',st()['dsfree']==f0+1200)
do('eins','clone&name=halb');time.sleep(.5);restart();ck('Klon nach Stromausfall vollständig',ready('halb') and all(hashlib.md5(raw(*slot(i,d))).digest()==hashlib.md5(raw(*slot(vm('halb')['i'],d))).digest() for d in(0,1)));do('halb','delete')
# Bedienung am Host
q.send('\x1b[A'*3);time.sleep(.5);q.send('z');q.wait('Zweitgeräte',5);q.shot('/tmp/z15.png') if 0 else None;print(q.text());q.send('f');q.wait('Fortfahren',5);q.send('j');ck('zweite Festplatte am Host gelöscht',until(lambda:vm('eins')['disk2']==0,10) and slot(i,1)==(0,0))
q.send('zf');q.wait('Größe in MB',5);q.send([b'\x08']*5);q.send('50\r');ck('und neu angelegt',until(lambda:vm('eins')['disk2']==50,10) and ready('eins'))
q.send('g');q.wait('die zweite',5);q.send('\x1b[B\r');q.wait('Neue Größe',5);q.send([b'\x08']*5);q.send('60\r');ck('und vergrößert',until(lambda:vm('eins')['disk2']==60,20))
q.send('zk');ck('Netzwerkkarte am Host entfernt',until(lambda:vm('eins')['net2']==-1,10));q.send('zk');ck('und hinzugefügt',until(lambda:vm('eins')['net2']==0,10));time.sleep(1);print(q.text())
restart();ck('alles bleibt nach einem Neustart',(vm('eins')['disk'],vm('eins')['disk2'],vm('eins')['net2'])==(200,60,0) and boot('eins') and sh('eins','cat /root/stand; df -m /daten',r'(?m)^nach-s2\n[\s\S]*/dev/vdb +5\d '))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
