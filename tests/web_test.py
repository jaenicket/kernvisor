"""Netzwerk und Weboberfläche. Installiert, setzt ein Passwort und steuert dann alles über HTTPS.
Aufruf: web_test.py e1000e-bios | igb-uefi | update-bios   (update benötigt /tmp/kv26.iso)"""
from h import Q;import ssl,subprocess,sys,time,json,random,http.client,socket,struct,threading,os,hashlib,re,http.server
v=sys.argv[1];K4=',logical_block_size=4096,physical_block_size=4096' if os.environ.get('KV_4K') else '';uefi='uefi' in v or K4!='';   # KV_4K=1: Datenspeicher mit 4096-Byte-Blöcken
dev=v.split('-')[0];dev='e1000' if dev=='update' else dev
P=random.randint(21000,29000);disk=f'/tmp/web-{v}.img';open(disk,'wb').truncate(4<<30)
D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','nvme,drive=d,serial=kv1,bootindex=2'+K4 if uefi else 'ide-hd,drive=d,bus=ide.0,bootindex=2']
N=['-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443,hostfwd=tcp:127.0.0.1:{P+2}-:80,hostfwd=tcp:127.0.0.1:{P+1}-10.0.2.16:80','-device',f'{dev},netdev=n']
bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True);return ok
def menu(q,n):
    for _ in range(24 if uefi else 12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
def inst(i):
    q=Q(v+'-i',*D,'-drive',f'file={i},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',mem='3072',uefi=uefi);menu(q,2);q.wait('Willkommen bei KernVisor',50);return q
def fresh(q):q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
new='../build/kernvisor.iso'
if 'update' in v:
    fresh(inst('/tmp/kv26.iso'));q=Q(v+'-a',*D,uefi=uefi);menu(q,1);q.wait('N Neu',40);q.send('n');q.wait('Gastsystem',5);q.send('\r');time.sleep(.3);q.send([b'\x08']*6);q.send('alt\r');time.sleep(.2);q.send('\r');time.sleep(.2);q.send([b'\x08']*4);q.send('64\r')
    q.wait('ist angelegt',20);q.send('s');q.send('c');q.wait('Start Nr. 1[^0-9]',40);q.send('echo aus-13 > beleg; sync; poweroff\r');ck('VM mit Version 0.13 angelegt',q.wait(r'\(aus\)',20));q.kill()
    q=inst(new);q.send('\r');q.wait('aktualisieren',5);q.send('a');ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen',60));q.kill()
else:fresh(inst(new))
q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1)
if not ck('Version 0.67 mit Adresse per DHCP',q.wait('N Neu',50) and q.wait(r'10\.0\.2\.15',15) and 'KernVisor 0.67' in q.text()):print(q.text());sys.exit(1)
jar={};PEM=f'/tmp/web-{v}.pem'
def cert():                                     # Zertifikat holen und ab jetzt streng prüfen, auch die Adresse
    global X;p=ssl.get_server_certificate(('127.0.0.1',P),timeout=30);open(PEM,'w').write(p);X=ssl.create_default_context(cafile=PEM);X.verify_flags|=ssl.VERIFY_X509_PARTIAL_CHAIN;return p
class S(http.client.HTTPSConnection):
    def connect(s):s.sock=X.wrap_socket(socket.create_connection((s.host,s.port),s.timeout),server_hostname='10.0.2.15')
def tls(t=5):return X.wrap_socket(socket.create_connection(('127.0.0.1',P),timeout=t),server_hostname='10.0.2.15')
p0=cert()
def req(m,p,b=None,h={},t=30,ck_=True):
    c=S('127.0.0.1',P,timeout=t);hd=dict(h)
    if m=='POST':hd.setdefault('X-KernVisor','1')
    if jar and ck_:hd['Cookie']='a=b; kvsitzung='+jar['k']
    c.request(m,p,b,hd);r=c.getresponse();d=r.read();s=r.getheader('Set-Cookie');c.close();return r.status,d,s
def st():return json.loads(req('GET','/api/state')[1])
def vm(n):return next((x for x in st()['vms'] if x['name']==n),None)
def until(f,t=60):
    e=time.time()+t
    while time.time()<e:
        if f():return True
        time.sleep(.4)
    return False
