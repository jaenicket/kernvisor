"""Überblick: die Live-Werte, aus denen die Weboberfläche den Gesamtüberblick aller VMs baut.
Aufruf: overview_test.py
Prueft, dass /api/state je VM Status, CPU, belegten Speicher sowie Festplatten- und Netz-Zaehler
liefert und dass diese Zaehler unter Last tatsaechlich wachsen, dazu die Host-Summen."""
import sys,re,json,time
sys.argv=['overview_test.py','e1000e-overview']
src=open('web_test.py').read()
kopf=src[src.index('from h import'):src.index('o=lambda *a,i=None')].replace("uefi='uefi' in v","uefi=False")
exec(kopf)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(.5)
jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
bad=0
def ck(name,ok):
    global bad
    print(('OK    ' if ok else 'FEHLER')+' '+name);bad+=0 if ok else 1
def vm(s,i):return next((v for v in s['vms'] if v['i']==i),None)

s=st()
# Host-Summen, die der Überblick oben zeigt
for k in('memtotal','memfree','memcommit','dstotal','dsfree','cores','up'):
    ck(f'Host-Wert {k} vorhanden',k in s and isinstance(s[k],int))

i=json.loads(req('POST','/api/new?name=mess&mem=512&disk=512&guest=0',b'')[1])['i']
# Felder schon vor dem Start da (ausgeschaltet)
v=vm(st(),i)
for k in('state','cpu','used','rd','wr','rx','tx','mem','reserve','limit'):
    ck(f'VM-Wert {k} vorhanden',k in v and isinstance(v[k],int))
req('POST',f'/api/vm?op=start&i={i}',b'')
ck('VM läuft',until(lambda:(vm(st(),i) or {}).get('state')==1,60))
# Gast hochfahren lassen, dabei entstehen Festplatten- und Netzverkehr (Start, DHCP)
time.sleep(12)
a=vm(st(),i)
print(f'      gelesen {a["rd"]} B, geschrieben {a["wr"]} B, empfangen {a["rx"]} B, gesendet {a["tx"]} B, CPU {a["cpu"]} %')
ck('Festplatten-Zähler zeigt gelesene Daten (Start von der Platte)',a['rd']>0)
ck('Netz-Zähler zeigt Verkehr (DHCP und ARP)',a['rx']+a['tx']>0)
ck('belegter Speicher wird gemeldet und ist plausibel',0<a['used']<=a['mem'])
# Zaehler sind kumulativ: ueber die Zeit nicht kleiner
b=vm(st(),i)
ck('Festplatten-Zähler wächst oder bleibt gleich (kumulativ)',b['rd']>=a['rd'] and b['wr']>=a['wr'])
ck('Netz-Zähler wächst oder bleibt gleich (kumulativ)',b['rx']>=a['rx'] and b['tx']>=a['tx'])
req('POST',f'/api/vm?op=stop&i={i}',b'')
print(f'[overview] Fehler: {bad}')
sys.exit(1 if bad else 0)
