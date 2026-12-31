"""Speicher-Überbelegung: mehr zugesagter RAM als physisch frei, Belegung erst bei Bedarf.
Aufruf: overcommit_test.py
Startet mehrere VMs, deren zugesagter Arbeitsspeicher zusammen den freien Speicher des Hosts übersteigt,
und zeigt, dass sie trotzdem laufen und der Host noch reichlich Speicher frei hat (leere Seiten werden geteilt)."""
import sys,re,json,time
sys.argv=['overcommit_test.py','e1000e-overcommit']
src=open('web_test.py').read()
kopf=src[src.index('from h import'):src.index('o=lambda *a,i=None')].replace("uefi='uefi' in v","uefi=False")
exec(kopf)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(.5)
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
login()
bad=0
def ck(name,ok):
    global bad
    print(('OK    ' if ok else 'FEHLER')+' '+name);bad+=0 if ok else 1
def frei():return st()['memfree']
total=st()['memtotal'];f0=frei()
print(f'      Host: {f0} MB von {total} MB frei')
N=6;MB=1024;zugesagt=N*MB
ids=[]
for n in range(N):
    r=req('POST',f'/api/new?name=u{n}&mem={MB}&disk=0&guest=0',b'')
    if r[0]!=200:print('Anlegen scheiterte:',r[0],r[1][:80]);break
    ids.append(json.loads(r[1])['i'])
ck(f'{N} VMs mit je {MB} MB angelegt (zusammen {zugesagt} MB zugesagt)',len(ids)==N)
for i in ids:req('POST',f'/api/vm?op=start&i={i}',b'')
def laeuft(i):return next((v for v in st()['vms'] if v['i']==i and v['state']==1),None) is not None
ok=all(until(lambda i=i:laeuft(i),60) for i in ids)
ck(f'alle {N} VMs laufen, obwohl {zugesagt} MB zugesagt mehr sind als die {f0} MB freien',ok)
time.sleep(3);f1=frei()
print(f'      Nach dem Start noch {f1} MB frei (zugesagt waren {zugesagt} MB)')
ck('ohne Überbelegung unmöglich: zugesagter RAM übersteigt den gesamten Host-Speicher',zugesagt>total)
ck('der Host hat noch reichlich Speicher frei, leere Gastseiten werden geteilt',f1>total-N*64)
# Eine VM wieder entfernen: da kaum Speicher belegt war, ändert sich wenig -> Belegung geschah nur bei Bedarf
req('POST',f'/api/vm?op=stop&i={ids[0]}',b'');time.sleep(2);req('POST',f'/api/vm?op=delete&i={ids[0]}',b'')
time.sleep(2);f2=frei()
ck('eine Vom-Gast kaum berührte VM gab beim Entfernen nur wenig Speicher frei (Belegung nur bei Bedarf)',f2-f1<MB)
for i in ids[1:]:req('POST',f'/api/vm?op=stop&i={i}',b'')
print(f'[overcommit] Fehler: {bad}')
sys.exit(1 if bad else 0)
