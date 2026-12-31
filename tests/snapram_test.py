"""Snapshots mit Arbeitsspeicher und dem mitgelieferten Linux: Zurücksetzen an dieselbe Stelle, Sperren, Abbruch, Stromausfall, Last.
Aufruf: snapram_test.py <Kerne> <a|b|c>   (drei unabhängige Teile)"""
import sys;K,T=sys.argv[1:3];src=open('suspend_test.py').read();src=src[src.index('import sys;K,T'):src.index("SUS=32")].replace("'e1000-halt'","'e1000-ramsn'");sys.argv=['x',K,T];exec(src)
def snap(n,name,w=True):
    r=do(n,f'snap&name={name}&mem=1');t=time.time();ok=r[0]==200
    if not w:return r
    mx=0
    while time.time()-t<120:
        x=vm(n);mx=max(mx,x.get('sn',0))
        if 'sn' not in x:break
        ok=ok and x['state']==1
    ok=ok and any(s['name']==name and s['m'] for s in x['snaps']) and x['state']==1
    print(f'       {time.time()-t:.1f} s,',re.findall(r'Arbeitsspeicher in .*',log())[-1:])
    if not ok:print(r,x,log()[-700:])
    return ok
sn=lambda n,name:next(s['s'] for s in vm(n)['snaps'] if s['name']==name)
def rev(n,name,mem=1,w=True):
    r=do(n,f'revert&s={sn(n,name)}&mem={mem}')
    if not w:return r
    ok=r[0]==200 and ready(n) and vm(n)['sus']==mem and vm(n)['state']==0
    if not ok:print(r,vm(n),log()[-700:])
    return ok
VOR='G=geheim-$((40+2)); dd if=/dev/urandom of=/tmp/z bs=1M count=20 2>/dev/null; md5sum /tmp/z > /tmp/z.md5; echo A > /root/stand; sync; (n=0; while usleep 100000; do n=$((n+1)); echo $n > /tmp/zaehler; done) & true'
NACH=r'geheim-42\s+z: OK\s+A\s+D (1[2-9]|2\d)'
heil=lambda n:sh(n,'echo $G; md5sum -c /tmp/z.md5 | sed s,/tmp/,,; cat /root/stand; a=$(grep . /tmp/zaehler || grep . /tmp/zaehler); sleep 2; b=$(grep . /tmp/zaehler || grep . /tmp/zaehler); echo D $((b-a))',NACH)
i=new_('eins',200);ready('eins');f0=st();free=lambda:st()['dsfree']
r=do('eins','snap&name=x&mem=1');ck('bei ausgeschalteter VM gibt es keinen Arbeitsspeicher',r[0]==409);boot('eins');sh('eins',VOR)
if T=='a':
 ck('Snapshot im Betrieb',snap('eins','ram'));d1=f0['dsfree']-free();print('       belegt',d1,'MB');ck('VM läuft unverändert weiter',heil('eins'))
 sh('eins','G=anders; rm /tmp/z; echo B > /root/stand; dd if=/dev/urandom of=/root/viel bs=1M count=60 2>/dev/null; sync');ck('zurücksetzen nur ausgeschaltet',rev('eins','ram',1,False)[0]==409)
 do('eins','stop');ck('zurückgesetzt',rev('eins','ram'));ck('Platz bleibt gleich',f0['dsfree']-free()==d1);r=[(o,do('eins',o)[0]) for o in(f"snapdel&s={sn('eins','ram')}",'mem&to=256','snap&name=x',f"revert&s={sn('eins','ram')}")];ck('angehalten bleiben Snapshot und Geräte unverändert',all(c==409 for _,c in r) or print(r))
 ck('fortgesetzt',cont('eins'));ck('alles ist wie beim Snapshot',heil('eins') and sh('eins','ls /root/viel','No such'));ck('Netzwerk arbeitet',sh('eins','ping -c 2 -W 2 10.0.2.2','2 packets received'))
 sh('eins','echo C > /root/stand; sync');do('eins','stop');ck('ein zweites Mal zurückgesetzt',rev('eins','ram'));power();x=vm('eins');ck('nach einem Stromausfall noch bereit',x['sus']==1 and len(x['snaps'])==1);ck('fortgesetzt auf dem neu gestarteten Host',cont('eins') and heil('eins'))
 # Reihenfolge mehrerer Snapshots
 sh('eins','G=zwei; echo Z > /root/stand; sync');ck('zweiter Snapshot',snap('eins','ram2'));sh('eins','echo D > /root/stand; sync');ck('nur die Festplatte',do('eins','snap&name=platte')[0]==200)
 ck('Kennzeichen',[(s['name'],bool(s['m'])) for s in vm('eins')['snaps']]==[('platte',False),('ram2',True),('ram',True)]);do('eins','stop');r=rev('eins','platte',1,False);ck('ohne Arbeitsspeicher wird das gesagt',r[0]==409 and 'keinen Arbeitsspeicher' in tx(r))
 ck('zurück zum zweiten',rev('eins','ram2') and cont('eins') and sh('eins','echo $G; cat /root/stand',r'zwei\s+Z'));ck('der neuere ist weg',len(vm('eins')['snaps'])==2)
 do('eins','stop');ck('zurück zum ersten',rev('eins','ram') and cont('eins') and heil('eins'));ck('Platz des zweiten ist frei',f0['dsfree']-free()==d1 and len(vm('eins')['snaps'])==1)
 # verwerfen, nur Festplatte, andere Einstellungen
 do('eins','stop');rev('eins','ram');ck('Zustand verwerfen, Snapshot bleibt',do('eins','discard')[0]==200 and vm('eins')['sus']==0 and f0['dsfree']-free()==d1);ck('nur die Festplatte zurück',rev('eins','ram',0) and boot('eins') and sh('eins','echo $G.; cat /root/stand',r'(?m)^\.\s+A'))
 do('eins','stop');do('eins','mem&to=256');r=rev('eins','ram',1,False);print('      ',tx(r));ck('andere Einstellungen werden erklärt',r[0]==409 and '128 MB' in tx(r));ck('Stand unverändert',vm('eins')['sus']==0 and vm('eins')['prep']<0);do('eins','mem&to=128');ck('danach geht es',rev('eins','ram') and cont('eins') and heil('eins'))
 do('eins','stop');ck('gelöscht',do('eins',f"snapdel&s={sn('eins','ram')}")[0]==200 and ready('eins') and free()==f0['dsfree'])
 # Bedienung am Host
 boot('eins');sh('eins',VOR);q.send('m');q.wait('Snapshots',5);q.send('n');q.wait('Neuer Snapshot',5);q.send('\r');ck('Host fragt nach dem Arbeitsspeicher',q.wait('mit festhalten',5));q.send('j');ck('Host legt ihn an',q.wait('mit RAM',60));q.send('\x1b');do('eins','stop');time.sleep(1);q.send('m');q.wait('mit RAM',5);q.send('z');q.wait('Fortfahren',5);q.send('j');ck('Host fragt beim Zurücksetzen',q.wait('zurückholen',5));q.send('j');ready('eins');q.send('\x1b');ck('Übersicht zeigt angehalten',q.wait('angehalten',10));q.send('s');ck('mit S fortgesetzt',until(lambda:vm('eins')['state']==1,60) and heil('eins'))
 do('eins','stop');ck('VM mit Snapshot löschen',do('eins','delete')[0]==200 and until(lambda:free()==f0['dsfree']+200,10) or print(free(),f0['dsfree']))
