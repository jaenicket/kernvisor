"""Ressourcenpools: Speicher je VM-Gruppe reservieren und begrenzen. Prüft Grenze beim Start, Reservierung gegenüber anderen VMs,
Wechsel der Gruppe im Betrieb, Eingaben, Rechte, Sichern und Einlesen, Neustart. Dazu die Alarme für VM-Fehler und Snapshots.
Aufruf: pool_test.py"""
import sys;sys.argv=['pool_test.py','e1000-pool'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
neu=lambda n,m,d=0:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
def do(i,op,b=b''):r=req('POST',f'/api/vm?i={i}&op={op}',b);return r[0],json.loads(r[1] or b'{}').get('text','')
def pool(n,r,l):x=req('POST',f'/api/pool?reserve={r}&limit={l}',n.encode());return x[0],json.loads(x[1] or b'{}').get('text','')
P_=lambda n:next((p for p in st()['pools'] if p['name']==n),None)
S_=lambda n:vm(n)['state'];al=lambda w:next((a for a in st()['alarms'] if w in a['text']),None)
log=lambda:req('GET','/api/log')[1].decode('utf-8','replace')
def zeig(n,ok,*x):
    if not ck(n,ok):print('      ',*x)
G='Büro Süd'
a,b,c=neu('eins',256),neu('zwei',256),neu('frei',256)
for i in(a,b):do(i,'group',G.encode())
ck('zu Beginn gibt es keinen Pool',st()['pools']==[])
# --- Grenze
r=pool(G,0,400);zeig('Grenze für die Gruppe gesetzt',r[0]==200 and P_(G)['limit']==400,r,st()['pools'])
r=do(a,'start');zeig('erste VM startet innerhalb der Grenze',r[0]==200 and until(lambda:S_('eins')==1),r)
zeig('der Pool zählt zugesagten und belegten Speicher',P_(G)['commit']==256 and until(lambda:0<P_(G)['used']<=256,20),P_(G))
r=do(b,'start');zeig('zweite VM bleibt aus und nennt den Grund',r[0]==409 and '400 MB' in r[1] and '256 MB' in r[1] and S_('zwei')!=1,r)
r=do(c,'start');zeig('eine VM außerhalb der Gruppe startet weiter',r[0]==200 and until(lambda:S_('frei')==1),r)
r=do(c,'group',G.encode());zeig('laufende VM kann die Grenze nicht durch Gruppenwechsel umgehen',r[0]==409 and vm('frei')['group']=='',r)
r=pool(G,0,200);zeig('Grenze unter den laufenden VMs wird abgelehnt',r[0]==409 and P_(G)['limit']==400,r)
r=pool(G,0,512);zeig('nach dem Anheben startet auch die zweite',r[0]==200 and do(b,'start')[0]==200 and until(lambda:S_('zwei')==1),r)
do(a,'stop');zeig('eine ausgeschaltete VM gibt ihren Anteil zurück',until(lambda:P_(G)['commit']==256,10),P_(G))
# --- Eingaben
ck('Reservierung über der Grenze abgelehnt',pool(G,600,512)[0]==409)
ck('ein Pool ohne Namen wird abgelehnt',pool('',0,64)[0]==409)
ck('unerfüllbare Reservierung abgelehnt',pool(G,st()['memtotal']+500,0)[0]==409 and P_(G)['reserve']==0)
# --- Reservierung hält Speicher frei, auch wenn in der Gruppe nichts läuft
for i in(b,c):do(i,'stop')
until(lambda:S_('zwei')==0 and S_('frei')==0,10);frei=st()['memfree'];big=(frei-300)//2*2;R=big-200
r=pool(G,R,0);zeig('große Reservierung angenommen',r[0]==200 and P_(G)['reserve']==R,r,frei)
do(c,'mem&to=512');do(c,'reserve&to=512')
rest=st()['memtotal']-96-R
r=do(c,'start');zeig('eine fremde Garantie passt daneben nur, wenn Platz bleibt',(r[0]==200)==(512<=rest),r,rest);do(c,'stop')
do(c,'reserve&to=0');do(c,'mem&to=2048');do(c,'start')
if until(lambda:S_('frei')==1,20):
    see(c,r'root@frei',90);time.sleep(2);typ(c,'mount -o remount,size=1900m /tmp; dd if=/dev/urandom of=/tmp/w bs=1M count=20; while cat /tmp/w; do :; done > /tmp/z\r');lo=1<<30
    e=time.time()+120
    while time.time()<e and S_('frei')==1:lo=min(lo,st()['memfree']);time.sleep(1)
    lo=min(lo,st()['memfree']);print('       frei mindestens',lo,'MB, reserviert',R,'MB, Zustand',S_('frei'),vm('frei')['err'])
    ck('eine fremde VM drängt nie in den reservierten Speicher',lo>=R-2)
    ck('die fremde VM hat den übrigen Speicher wirklich beansprucht',lo<R+64)
else:ck('VM für die Lastprobe startet',False)
# --- Alarm: VM-Fehler
ck('VM-Fehler löst einen kritischen Alarm mit Name aus',S_('frei')==3 and until(lambda:(al('(frei)') or {}).get('sev')==3 and al('(frei)')['vm']==c,8))
do(c,'stop');ck('nach dem Ausschalten kommt die Entwarnung',until(lambda:al('(frei)') is None,8) and '(frei) meldet keinen Fehler mehr' in log())
r=do(a,'start');zeig('die Gruppe nutzt ihren reservierten Speicher',r[0]==200 and until(lambda:S_('eins')==1),r);do(a,'stop')
# --- Alarm: Snapshot
pool(G,0,0);ck('mit 0 und 0 verschwindet der Pool, die Gruppe bleibt',P_(G) is None and vm('eins')['group']==G)
d=neu('schnapp',256,32);until(lambda:vm('schnapp')['prep']<0);do(d,'start');until(lambda:S_('schnapp')==1);time.sleep(6)
r=do(d,'snap&name=weg&mem=1');do(d,'stop');zeig('abgebrochener Snapshot löst einen Alarm aus',r[0]==200 and until(lambda:(al('Snapshot von VM') or {}).get('sev')==2,10),r,st()['alarms'],log()[-500:])
until(lambda:S_('schnapp')==0,10);do(d,'start');until(lambda:S_('schnapp')==1);time.sleep(6);r=do(d,'snap&name=gut&mem=1')
zeig('ein gelungener Snapshot nimmt den Alarm zurück',r[0]==200 and until(lambda:al('Snapshot von VM') is None and len(vm('schnapp')['snaps'])==1,90),r,st()['alarms'],log()[-500:]);do(d,'stop')
# --- höchstens 8, Sichern, Einlesen, Rechte, Neustart
ck('acht Pools passen, der neunte wird freundlich abgelehnt',all(pool(f'p{k}',0,100+2*k)[0]==200 for k in range(8)) and pool('p8',0,100)[0]==409)
for k in range(8):pool(f'p{k}',0,0)
pool(G,128,1024);cfg=req('GET','/api/config')[1];ck('der Pool steht in der gesicherten Datei',json.loads(cfg)['pools']==[{'reserve':128,'limit':1024,'name':G}])
pool(G,0,0);ck('und kommt beim Einlesen zurück',req('POST','/api/config',cfg)[0]==200 and (P_(G) or {}).get('reserve')==128)
mac=vm('frei')['mac'];req('POST','/api/usernew?name=gast&role=1&only=1',b'gast-12345');u=next(x['u'] for x in st()['users'] if x['name']=='gast');req('POST',f'/api/uservms?u={u}&only=1',mac.encode())
login(b'gast\ngast-12345');ck('ein eingeschränktes Konto sieht fremde Pools nicht und ändert keine',st()['pools']==[] and pool(G,0,0)[0]==403);login()
q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
ck('der Pool übersteht den Neustart',(P_(G) or {}).get('limit')==1024 and P_(G)['reserve']==128)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
