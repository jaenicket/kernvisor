"""Netzwerk-Tempo je VM: die ausgehende Bandbreite einer VM lässt sich begrenzen.
Aufruf: netcap_test.py
Eine VM stellt eine 8-MB-Datei bereit. Der Test misst, wie schnell sie der Host herunterlädt
(das ist der ausgehende Verkehr der VM), erst ohne Grenze, dann mit einer deutlich kleineren Grenze,
und zum Schluss wieder ohne. Die Grenze muss den Durchsatz hörbar drücken und danach wieder freigeben."""
import sys,re,json,time
import urllib.request as u
sys.argv=['netcap_test.py','e1000e-netcap']
src=open('web_test.py').read()
kopf=src[src.index('from h import'):src.index('o=lambda *a,i=None')].replace("uefi='uefi' in v","uefi=False")
exec(kopf)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(.5)
jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
bad=0
def ck(name,ok):
    global bad
    print(('OK    ' if ok else 'FEHLER')+' '+name);bad+=0 if ok else 1
# Erste VM -> bekommt 10.0.2.16, erreichbar über den weitergeleiteten Port P+1
i=json.loads(req('POST','/api/new?name=quelle&mem=256&disk=0&guest=0',b'')[1])['i']
req('POST',f'/api/vm?op=start&i={i}',b'')
ck('Quell-VM läuft',see(i,r'eth0, 10\.0\.2\.16',60))
typ(i,'mkdir /tmp/w; dd if=/dev/urandom of=/tmp/w/x bs=1M count=16 2>/dev/null; md5sum /tmp/w/x | cut -c1-32 > /tmp/w/s; httpd -h /tmp/w; echo bereit-$((2+2))\r')
ck('Datei bereitgestellt',see(i,r'\nbereit-4',30))
def fetch(n):return u.urlopen(f'http://127.0.0.1:{P+1}/{n}',timeout=90).read()
soll=__import__('hashlib').md5(fetch('x')).hexdigest()  # Aufwärmen und Prüfsumme
ok_md5=soll==fetch('s').decode().strip()
ck('Datei unverändert geladen',ok_md5)
def mbit():
    best=0
    for _ in range(2):
        t=time.time();x=fetch('x');dt=time.time()-t
        if dt>0:best=max(best,len(x)/dt/1e6*8)
    return best
r0=mbit();print(f'      ohne Grenze: {r0:.1f} MBit/s')
ck('ohne Grenze fließt der Verkehr',r0>1)
cap=max(5,int(r0/4))
ck('Grenze gesetzt',req('POST',f'/api/vm?op=netcap&i={i}&to={cap}',b'')[0]==200)
ck('Grenze steht im Zustand',next(v for v in st()['vms'] if v['i']==i)['netcap']==cap)
time.sleep(2)
r1=mbit();print(f'      mit Grenze {cap} MBit/s: {r1:.1f} MBit/s')
ck('die Grenze drückt den Durchsatz deutlich',r1<r0*0.75)
ck('der Durchsatz bleibt in der Nähe der Grenze',r1<=cap*1.8)
ck('die Daten bleiben trotz Grenze unverändert',__import__('hashlib').md5(fetch('x')).hexdigest()==soll)
req('POST',f'/api/vm?op=netcap&i={i}&to=0',b'');time.sleep(2)
r2=mbit();print(f'      Grenze wieder weg: {r2:.1f} MBit/s')
ck('ohne Grenze fließt es wieder schneller',r2>r1*1.3)

# --- Ankommender Verkehr: eine zweite VM lädt von der ersten herunter, ihre Grenze bremst den Empfang ---
SZ=len(fetch('x'))*8/1e6   # Größe der Datei in MBit
j=json.loads(req('POST','/api/new?name=senke&mem=256&disk=0&guest=0',b'')[1])['i']
req('POST',f'/api/vm?op=start&i={j}',b'')
ck('Senke-VM läuft',see(j,r'eth0, 10\.0\.2\.17',60))
cnt=[100]
def dl():
    cnt[0]+=1;mk=cnt[0]
    t=time.time();typ(j,f'clear; wget -qO /dev/null http://10.0.2.16/x; echo FERTIG-$(({mk}))\r');ok=see(j,f'FERTIG-{mk}',120);dt=time.time()-t
    return (SZ/dt if ok and dt>0 else 0),ok
d0,ok0=dl();print(f'      Empfang ohne Grenze: {d0:.1f} MBit/s')
ck('Download ohne Grenze gelingt',ok0 and d0>1)
capin=15
req('POST',f'/api/vm?op=netcap&i={j}&to={capin}',b'');time.sleep(2)
d1,ok1=dl();print(f'      Empfang mit Grenze {capin} MBit/s: {d1:.1f} MBit/s')
ck('die Grenze bremst auch den ankommenden Verkehr deutlich',ok1 and d1<d0*0.6)
ck('der ankommende Durchsatz bleibt in der Nähe der Grenze',d1<=capin*2.5)
req('POST',f'/api/vm?op=netcap&i={j}&to=0',b'');time.sleep(2)
d2,ok2=dl();print(f'      Empfang ohne Grenze: {d2:.1f} MBit/s')
ck('ohne Grenze empfängt die VM wieder schneller',ok2 and d2>d1*1.3)

req('POST',f'/api/vm?op=stop&i={j}',b'');req('POST',f'/api/vm?op=stop&i={i}',b'')
print(f'[netcap] Fehler: {bad}')
sys.exit(1 if bad else 0)