if T=='b':
 sh('eins','dd if=/dev/urandom of=/tmp/y bs=1M count=50 2>/dev/null')
 def early():
    r=snap('eins','frueh',False);return r[0]==200 and until(lambda:vm('eins').get('sn',-1)>=0,5)
 ck('begonnen',early());r=[(o,do('eins',o)[0]) for o in('snap&name=x','snap&name=y&mem=1','hold')];ck('solange bleibt anderes gesperrt',all(c==409 for _,c in r) or print(r));ck('danach fertig',until(lambda:'sn' not in vm('eins'),60) and len(vm('eins')['snaps'])==1 and heil('eins'));d1=f0['dsfree']-free()
 early();r=do('eins','stop');ck('Ausschalten bricht ab',r[0]==200 and until(lambda:'sn' not in vm('eins'),10) and len(vm('eins')['snaps'])==1 and f0['dsfree']-free()==d1 and 'ausgeschaltet' in vm('eins').get('sne',''));ck('Arbeitsspeicher ist frei',until(lambda:abs(st()['memfree']-f0['memfree'])<=8,5))
 boot('eins');sh('eins',VOR);early();power();x=vm('eins');ck('Stromausfall beim Anlegen',len(x['snaps'])==1 and x['sus']==0 and f0['dsfree']-free()==d1)
 ck('der ältere gilt noch',rev('eins','frueh') and cont('eins') and heil('eins'));ck('noch einer',snap('eins','spaet'));power();ck('Stromausfall gleich nach dem Anlegen',len(vm('eins')['snaps'])==2 and rev('eins','spaet') and cont('eins') and heil('eins'))
 for n in range(4):
    sh('eins','echo X > /root/stand; dd if=/dev/urandom of=/root/viel bs=1M count=90 2>/dev/null; sync');do('eins','stop');r=rev('eins','spaet',1,False);time.sleep([.1,.4,.8,1.5][n]);p=vm('eins')['prep'];power();ok=ready('eins') and vm('eins')['sus']==1 and cont('eins') and heil('eins');ck(f'Stromausfall beim Zurücksetzen ({p} %)',r[0]==200 and ok)
 # Starten, bevor das Zurücksetzen fertig ist
 sh('eins','dd if=/dev/urandom of=/root/viel bs=1M count=90 2>/dev/null; sync');do('eins','stop');rev('eins','spaet',1,False);do('eins','start');ck('vorgemerkter Start setzt die VM fort',until(lambda:vm('eins')['state']==1,60) and heil('eins'))
 # zu wenig Platz
 n=free()-300;new_('voll',n,64);r=do('eins','snap&name=zuviel&mem=1');ck('ohne genug Platz läuft die VM weiter',r[0]==409 and 'Platz' in tx(r) and heil('eins') and len(vm('eins')['snaps'])==2);do('voll','delete')
 # beschädigter Zustand
 do('eins','stop');rev('eins','spaet');q.kill()
 import struct
 with open(disk,'r+b') as f:
    a=[]
    for c in(64,128):f.seek((135168+c)*512);a.append(f.read(16+64*64))
    b=max(a,key=lambda b:struct.unpack_from('<I',b,12)[0]);e=[struct.unpack_from('<4B2I2Q',b,16+64*k) for k in range(64)];e=max((x for x in e if x[0] and x[1]>=32),key=lambda x:x[5]);f.seek((135168+e[6])*512+3000);o=f.read(1);f.seek(-1,1);f.write(bytes([o[0]^1]))
 up_();r=do('eins','start');ck('beschädigter Zustand wird erkannt',r[0]==409 and 'beschädigt' in tx(r));ck('verwerfen und normal starten',do('eins','discard')[0]==200 and boot('eins') and sh('eins','cat /root/stand','A'))
 sh('eins',VOR+'; dd if=/dev/urandom of=/tmp/y bs=1M count=50 2>/dev/null');n=len(vm('eins')['snaps']);early();q.send('p');q.wait('F = laufende',5);q.send('f');ck('Host-Ende bricht ab und hält die VM an',until(lambda:q.p.poll() is not None,60));up_();ck('danach läuft sie weiter',until(lambda:vm('eins')['state']==1,60) and heil('eins'));ck('kein halber Snapshot',len(vm('eins')['snaps'])==n)
