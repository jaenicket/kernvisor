"""Host-Einstellungen sichern: /api/config liefert eine lesbare JSON-Datei mit den Host-Einstellungen,
ohne Passwörter und Schlüssel, mit Download-Kopf, nur für Verwaltungskonten, auch über den Neustart hinweg.
Aufruf: config_test.py"""
import sys;sys.argv=['config_test.py','e1000-config'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
def cfg():                                       # GET /api/config samt Kopfzeilen
    c=S('127.0.0.1',P,timeout=30);c.request('GET','/api/config',None,{'Cookie':'kvsitzung='+jar['k']})
    r=c.getresponse();d=r.read();cd=r.getheader('Content-Disposition');ct=r.getheader('Content-Type');c.close();return r.status,d,cd,ct
# etwas einrichten, das in der Sicherung erscheinen soll
req('POST','/api/hostname','Rechenzentrum Nord'.encode())
req('POST','/api/netnew?up=0&vlan=0&name=Testnetz')
s,d,cd,ct=cfg()
ck('die Sicherung lädt mit Status 200',s==200)
j=json.loads(d)
ck('Kennung und Version stehen in der Datei',j.get('kernvisor-einstellungen')==1 and j.get('version')=='0.67')
ck('die Bezeichnung des Hosts steht in der Datei',j.get('hostname')=='Rechenzentrum Nord')
ck('Zeit-, Netz-, Benutzer- und Host-Angaben sind enthalten',all(k in j for k in('time','nets','users','host')))
ck('das neue Netzwerk steht in der Datei',any(n.get('name')=='Testnetz' for n in j['nets']))
ck('die Host-Adresse per DHCP ist vermerkt',j['host'].get('fixed')==0)
ck('keine Passwörter oder Schlüssel in der Datei',not any(w in d for w in(b'hash',b'salt',b'"key"',b'iter',b'pwset')))
ck('die Datei lädt als Anhang mit sinnvollem Namen',bool(cd) and 'attachment' in cd and 'kernvisor-einstellungen.json' in cd)
ck('der Inhaltstyp ist JSON',bool(ct) and 'application/json' in ct)
# ein Konto nur zum Ansehen darf nicht sichern
req('POST','/api/usernew?name=schauer&role=0&only=0',b'schauer-123')
ck('Anmeldung als Konto nur zum Ansehen',login(b'schauer\nschauer-123'))
ck('ein Konto nur zum Ansehen darf nicht sichern',cfg()[0]==403)
login()
# --- Wiederherstellen aus einer gesicherten Datei (POST /api/config) ---
imp=lambda data:req('POST','/api/config',data if isinstance(data,bytes) else data.encode())
# einen bekannten Stand einstellen und sichern
req('POST','/api/hostname','Export-Test'.encode())
req('POST','/api/time?off=840&dst=1&on=0&srv=pool.ntp.org')     # off=840 bedeutet +120 Minuten
req('POST','/api/netnew?up=0&vlan=0&name=importnet')
saved=cfg()[1]                                                   # die gesicherte Datei als Bytes
ck('die Datei wird mit Status 200 gesichert',bool(saved) and json.loads(saved).get('hostname')=='Export-Test')
# Stand verändern: andere Bezeichnung, andere Zeit, Netzwerk löschen
req('POST','/api/hostname','Zwischendurch'.encode());req('POST','/api/time?off=720&dst=0&on=0&srv=')
ni=next(n['i'] for n in st()['nets'] if n['name']=='importnet');req('POST',f'/api/netdel?n={ni}')
ck('vor dem Wiederherstellen ist alles verändert',st()['hostname']=='Zwischendurch' and not any(n['name']=='importnet' for n in st()['nets']))
# fremde und kaputte Dateien werden abgelehnt
ck('eine fremde JSON-Datei wird abgelehnt',imp('{"etwas":1}')[0]==409)
ck('unsinniger Inhalt wird abgelehnt',imp('kein json')[0]==409)
# die gesicherte Datei wieder einlesen
r=imp(saved);ck('die Datei wird mit Status 200 eingelesen',r[0]==200)
s=st()
ck('die Bezeichnung ist wiederhergestellt',s['hostname']=='Export-Test')
ck('die Zeit-Einstellungen sind wiederhergestellt',s['time']['off']==120 and s['time']['dst']==1 and s['time']['srv']=='pool.ntp.org')
ck('das virtuelle Netzwerk ist wieder angelegt',any(n['name']=='importnet' for n in s['nets']))
# erneutes Einlesen legt dasselbe Netzwerk nicht doppelt an
before=len(st()['nets']);imp(saved)
ck('ein vorhandenes Netzwerk wird nicht doppelt angelegt',len(st()['nets'])==before)
# der Parser lässt sich von Anführungszeichen im Namen nicht täuschen
req('POST','/api/hostname','a"b'.encode());req('POST','/api/time?off=720&dst=0&on=0&srv=')
tricky=cfg()[1];imp(tricky);s=st()
ck('Anführungszeichen in der Bezeichnung überstehen Sichern und Einlesen',s['hostname']=='a"b' and s['time']['on']==0)
# ein Konto nur zum Ansehen darf nicht einlesen
req('POST','/api/usernew?name=schauer2&role=0&only=0',b'schauer2-123')
login(b'schauer2\nschauer2-123')
ck('ein Konto nur zum Ansehen darf nicht einlesen',imp(saved)[0]==403)
login()
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
restart()
ck('die eingelesenen Einstellungen überstehen den Neustart',st()['hostname']=='a"b' and any(n['name']=='importnet' for n in st()['nets']))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
