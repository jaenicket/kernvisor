"""Protokoll an einen Server senden: der Host schickt jede neue Protokollzeile als Syslog-Nachricht (UDP)
an die eingestellte Adresse. Geprüft werden Ankunft und Form der Datagramme, Validierung, Rechte und der Aus-Schalter.
Aufruf: syslog_test.py"""
import sys;sys.argv=['syslog_test.py','e1000-syslog'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
# UDP-Sammler auf dem Testrechner; der Gast sendet an das Tor 10.0.2.2, QEMU reicht es an 127.0.0.1 weiter
SP=P+5;got=[];ev=threading.Event()
def collector():
    s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    s.bind(('',SP));s.settimeout(.5)
    while not ev.is_set():
        try:d,_=s.recvfrom(2048);got.append(d)
        except socket.timeout:pass
    s.close()
threading.Thread(target=collector,daemon=True).start();time.sleep(.3)
syscfg=lambda on,srv='10.0.2.2',port=SP:req('POST',f'/api/syslog?on={on}&srv={srv}&port={port}')
ck('eine ungültige Adresse wird abgelehnt',syscfg(1,'kein.name')[0]==409)
ck('der Versand lässt sich einschalten',syscfg(1)[0]==200 and st()['syslog']['on']==1 and st()['syslog']['srv']=='10.0.2.2' and st()['syslog']['port']==SP)
# ein paar Ereignisse erzeugen, die ins Protokoll gehen
for nm in('Alpha','Beta','Gamma'):req('POST','/api/hostname',nm.encode());time.sleep(.2)
def seen(pat):return any(pat in d for d in got)
until(lambda:len(got)>=1,20)
ck('Datagramme kommen beim Server an',len(got)>=1)
ck('die Nachrichten tragen die Syslog-Form und den Namen kernvisor',seen(b'kernvisor') and any(d[:1]==b'<' for d in got))
until(lambda:seen(b'Bezeichnung'),10)
ck('ein ausgelöstes Ereignis erscheint beim Server',seen(b'Bezeichnung des Hosts'))
# ausschalten: danach sollen keine neuen Ereignisse mehr ankommen
ck('der Versand lässt sich ausschalten',syscfg(0)[0]==200 and st()['syslog']['on']==0)
time.sleep(1.5);got.clear()
for nm in('Delta','Epsilon'):req('POST','/api/hostname',nm.encode());time.sleep(.2)
time.sleep(2.5)
ck('nach dem Ausschalten kommt nichts mehr an',len(got)==0)
# ein Konto nur zum Ansehen darf nichts umstellen
req('POST','/api/usernew?name=schauer&role=0&only=0',b'schauer-123')
ck('Anmeldung als Konto nur zum Ansehen',login(b'schauer\nschauer-123'))
ck('ein Konto nur zum Ansehen darf den Versand nicht ändern',syscfg(1)[0]==403)
login()
# über den Neustart hinweg
ck('die Einstellung übersteht den Neustart',syscfg(1,'192.168.50.9',7514)[0]==200)
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
restart();g=st()['syslog']
ck('Adresse, Port und Ein-Schalter bleiben nach dem Neustart',g['on']==1 and g['srv']=='192.168.50.9' and g['port']==7514)
ev.set();q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
