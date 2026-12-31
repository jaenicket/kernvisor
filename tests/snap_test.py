"""Snapshots und Klone über die Weboberfläche, auch mit Stromausfall mitten im Zurücksetzen.   Aufruf: snap_test.py"""
import sys;sys.argv=['snap_test.py','e1000-snap'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda i,o:req('POST',f'/api/vm?op={o}&i={i}',b'');SN=lambda n,s:next(x['s'] for x in vm(n)['snaps'] if x['name']==s)
i=json.loads(req('POST','/api/new?name=eins&mem=128&disk=600&guest=0',b'')[1])['i'];do(i,'start')
def up(n,t=60):return see(vm(n)['i'],r'~ # *$|\n/[^\n]*# *$',t)
mk=100
def sh(n,c,p='',t=60):                            # Befehl ausführen, auf eine eindeutige Marke warten, dann die Ausgabe prüfen
    global mk;mk+=1;typ(vm(n)['i'],f'clear; {c}; echo M$(({mk}+0))M\\r'.replace('\\r',chr(13)));ok=see(vm(n)['i'],f'(?m)^M{mk}M',t);x=text(vm(n)['i']);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
def boot(n):do(vm(n)['i'],'start');return see(vm(n)['i'],r'Start Nr\. \d+',60) and time.sleep(2) is None
def off(n):
    r=do(vm(n)['i'],'down');ok=until(lambda:vm(n)['state']==0,40)
    if not ok:print(r,vm(n),text(vm(n)['i']),req('GET','/api/log')[1].decode()[-600:])
    return ok
ck('VM läuft',see(i,r'Start Nr\. 1[^0-9]',90));time.sleep(1)
ck('Stand A geschrieben',sh('eins','dd if=/dev/urandom of=a bs=1M count=120 2>/dev/null; md5sum a > a.md5; echo A > stand; sync; md5sum -c a.md5','',90))
r=do(i,'snap&name=laufend');ck('Snapshot im laufenden Betrieb',r[0]==200 and len(vm('eins')['snaps'])==1);frei=st()['dsfree']
t=time.time();ck('Stand B überschreibt A',sh('eins','dd if=/dev/urandom of=a bs=1M count=120 conv=notrunc 2>/dev/null; echo B > stand; md5sum a > a.md5; sync','',120));print(f'       120 MB mit Snapshot in {time.time()-t:.0f} s')
ck('herunterfahren',off('eins'));ck('zweiter Snapshot',do(i,'snap&name=mitte')[0]==200)
ck('Snapshot löschen und zurücksetzen brauchen eine ausgeschaltete VM',boot('eins') and do(i,f"revert&s={SN('eins','laufend')}")[0]==409 and do(i,f"snapdel&s={SN('eins','mitte')}")[0]==409)
ck('Stand C',sh('eins','echo C > stand; rm a; sync','',60) and off('eins'))
ck('Klon angelegt',do(i,'clone&name=kopie')[0]==200 and vm('kopie')['mac']!=vm('eins')['mac']);ck('Vorlage ist beim Klonen gesperrt',do(i,'start')[0]==409 or vm('kopie')['prep']<0);ck('Klon fertig',until(lambda:vm('kopie')['prep']<0,60))
ck('Klon hat Stand C',boot('kopie') and sh('kopie','cat stand; hostname',r'(?m)^C\n'));off('kopie')
do(i,f"revert&s={SN('eins','mitte')}");until(lambda:vm('eins')['prep']<0);ck('zurück zu „mitte“: Stand B, Daten heil',boot('eins') and sh('eins','cat stand; md5sum -c a.md5',r'(?m)^B\na: OK',60));off('eins')
do(i,f"revert&s={SN('eins','laufend')}");time.sleep(.25);x=vm('eins')['prep'];q.kill();print(f'       Stromausfall bei {x} %')
q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:not login(),10)
ck('nach dem Stromausfall läuft das Zurücksetzen weiter',until(lambda:vm('eins')['prep']<0) and [s['name'] for s in vm('eins')['snaps']]==['laufend'])
ck('zurück zu „laufend“: Stand A, Daten heil',boot('eins') and sh('eins','cat stand; md5sum -c a.md5',r'(?m)^A\na: OK',60))
ck('einziger Snapshot lässt sich im Betrieb löschen',do(i,f"snapdel&s={SN('eins','laufend')}")[0]==200 and not vm('eins')['snaps'] and sh('eins','echo D > stand; sync; cat stand',r'(?m)^D\n'));off('eins')
for n in('s1','s2','s3'):do(i,'snap&name='+n);boot('eins');sh('eins',f'echo nach-{n} > stand; dd if=/dev/urandom of={n} bs=1M count=20 2>/dev/null; md5sum {n} > {n}.md5; sync','');off('eins')
do(i,f"snapdel&s={SN('eins','s2')}");ck('mittlerer Snapshot gelöscht',until(lambda:vm('eins')['prep']<0) and [s['name'] for s in vm('eins')['snaps']]==['s3','s1'])
do(i,f"revert&s={SN('eins','s1')}");until(lambda:vm('eins')['prep']<0);ck('zurück zu s1 über die Lücke hinweg',boot('eins') and sh('eins','cat stand; ls; md5sum -c a.md5',r'(?m)^D\n[^#]*a: OK') and 's2' not in text(vm('eins')['i']));off('eins')
f0=st()['dsfree'];ck('VM löschen gibt auch die Snapshots frei',do(i,'delete')[0]==200 and st()['dsfree']-f0>=1200)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