if T=='c':
 # unter Last: Festplatte und Arbeitsspeicher müssen zum selben Augenblick gehören
 sh('eins','cat > /tmp/l <<X\ni=0; while :; do i=\\$((i+1)); dd if=/dev/urandom of=/root/w bs=64k count=60 2>/dev/null; md5sum /root/w > /root/w.md5; md5sum /root/w > /tmp/w.md5; sync; echo 3 > /proc/sys/vm/drop_caches; md5sum -c /root/w.md5 >/dev/null 2>&1 || echo FEHLT >> /tmp/f; md5sum -c /tmp/w.md5 >/dev/null 2>&1 || echo FEHLT >> /tmp/f; echo \\$i > /tmp/r; done\nX\nsh /tmp/l & true')
 gut=lambda:sh('eins','a=$(cat /tmp/r); sleep 5; b=$(cat /tmp/r); [ $b -gt $a ] && echo RUNDEN $b; cat /tmp/f; echo e','(?m)^RUNDEN \\d+\\s+cat:[^\n]*\\s+e',90)
 ck('Last läuft',sh('eins','while [ ! -s /tmp/r ]; do sleep 1; done; echo da','(?m)^da',60));bad1=0     # sonst fehlt der Zähler im ersten Snapshot
 for n in range(6):time.sleep(random.random()*2);bad1+=not snap('eins',f's{n}')
 ck('sechs Snapshots unter Last',not bad1 and gut());bad1=0
 for n in(5,3,2,0,0,0):do('eins','stop');bad1+=not rev('eins',f's{n}') or not cont('eins') or not gut()
 ck('sechsmal zurückgesetzt, die Last läuft fehlerfrei weiter',not bad1);sh('eins','kill %2; kill $(pgrep -f /tmp/l); sync');do('eins','stop');ck('Dateisystem ist heil',boot('eins') and sh('eins','dmesg | grep -i -c "ext4.*error"','(?m)^0'))
q.kill();print('Fehler:',bad);sys.exit(bad>0)
