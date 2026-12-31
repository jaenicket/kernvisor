"""Host und Weboberfläche im eigenen VLAN: Umzug mit Probezeit, Rückkehr, feste Adresse und Bedienung am Host.
Am Kabel hängen zwei Netze: das Hausnetz und, nur mit Kennzeichnung erreichbar, VLAN 30 mit eigenem Router.
Aufruf: hostnet_test.py e1000 | e1000e | igb"""
import sys;dev=sys.argv[1];sys.argv=['hostnet_test.py',dev+'-hostnetz'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
import socket as so,random as ra
A,B,A2,B2,P3=ra.sample(range(30000,60000),5);dg=lambda i,a,b:f"'-netdev',f'dgram,id={i},local.type=inet,local.host=127.0.0.1,local.port={a},remote.type=inet,remote.host=127.0.0.1,remote.port={b}'"
src=src.replace("'-device',f'{dev},netdev=n']",dg('w',A,B)+",'-netdev','hubport,id=h1,hubid=0,netdev=n','-netdev','hubport,id=h2,hubid=0,netdev=w','-netdev','hubport,id=h3,hubid=0','-device',f'{dev},netdev=h3',"+dg('w2',A2,B2)+f",'-netdev','user,id=n2,net=10.0.30.0/24,hostfwd=tcp:127.0.0.1:{P3}-10.0.30.15:443,hostfwd=tcp:127.0.0.1:{P3+1}-10.0.30.40:443','-netdev','hubport,id=k1,hubid=1,netdev=n2','-netdev','hubport,id=k2,hubid=1,netdev=w2']")
wire,w2=[so.socket(so.AF_INET,so.SOCK_DGRAM) for _ in 'ab'];wire.bind(('127.0.0.1',B));w2.bind(('127.0.0.1',B2));log=[]
import struct,threading
def rein():                                       # der Switch: VLAN 30 wird zum zweiten Netz weitergegeben, ohne Kennzeichnung
    while True:
        f=wire.recv(4096);v=struct.unpack('>H',f[14:16])[0]&0xFFF if f[12:14]==b'\x81\0' else None;log.append((time.time(),f[6:12],v,f))
        if v==30:g=f[:12]+f[16:];w2.sendto(g+bytes(max(0,60-len(g))),('127.0.0.1',A2))
def raus():
    while True:f=w2.recv(4096);wire.sendto(f[:12]+struct.pack('>HH',0x8100,30)+f[12:],('127.0.0.1',A))
import time;[threading.Thread(target=t,daemon=True).start() for t in(rein,raus)];exec(src)
OP=P;AD='10.0.2.15'
class S(http.client.HTTPSConnection):
    def connect(s):s.sock=X.wrap_socket(socket.create_connection((s.host,s.port),s.timeout),server_hostname=AD)
def zu(p,a):global P,AD;P=p;AD=a;return until(da,40)
def da():
    try:cert();return req('GET','/',t=4)[0]==200
    except OSError:return False
    except Exception as e:return False
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
P_=lambda u:(lambda r:(r[0],json.loads(r[1]).get('text','')))(req('POST','/api/'+u,b''))
def host(*k):                                     # Tasten im Netzwerkbild am Host
    q.send('w');q.wait('MAC-Adresse',5)
    for x in k:q.send(x);time.sleep(.4)
    t=q.text();q.send('\x1b');time.sleep(.6);return t
t=host('p','geheim-123\r','geheim-123\r');hm=bytes.fromhex(re.search(r'(?:[0-9a-f]{2}:){5}[0-9a-f]{2}',t)[0].replace(':',''));login()
ck('Ausgangslage: Hausnetz per DHCP',st()['host']['vlan']==0 and not st()['host']['fixed'] and st()['host']['ip']=='10.0.2.15')
ck('unpassende Angaben werden abgelehnt',all(P_('hostnet?'+u)[0]==409 for u in('fixed=0','fixed=0&vlan=4095','fixed=0&vlan=x','fixed=0&vlan=0','fixed=1&vlan=0&ip=1.2.3&mask=255.255.255.0','fixed=1&vlan=0&ip=10.0.2.0&mask=255.255.255.0','fixed=1&vlan=0&ip=10.0.2.255&mask=255.255.255.0','fixed=1&vlan=0&ip=10.0.2.9&mask=255.0.255.0','fixed=1&vlan=0&ip=224.0.0.1&mask=255.255.255.0','fixed=1&vlan=0&ip=127.0.0.1&mask=255.0.0.0','fixed=1&vlan=0&ip=10.0.2.9&mask=255.255.255.0&gw=9')))
i=json.loads(req('POST','/api/new?name=a&mem=64&disk=0&guest=0',b'')[1])['i'];P_(f'vm?op=start&i={i}');ck('VM läuft im Hausnetz',see(i,'Maschine "',60));typ(i,'ping -i 1 10.0.2.2 > /tmp/p &\r')
ck('Umzug nach VLAN 30 angenommen',P_('hostnet?fixed=0&vlan=30')[0]==200);t0=time.time();time.sleep(1.5);log.clear()
ck('Weboberfläche antwortet in VLAN 30',zu(P3,'10.0.30.15'));P=OP;AD='10.0.2.15';ck('und nicht mehr im Hausnetz',not da());ck('Probezeit steht am Host',re.search(r'Probe: noch 1\d\d s',host()) is not None);P=P3;AD='10.0.30.15'
ck('am Kabel trägt jedes Paket des Hosts die Nummer 30',{x[2] for x in log if x[1]==hm}=={30})
ck('Seite allein bestätigt noch nichts','Probe' in host());login();ck('Anmeldung bestätigt',st()['host']=={'vlan':30,'fixed':0,'ip':'10.0.30.15','mask':'','gw':'','v6':0,'back':0,'ip6':[],'ip6f':'','gw6':'','note6':''} and 'Probe' not in host())
ck('VM lief im Hausnetz ohne Unterbrechung weiter',(typ(i,'killall -INT ping; sleep 1; clear; tail -3 /tmp/p\r'),see(i,' 0% packet loss',10))[1])
# VM im selben VLAN wie der Host
P_('netnew?name=verw&up=1&vlan=30');P_(f'vm?op=net&i={i}&to=1');typ(i,'killall udhcpc; clear; ifconfig eth0 10.0.30.77 netmask 255.255.255.0; ping -c 3 10.0.30.15; ping -c 2 10.0.30.2\r');ck('VM im selben VLAN erreicht Host und Router',see(i,'(?s)10.0.30.15: seq=0 ttl=64.* 0% packet loss.* 0% packet loss',20))
P_(f'vm?op=net&i={i}&to=0');log.clear();vmac=bytes.fromhex(vm('a')['mac'].replace(':',''));typ(i,'clear; ping -c 2 -W 1 10.0.30.15\r');time.sleep(5);ck('VM im Hausnetz erreicht den Host nicht', 'ttl=64' not in text(i) and {x[2] for x in log if x[1]==vmac}=={None})   # der Router von QEMU antwortet selbst für jede Adresse, mit TTL 255;ck('Netzwerk mit der Nummer des Hosts gelöscht, Host bleibt erreichbar',P_('netdel?n=1')[0]==200 and st()['host']['vlan']==30)
# Neustart behält das VLAN
P_(f'vm?op=stop&i={i}');P_('host?op=reboot');time.sleep(6);menu(q,1);q.wait('N Neu',60);ck('VLAN übersteht den Neustart',q.wait(r'10\.0\.30\.15',30) and zu(P3,'10.0.30.15'));login()
# Aussperren: VLAN 77 gibt es am Kabel nicht. Parallel eine Übertragung, die den Umzug verhindert
k=X.wrap_socket(socket.create_connection(('127.0.0.1',P),timeout=20),server_hostname=AD);k.sendall(f'POST /api/iso?name=x HTTP/1.1\r\nHost: x\r\nX-KernVisor: 1\r\nContent-Length: 999424\r\nCookie: kvsitzung={jar["k"]}\r\n\r\n'.encode()+bytes(9999));time.sleep(1)
ck('während einer Übertragung kein Umzug',P_('hostnet?fixed=0&vlan=77')[0]==409);k.close();until(lambda:P_('hostnet?fixed=0&vlan=30')[1].startswith('Diese Einst'),40)
ck('fremdes VLAN zur Probe',P_('hostnet?fixed=0&vlan=77')[0]==200);t0=time.time();time.sleep(3);ck('Host ist jetzt nicht erreichbar',not da());ck('Host zeigt VLAN 77 zur Probe',re.search(r'(?s)VLAN +77.*Probe',host()) is not None)
time.sleep(max(0,t0+175-time.time()));ck('kurz vor Ablauf noch in der Probe',re.search(r'Probe: noch \d s',host()) is not None);ck('Rückkehr nach drei Minuten',until(da,30) and 178<time.time()-t0<200);h=st()['host'];ck('alte Einstellungen gelten, die Sitzung auch',h['vlan']==30 and h['back']==1)
# Stromausfall in der Probezeit, feste Adresse
ck('feste Adresse zur Probe',P_('hostnet?fixed=1&vlan=30&ip=10.0.30.40&mask=255.255.255.0&gw=10.0.30.2')[0]==200 and zu(P3+1,'10.0.30.40'));q.kill();q=Q(v+'-s',*D,*N,mem='3072',uefi=uefi);menu(q,1);ck('nach Stromausfall in der Probe gilt die alte Adresse',q.wait(r'10\.0\.30\.15',60) and zu(P3,'10.0.30.15'));login()
P_('hostnet?fixed=1&vlan=30&ip=10.0.30.40&mask=255.255.255.0');zu(P3+1,'10.0.30.40');login();h=st()['host'];ck('feste Adresse bestätigt',(h['fixed'],h['ip'],h['mask'],h['gw'])==(1,'10.0.30.40','255.255.255.0',''))
# Bedienung am Host
ck('zu große Nummer am Host','1 bis 4094' in host('v',[b'\x08']*4,'5000\r'));q.send('\r\x1b');time.sleep(.5)
host('v',[b'\x08']*4,'0\r');host('a');P=OP;AD='10.0.2.15';ck('am Host zurück ins Hausnetz mit DHCP, sofort gültig',zu(OP,'10.0.2.15') and 'Probe' not in host());login();ck('Einstellung gespeichert',st()['host']['vlan']==0 and st()['host']['fixed']==0)
q.kill();print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