def text(i):                                    # Bildschirm einer VM als Text
    d=req('GET',f'/api/screen?i={i}&v=7&full=1')[1];w=struct.unpack(f'<{len(d)//2}H',d)
    return '\n'.join(bytes(c&255 for c in w[6+y*80:86+y*80]).decode('cp437').rstrip() for y in range(25)) if w[0]==1 else f'<{w[0]} {w[1]}x{w[2]}>'
def see(i,p,t=60):
    ok=until(lambda:re.search(p,text(i)),t)
    if not ok:print(text(i))
    return ok
def typ(i,s):req('POST',f'/api/text?i={i}',s.encode())
o=lambda *a,i=None:subprocess.run(['openssl',*a],capture_output=True,text=True,input=i or '',timeout=60)
tx=o('x509','-in',PEM,'-noout','-text','-fingerprint','-sha256').stdout;fp=re.search('Fingerprint=(\\S+)',tx)[1]
ck('Zertifikat: Adresse, Zweck, keine CA',all(x in tx for x in('IP Address:10.0.2.15','TLS Web Server Authentication','CA:FALSE','prime256v1','ecdsa-with-SHA256')) and o('verify','-partial_chain','-CAfile',PEM,'-verify_ip','10.0.2.15',PEM).returncode==0);print(*re.findall('Not.*',tx))
sc=lambda *a:o('s_client','-connect',f'127.0.0.1:{P}',*a)
ck('TLS 1.2 mit AES-GCM und ChaCha20',all('Cipher is ECDHE-ECDSA-'+c in sc('-cipher','ECDHE-ECDSA-'+c).stdout for c in('AES128-GCM-SHA256','CHACHA20-POLY1305')))
ck('ältere Protokolle und schwache Verfahren abgewiesen',all('Cipher is (NONE)' in sc(*a).stdout for a in(['-tls1_1','-cipher','ALL:@SECLEVEL=0'],['-cipher','ECDHE-ECDSA-AES128-SHA'],['-cipher','AES128-SHA'])))
ck('Wiederaufnahme einer Sitzung',(sc('-tls1_2','-no_ticket','-reconnect').stdout.count('Reused, '))>=4)
h=http.client.HTTPConnection('127.0.0.1',P+2,timeout=9);h.request('GET','/api/state');x_=h.getresponse();ck('HTTP verweist nur auf HTTPS',x_.status==308 and x_.getheader('Location')=='https://127.0.0.1/' and not x_.read())
h=http.client.HTTPConnection('127.0.0.1',P+2,timeout=9);h.request('POST','/api/login',b'geheim-123',{'X-KernVisor':'1'});ck('Anmeldung über HTTP ist nicht möglich',h.getresponse().status==308)
r=req('GET','/');ck('Seite wird ausgeliefert',r[0]==200 and r[1]==open('../src/page.html','rb').read())
ck('ohne Passwort ist alles gesperrt',req('GET','/api/state')[0]==401 and req('POST','/api/login',b'')[0]==403)
q.send('w');q.wait('MAC-Adresse',5);q.send('p');q.wait('Mindestens',5);q.send('kurz\r');time.sleep(.2);q.send('kurz\r');ck('kurzes Passwort wird nicht angenommen',q.wait('mindestens 8',5));q.send('\r');time.sleep(.4)
q.send('p');q.wait('Mindestens',5);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');ck('Passwort am Host festgelegt',q.wait('https://10.0.2.15',9));t_=re.sub(r'[\s:]','',q.text());q.shot(f'/tmp/web-{v}-w.png');ck('Fingerabdruck am Host stimmt mit dem Zertifikat überein',fp.replace(':','') in t_);q.send('\x1b')
ck('Anmeldung mit anderem Passwort scheitert',req('POST','/api/login',b'geheim-124')[0]==403);time.sleep(.7)
ck('schnelles Durchprobieren wird gebremst',429 in [req('POST','/api/login',b'x%d'%k)[0] for k in range(3)]);time.sleep(.7)
r=req('POST','/api/login',b'geheim-123');ck('Anmeldung',r[0]==200 and 'HttpOnly' in r[2] and 'Secure' in r[2] and 'SameSite=Strict' in r[2]);jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
ck('gefälschte Sitzung wird abgewiesen',req('GET','/api/state',h={'Cookie':'kvsitzung='+'0'*32},ck_=False)[0]==401)
c=S('127.0.0.1',P,timeout=30);c.request('POST','/api/vm?op=stop&i=0',b'',{'Cookie':'kvsitzung='+jar['k']});ck('Befehl ohne Schutzkopfzeile wird abgewiesen',c.getresponse().status==403);c.close()
s=st();ck('Zustand vollständig',s['version']=='0.67' and s['hw']==1 and s['disk']==1 and s['net']=='10.0.2.15')
if 'update' in v:
    a=vm('alt');ck('alte VM hat eine MAC-Adresse bekommen',a and a['mac'].startswith('02:4b:56'));req('POST',f'/api/vm?op=start&i={a["i"]}',b'');ck('alte VM startet mit Daten und Netzwerk',see(a['i'],'Start Nr. 2[^0-9]') and see(a['i'],r'eth0, 10\.0\.2\.\d+'));typ(a['i'],'cat beleg\r');ck('Datei aus 0.6 erhalten',see(a['i'],'\naus-13'))
    q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
