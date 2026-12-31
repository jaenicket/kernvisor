"""Speicher je VM: garantierte Reservierung und Obergrenze.
Aufruf: reserve_test.py
Prueft drei Dinge:
 1. Zusagen bleiben erfuellbar: eine zweite VM mit grosser Reservierung startet erst, wenn die Summe passt.
 2. Die Weboberflaeche nimmt nur sinnvolle Werte an (Reservierung <= RAM, Obergrenze zwischen Reservierung und RAM).
 3. Eine Obergrenze wirkt: der tatsaechlich belegte Speicher einer VM bleibt unter ihrer Grenze."""
import sys,re,json,time
sys.argv=['reserve_test.py','e1000e-reserve']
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
def vm(i):return next((v for v in st()['vms'] if v['i']==i),None)
def laeuft(i):v=vm(i);return v is not None and v['state']==1
def used(i):v=vm(i);return v['used'] if v else 0
total=st()['memtotal'];f0=st()['memfree']
print(f'      Host: {f0} MB von {total} MB frei')

# --- 1. Reservierung: Zusagen bleiben erfuellbar -----------------------------
gross=(total//2//2)*2+200                       # etwas mehr als die Haelfte des Hosts, auf 2 MB gerundet
a=json.loads(req('POST',f'/api/new?name=res-a&mem={gross}&disk=0&guest=0',b'')[1])['i']
b=json.loads(req('POST',f'/api/new?name=res-b&mem={gross}&disk=0&guest=0',b'')[1])['i']
ck('Reservierung gesetzt (VM A)',req('POST',f'/api/vm?op=reserve&i={a}&to={gross}',b'')[0]==200)
ck('Reservierung gesetzt (VM B)',req('POST',f'/api/vm?op=reserve&i={b}&to={gross}',b'')[0]==200)
ck('erste VM mit grosser Reservierung startet',req('POST',f'/api/vm?op=start&i={a}',b'')[0]==200 and until(lambda:laeuft(a),60))
rb=req('POST',f'/api/vm?op=start&i={b}',b'')
rbt=rb[1].decode('utf-8','ignore') if isinstance(rb[1],(bytes,bytearray)) else rb[1]
ck('zweite grosse Reservierung abgelehnt: beide Zusagen passen nicht zusammen in den Host',rb[0]!=200 and ('arantie' in rbt or 'bersteig' in rbt))
ck('VM B danach aus',not laeuft(b))
ck('Reservierung von B auf einen kleinen Wert gesenkt',req('POST',f'/api/vm?op=reserve&i={b}&to=64',b'')[0]==200)
ck('mit passender Reservierung startet B nun',req('POST',f'/api/vm?op=start&i={b}',b'')[0]==200 and until(lambda:laeuft(b),60))
req('POST',f'/api/vm?op=stop&i={a}',b'');req('POST',f'/api/vm?op=stop&i={b}',b'')
time.sleep(2);req('POST',f'/api/vm?op=delete&i={a}',b'');req('POST',f'/api/vm?op=delete&i={b}',b'')
time.sleep(2)

# --- 2. Weboberflaeche prueft die Werte --------------------------------------
c=json.loads(req('POST','/api/new?name=grenz&mem=512&disk=0&guest=0',b'')[1])['i']
ck('Reservierung groesser als der RAM der VM abgelehnt',req('POST',f'/api/vm?op=reserve&i={c}&to=600',b'')[0]!=200)
ck('Reservierung 256 MB angenommen',req('POST',f'/api/vm?op=reserve&i={c}&to=256',b'')[0]==200)
ck('Obergrenze unter der Reservierung abgelehnt',req('POST',f'/api/vm?op=limit&i={c}&to=128',b'')[0]!=200)
ck('Obergrenze ueber dem RAM der VM abgelehnt',req('POST',f'/api/vm?op=limit&i={c}&to=600',b'')[0]!=200)
ck('Obergrenze 384 MB angenommen',req('POST',f'/api/vm?op=limit&i={c}&to=384',b'')[0]==200)
v=vm(c);ck('Werte stehen im Zustand',v['reserve']==256 and v['limit']==384)
req('POST',f'/api/vm?op=reserve&i={c}&to=0',b'');req('POST',f'/api/vm?op=limit&i={c}&to=0',b'')
req('POST',f'/api/vm?op=delete&i={c}',b'');time.sleep(2)

# --- 3. Obergrenze wirkt: Belegung bleibt unter der Grenze -------------------
# Erst eine VM ohne Grenze starten und ihren Bedarf messen, dann eine Zwillings-VM darunter deckeln.
frei=json.loads(req('POST','/api/new?name=frei&mem=512&disk=0&guest=0',b'')[1])['i']
req('POST',f'/api/vm?op=start&i={frei}',b'');until(lambda:laeuft(frei),60);time.sleep(6)
uf=used(frei)
print(f'      Ungedeckelte VM belegt nach dem Hochfahren {uf} MB')
grenze=max(64,((uf//2)//2)*2)                    # Hälfte des gemessenen Bedarfs, auf 2 MB gerundet, mind. 64
cap=json.loads(req('POST','/api/new?name=cap&mem=512&disk=0&guest=0',b'')[1])['i']
req('POST',f'/api/vm?op=limit&i={cap}&to={grenze}',b'')
req('POST',f'/api/vm?op=start&i={cap}',b'');until(lambda:laeuft(cap),60)
hoch=0
for _ in range(10):time.sleep(1.5);hoch=max(hoch,used(cap))
print(f'      Gedeckelte VM (Grenze {grenze} MB) belegte hoechstens {hoch} MB')
ck('die gedeckelte VM bleibt in jeder Messung unter ihrer Obergrenze',hoch<=grenze+2)
ck('die gedeckelte VM laeuft trotz der Grenze weiter',laeuft(cap))
if uf>grenze+2:ck('die Obergrenze greift wirklich: weniger belegt als die ungedeckelte VM',hoch<uf)
else:print('      Hinweis: die ungedeckelte VM blieb selbst unter der Grenze, der Deckel wurde nicht beansprucht')
req('POST',f'/api/vm?op=stop&i={frei}',b'');req('POST',f'/api/vm?op=stop&i={cap}',b'')
time.sleep(2);req('POST',f'/api/vm?op=delete&i={frei}',b'');req('POST',f'/api/vm?op=delete&i={cap}',b'');time.sleep(2)

# Harte Grenze deutlich unter dem Bedarf: der Gast darf nie mehr belegen, auch wenn er mehr braucht.
hart=json.loads(req('POST','/api/new?name=hart&mem=512&disk=0&guest=0',b'')[1])['i']
req('POST',f'/api/vm?op=limit&i={hart}&to=16',b'')
req('POST',f'/api/vm?op=start&i={hart}',b'');until(lambda:vm(hart) is not None,60)
spitze=0
for _ in range(12):time.sleep(2);spitze=max(spitze,used(hart))
zust=vm(hart)['state'] if vm(hart) else -1
print(f'      Gast mit harter Grenze 16 MB: hoechstens {spitze} MB belegt, Zustand {zust}')
ck('die harte Grenze haelt in jeder Messung (nie mehr als 16 MB belegt)',spitze<=18)
req('POST',f'/api/vm?op=stop&i={hart}',b'')
print(f'[reserve] Fehler: {bad}')
sys.exit(1 if bad else 0)
