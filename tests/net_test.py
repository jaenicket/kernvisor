"""Mehrere Netzwerke und VLANs: ein kleiner Nachbar am Kabel spricht 802.1Q und prüft, was wirklich über die Leitung geht.
Aufruf: net_test.py e1000 | e1000e | igb"""
import sys;dev=sys.argv[1];sys.argv=['net_test.py',dev+'-netz'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
import socket as so,random as ra
A,B=ra.sample(range(30000,60000),2);src=src.replace("'-device',f'{dev},netdev=n']","""'-netdev',f'dgram,id=w,local.type=inet,local.host=127.0.0.1,local.port={A},remote.type=inet,remote.host=127.0.0.1,remote.port={B}','-netdev','hubport,id=h1,hubid=0,netdev=n','-netdev','hubport,id=h2,hubid=0,netdev=w','-netdev','hubport,id=h3,hubid=0','-device',f'{dev},netdev=h3']""")
wire=so.socket(so.AF_INET,so.SOCK_DGRAM);wire.bind(('127.0.0.1',B));exec(src)
log=[];ME=bytes.fromhex('020000000099');ans=True
def tg(v):return b'' if v is None else struct.pack('>HH',0x8100,v)
def send(f):wire.sendto(f,('127.0.0.1',A))
def cs(b):
    b+=b'\0'*(len(b)%2);s=sum(struct.unpack(f'>{len(b)//2}H',b));s=(s>>16)+(s&0xFFFF);return ~(s+(s>>16))&0xFFFF
def neighbour():                                  # beantwortet ARP und Ping für 10.9.0.1, aber nur in VLAN 10
    while True:
        f=wire.recv(4096);v=None;p=f[12:]
        if p[:2]==b'\x81\0':v=struct.unpack('>H',p[2:4])[0]&0xFFF;p=p[4:]
        log.append((f[6:12],v,f))
        if v!=10:continue
        if p[:2]==b'\x08\x06' and p[8:10]==b'\0\1' and p[26:30]==bytes((10,9,0,1)):send(f[6:12]+ME+tg(10)+p[:8]+b'\0\2'+ME+p[26:30]+p[10:20]+bytes(18))
        elif p[:2]==b'\x08\0' and p[11]==1 and f[:6]==ME:
            ip=bytearray(p[2:]);ip[12:16],ip[16:20]=ip[16:20],ip[12:16];n=struct.unpack('>H',ip[2:4])[0];ic=b'\0\0\0\0'+bytes(ip[24:n]) if ip[20]==8 else None
            if (ip[6]&0x3F or ip[7]):ic=None
            if ic:ic=ic[:2]+struct.pack('>H',cs(ic))+ic[4:];send(f[6:12]+ME+tg(10)+b'\x08\0'+bytes(ip[:20])+ic)
import threading;threading.Thread(target=neighbour,daemon=True).start()
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b')
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
login();P_=lambda u:(lambda r:(r[0],json.loads(r[1]).get('text','')))(req('POST','/api/'+u,b''))
ck('Netzwerke angelegt',all(P_(u)[0]==200 for u in('netnew?name=firma&up=1&vlan=10','netnew?name=gast&up=1&vlan=20','netnew?name=intern&up=0')))
ck('unpassende Angaben werden abgelehnt',all(P_('netnew?'+u)[0]==409 for u in('name=firma&up=0','name=x&up=1&vlan=10','name=x&up=1&vlan=0','name=x&up=1&vlan=4095','name=&up=0','name=a%20b&up=0')))
I={}
for n,w in(('a',1),('b',2),('c',3),('d',3)):I[n]=json.loads(req('POST',f'/api/new?name={n}&mem=64&disk=0&guest=0&net={w}',b'')[1])['i'];req('POST',f'/api/vm?op=start&i={I[n]}',b'')
ck('VM in unbekanntem Netzwerk wird abgelehnt',P_('new?name=z&mem=64&disk=0&guest=0&net=7')[0]==409)
ck('vier VMs gestartet',all(see(i,'Maschine "',90) for i in I.values()));mk=100
def sh(n,c,p,t=40):
    global mk;mk+=1;typ(I[n],f'clear; {c}; echo M$(({mk}+0))M\r');ok=see(I[n],f'(?m)^M{mk}M',t);x=text(I[n]);r=ok and re.search(p,x) is not None
    if not r:print(x)
    return r
for n,ip in(('a','10.9.0.2'),('b','10.9.0.3'),('c','10.9.0.4'),('d','10.9.0.5')):sh(n,f'killall udhcpc 2>/dev/null; ifconfig eth0 {ip} netmask 255.255.255.0','')
m={n:bytes.fromhex(vm(n)['mac'].replace(':','')) for n in I}
ck('VLAN 10: Ping zum Nachbarn am Kabel',sh('a','ping -c 3 -W 3 10.9.0.1','3 packets received'));ck('VLAN 10: volle Paketgröße',sh('a','ping -c 2 -W 3 -s 1472 10.9.0.1','2 packets received'))
no='0 packets received';ck('andere Netzwerke erreichen den Nachbarn nicht',all([sh(n,'ping -c 2 -W 1 10.9.0.1',no) for n in 'bc']))
ck('internes Netzwerk: VMs erreichen einander',sh('c','ping -c 2 -W 2 10.9.0.5','2 packets received'));ck('VMs verschiedener Netzwerke erreichen einander nicht',all([sh(n,f'ping -c 2 -W 1 {t}',no) for n,t in(('a','10.9.0.3'),('a','10.9.0.4'),('d','10.9.0.2'),('b','10.9.0.5'))]))
ck('internes Netzwerk erreicht Host und Router nicht',sh('c','ifconfig eth0 10.0.2.77 netmask 255.255.255.0; ping -c 2 -W 1 10.0.2.15; ping -c 2 -W 1 10.0.2.2; ifconfig eth0 10.9.0.4','(?s)0 packets received.*0 packets received'))
vl=lambda n:{x[1] for x in log if x[0]==m[n]};ck(f'am Kabel: VLAN 10 und 20 gekennzeichnet, interne VMs unsichtbar {vl("a"),vl("b"),vl("c"),vl("d")}',vl('a')=={10} and vl('b')=={20} and not vl('c') and not vl('d'))
def arp(tag,ip,wer):                              # fragt am Kabel nach einer Adresse und sieht nach, ob und mit welcher Nummer geantwortet wird
    log.clear();send(b'\xff'*6+ME+tg(tag)+bytes.fromhex('0806000108000604')+b'\0\1'+ME+bytes((10,9,0,1))+bytes(6)+bytes(map(int,ip.split('.')))+bytes(18));time.sleep(.6);return [x[1] for x in log if x[0]==wer and b'\x08\x06' in x[2][12:18]]
hm=bytes.fromhex(re.search(r'(?:[0-9a-f]{2}:){5}[0-9a-f]{2}',(q.send('w'),q.wait('MAC-Adresse',5),q.text(),q.send('\x1b'))[2])[0].replace(':',''))
ck('Anfragen vom Kabel erreichen nur das passende Netzwerk',[arp(t,'10.9.0.2',m['a']) for t in(None,0,10,20,99)]==[[],[],[10],[],[]]);ck('Priorität im VLAN-Feld stört nicht',arp(10|5<<13,'10.9.0.2',m['a'])==[10])
ck('der Host antwortet nur im Hausnetz',[arp(t,'10.0.2.15',hm) for t in(None,0,10,99)]==[[None],[None],[],[]])
ck('benutztes Netzwerk lässt sich nicht löschen',P_('netdel?n=3')[0]==409);P_(f'vm?op=net&i={I["c"]}&to=0')
ck('laufende VM ins Hausnetz umgehängt',sh('c','ifconfig eth0 10.0.2.77 netmask 255.255.255.0; ping -c 2 -W 2 10.0.2.2','2 packets received'));ck('unbekanntes Ziel wird abgelehnt',P_(f'vm?op=net&i={I["c"]}&to=8')[0]==409)
P_(f'vm?op=net&i={I["d"]}&to=2');ck('leeres Netzwerk gelöscht',P_('netdel?n=3')[0]==200)
req('POST','/api/host?op=reboot',b'');time.sleep(6);menu(q,1);q.wait('N Neu',60);q.wait(r'10\.0\.2\.15',30);cert();login();s=st()
ck('nach dem Neustart ist alles noch da',[(n['name'],n['vlan'],n['up']) for n in s['nets']]==[('firma',10,1),('gast',20,1)] and [vm(n)['net'] for n in 'abcd']==[1,2,0,2])
q.kill();print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