ck('ungültige Eingaben abgelehnt',[req('POST','/api/new?'+x,b'')[0] for x in('name=a%20b&mem=128','name=&mem=128','name=a&mem=5','name=a&mem=128&disk=99999999','name=a&mem=128&guest=9')]==[400,409,409,409,409])
i=json.loads(req('POST','/api/new?name=eins&mem=128&disk=256&guest=0',b'')[1])['i'];r=req('POST',f'/api/vm?op=start&i={i}',b'');ck('Start während der Vorbereitung vorgemerkt',r[0]==200)
ck('VM startet von selbst, mit Netzwerk',see(i,r'eth0, 10\.0\.2\.16'))
typ(i,'mkdir /tmp/w; dd if=/dev/urandom of=/tmp/w/x bs=1M count=8 2>/dev/null; md5sum /tmp/w/x | cut -c1-32 > /tmp/w/s; httpd -h /tmp/w; echo bereit-$((1+1))\r');see(i,'\nbereit-2',30)
import urllib.request as u
g=lambda f:u.urlopen(f'http://127.0.0.1:{P+1}/{f}',timeout=40).read()
t=time.time();x=g('x');ck(f'8 MB aus der VM geladen ({8/(time.time()-t):.1f} MB/s)',hashlib.md5(x).hexdigest()==g('s').decode().strip())
j=json.loads(req('POST','/api/new?name=zwei&mem=128&disk=0&guest=0',b'')[1])['i'];req('POST',f'/api/vm?op=start&i={j}',b'');see(j,r'eth0, 10\.0\.2\.17')
typ(j,'wget -qO /tmp/x http://10.0.2.16/x; md5sum /tmp/x | cut -c1-32; wget -qO- http://10.0.2.16/s\r');h=hashlib.md5(x).hexdigest();ck('VM zu VM: 8 MB unverändert',see(j,h+'\n'+h,30))
typ(j,'clear; ifconfig eth0 hw ether 02:11:22:33:44:55; ping -c 2 -W 1 10.0.2.16\r');ck('gefälschte Absenderadresse wird verworfen',see(j,'100% packet loss',15))
# ISO hochladen
iso=open('/tmp/testos.iso','rb').read()
ck('fremde Datei wird abgelehnt',req('POST','/api/iso',os.urandom(300000))[0]==409 and not st()['isos'])
k=tls();k.sendall(f'POST /api/iso HTTP/1.1\r\nHost: x\r\nX-KernVisor: 1\r\nCookie: kvsitzung={jar["k"]}\r\nContent-Length: {len(iso)}\r\n\r\n'.encode()+iso[:5000000]);time.sleep(2);n1=len(st()['isos']);k.close();ck('abgebrochene Übertragung hinterlässt nichts',n1==1 and until(lambda:not st()['isos'],10))
t=time.time();r=req('POST','/api/iso',iso,t=120);ck(f'ISO hochgeladen ({len(iso)/1e6/(time.time()-t):.1f} MB/s)',r[0]==200 and st()['isos'][0]['name']=='KVTESTOS')
z=json.loads(req('POST','/api/new?name=fremd&mem=512&disk=400&guest=2',b'')[1])['i'];req('POST',f'/api/vm?op=start&i={z}',b'')
ck('System aus hochgeladener ISO installiert',see(z,'INSTALLATION FERTIG',150));ck('startet von der VM-Festplatte',see(z,'FESTPLATTE, START 1',90) and see(z,'UNVERSEHRT',30))
def keys(s):
    b=b''
    for c in s:k_={'\n':28,' ':57,'l':38,'s':31,'p':25,'c':46,'i':23,'-':12,'n':49,'e':18,'t':20,'/':53}[c];b+=bytes([k_,0,k_|128,0])
    req('POST',f'/api/keys?i={z}',b)
