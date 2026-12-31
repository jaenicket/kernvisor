"""Aktualisierung mit angehaltener VM und Snapshot mit Arbeitsspeicher aus einer älteren Version: Beides läuft unter der neuen weiter.
Aufruf: altstand_test.py <ISO der älteren Version, ab 0.58>"""
import sys;ALT=sys.argv[1];sys.argv=['altstand_test.py','e1000-altstand'];src=open('web_test.py').read();kopf=src[src.index('from h import'):src.index("o=lambda *a,i=None")].replace("new='../build/kernvisor.iso'",f"new='{ALT}'").replace('KernVisor 0.67','KernVisor');exec(kopf)
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
ALTB=float(st()['version'])>=0.59;print('       ältere Version',st()['version'])
do=lambda o,b=b'':req('POST',f'/api/vm?op={o}&i=0',b);Zu=lambda:vm('a');mk=100
def run(c,p='',t=60):
    global mk;mk+=1;typ(0,f'clear; {c}; echo M$(({mk}+0))M\r');ok=see(0,f'(?m)^M{mk}M',t) and re.search(p,text(0)) is not None
    if not ok:print(text(0))
    return ok
req('POST','/api/new?name=a&mem=256&disk=64&guest=0',b'');until(lambda:Zu()['prep']<0,60);do('start');ck('VM läuft',see(0,r'root@a',90));time.sleep(1.5)
gut='md5sum -c /tmp/s; echo wert $W';ck('Daten nur im Arbeitsspeicher',run('W=merke-42; dd if=/dev/urandom of=/tmp/r bs=1M count=60; md5sum /tmp/r > /tmp/s'))
do('snap&name=eins&mem=1');ck('Snapshot mit Arbeitsspeicher',until(lambda:'sn' not in Zu() and any(s['m'] for s in Zu()['snaps']),90));ck('danach geändert',run('W=neu-7'))
do('hold');ck('angehalten',until(lambda:Zu()['sus']==1,60));q.kill()
q=inst('../build/kernvisor.iso');q.send('\r');q.wait('aktualisieren',5);q.send('a');ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen',60));q.kill()
q=Q(v+'-n',*D,*N,mem='3072');menu(q,1);q.wait('N Neu',60);q.wait(r'10\.0\.2\.15',30);until(lambda:(login(),True)[1],20);print('       jetzt Version',st()['version'],'VM',Zu()['sus'])
do('start');ck('angehaltene VM läuft weiter',until(lambda:Zu()['state']==1 and not Zu()['sus'],60) and run(gut,'(?s)r: OK.*wert neu-7'));ck('Ballon bleibt aktiv' if ALTB else 'ohne Ballon, denn das Gerät gab es damals nicht',until(lambda:(Zu()['bal']>=0)==ALTB,20))
do('stop');time.sleep(1);s=Zu()['snaps'][0]['s'];print('      ',do(f'revert&s={s}&mem=1'));until(lambda:Zu()['prep']<0 and Zu()['sus']==1,90);do('start')
ck('Snapshot mit Arbeitsspeicher läuft weiter',until(lambda:Zu()['state']==1 and not Zu()['sus'],60) and run(gut,'(?s)r: OK.*wert merke-42'))
typ(0,'clear; reboot\r');time.sleep(8);ck('nach dem Neustart mit Ballon',see(0,r'root@a',90) and until(lambda:Zu()['bal']>=0,20));time.sleep(1.5)
ck('Daten',run('W=merke-9; dd if=/dev/urandom of=/tmp/r bs=1M count=60; md5sum /tmp/r > /tmp/s'));do('hold');ck('erneut angehalten',until(lambda:Zu()['sus']==1,60));do('start')
ck('läuft weiter, Ballon bleibt aktiv',until(lambda:Zu()['state']==1 and not Zu()['sus'],60) and run(gut,'(?s)r: OK.*wert merke-9') and Zu()['bal']>=0)
q.kill();print('Fehler:',bad);sys.exit(bad>0)