keys('ls -ls /etc\n');ck('Tasten aus dem Browser erreichen die VM',see(z,'ls -ls /etc',10))
ck('ISO im Laufwerk lässt sich nicht löschen',req('POST','/api/isodel?i=1',b'')[0]==409);req('POST',f'/api/vm?op=cd&i={z}&to=0',b'');ck('Auswerfen und Löschen',req('POST','/api/isodel?i=1',b'')[0]==200)
# Belastung und Unfug
def raw(b):
    try:s=tls();s.sendall(b);d=s.recv(200);s.close();return d
    except OSError:return b''
for b in(b'\0'*9000,b'GET '+b'/'*9000,b'POST / HTTP/1.1\r\nContent-Length: 99999999999999999999\r\n\r\n',b'BREW / HTTP/1.1\r\n\r\n',b'GET / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n',b'GET /api/screen?i=99&v=1 HTTP/1.1\r\n\r\n',b'\r\n\r\n',b'GET /'):raw(b)
for b in(b'\0'*3000,b'\x16\x03\x01\xff\xff'+os.urandom(20000),b'\x16\x03\x03\0\x04\x01\0\0\0',b'GET / HTTP/1.1\r\n\r\n',os.urandom(40000)):
    for port in(P,P+2):
        try:s=socket.create_connection(('127.0.0.1',port),timeout=1);s.sendall(b);s.recv(100);s.close()
        except OSError:pass
hold=[socket.create_connection(('127.0.0.1',P)) for _ in range(30)];ck('nach fehlerhaften Anfragen und 30 offenen Verbindungen weiter erreichbar',req('GET','/api/state')[0]==200);[x.close() for x in hold]
res=[]
def many():
    for _ in range(25):res.append(req('GET','/')[1]==r0)
r0=req('GET','/')[1];T=[threading.Thread(target=many) for _ in range(4)];[x.start() for x in T];[x.join() for x in T];ck('100 parallele Abrufe',len(res)==100 and all(res))
req('POST',f'/api/vm?op=auto&i={i}&to=1',b'');r=req('POST',f'/api/vm?op=down&i={j}',b'');ck('mitgeliefertes Linux fährt auf Wunsch herunter',r[0]==200 and vm('zwei')['down']==1 and until(lambda:vm('zwei')['state']==0,30));ck('Herunterfahren einer ausgeschalteten VM wird abgelehnt',req('POST',f'/api/vm?op=down&i={j}',b'')[0]==409);ck('VM gelöscht',req('POST',f'/api/vm?op=delete&i={j}',b'')[0]==200 and not vm('zwei'))
ck('laufende VM lässt sich nicht löschen',req('POST',f'/api/vm?op=delete&i={i}',b'')[0]==409)
ck('Passwort geändert',req('POST','/api/password',b'geheim-123\nneues-pw-1')[0]==200 and req('GET','/api/state')[0]==401)
r=req('POST','/api/login',b'neues-pw-1');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1];req('POST','/api/host?op=reboot',b'');ck('während des Host-Endes startet keine VM',req('POST',f'/api/vm?op=start&i={z}',b'')[0]==409 or vm('fremd')['state']!=0);t=time.time()
try:
    while time.time()-t<100:req('GET','/api/state',t=3);time.sleep(.3)
except Exception:pass
dt=time.time()-t;ck(f'Host startet neu, sobald die VMs aus sind ({dt:.0f} s)',dt<95);q.scr.reset();menu(q,1)
q.wait('N Neu',50);q.wait(r'10\.0\.2\.15',15);ck('Passwort und Autostart überstehen den Neustart',until(lambda:req('POST','/api/login',b'neues-pw-1')[0]==200,20) and q.wait('eins +läuft',20))
ck('Zertifikat bleibt nach dem Neustart gleich',cert()==p0)
r=req('POST','/api/login',b'neues-pw-1');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
if len(sys.argv)>2:                             # Rechner für Browser-Test offen lassen
    print('PORT',P,flush=True);time.sleep(int(sys.argv[2]))
req('POST','/api/host?op=off',b'')
try:q.p.wait(15);ck('Ausschalten über den Browser',True)
except Exception:ck('Ausschalten über den Browser',False);q.kill()
print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
