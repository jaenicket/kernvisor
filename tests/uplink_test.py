"""Zwei Netzwerkkarten im Host: Fällt ein Kabel aus, übernimmt die andere Karte. Adresse, Anmeldung und offene Verbindungen bleiben.
Aufruf: uplink_test.py e1000e igb   (erste und zweite Karte)"""
import sys;a,b=sys.argv[1:3];sys.argv=['uplink_test.py',f'{a}-uplink-{b}'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
src=src.replace("'-device',f'{dev},netdev=n']",f"'-netdev','hubport,id=h0,hubid=0,netdev=n','-netdev','hubport,id=h1,hubid=0','-netdev','hubport,id=h2,hubid=0','-device','{a},netdev=h1,id=k1,mac=52:54:00:aa:00:01','-device','{b},netdev=h2,id=k2,mac=52:54:00:aa:00:02','-object','filter-dump,id=fd,netdev=n,file=/tmp/uplink-{a}.pcap']")
exec(src)
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
time.sleep(7);q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);mac=re.search(r'(?:[0-9a-f]{2}:){5}[0-9a-f]{2}',q.text())[0];ck('Netzwerkbild am Host nennt die Reserve','1 weitere bereit' in q.text()) or print(q.text());q.send('\x1b');login()
n=lambda:[(x['on'],x['use']) for x in st()['nics']];al=lambda w:next((x['text'] for x in st()['alarms'] if w in x['text']),None)
ck('beide Karten verbunden, die erste arbeitet',n()==[(1,1),(1,0)] and mac.endswith('01') and not al('Netzwerkkarte'))
i=json.loads(req('POST','/api/new?name=a&mem=64&disk=0&guest=0',b'')[1])['i'];req('POST',f'/api/vm?op=start&i={i}',b'');ck('VM läuft',see(i,'Maschine "',60));typ(i,'ping -i 1 10.0.2.2 > /tmp/p &\r')
class F(http.client.HTTPSConnection):
    def connect(s):s.sock=X.wrap_socket(socket.create_connection((s.host,s.port),s.timeout),server_hostname='10.0.2.15')
offen=F('127.0.0.1',P,timeout=30)                 # eine Verbindung, die beide Wechsel überstehen soll
def weiter():
    offen.request('GET','/api/state',headers={'Cookie':'kvsitzung='+jar['k']});r=offen.getresponse();return r.status==200 and json.loads(r.read())['nics']
s0=offen.connect() or offen.sock
def runde(weg,da,erw,karte):
    q.cmd(f'set_link {weg} off');t=time.time();z=weiter();print(f'       Antwort nach {time.time()-t:.1f} s')
    ck(f'Kabel {karte} gezogen: die andere Karte übernimmt',bool(until(lambda:n()==erw,8)));ck('die offene Verbindung läuft weiter',bool(weiter()) and offen.sock is s0);ck('Alarm nennt die Karte',until(lambda:al(f'Netzwerkkarte {karte}') and 'weiter' in al(f'Netzwerkkarte {karte}'),8))
    typ(i,'killall -INT ping; sleep 1; clear; tail -3 /tmp/p; ping -i 1 10.0.2.2 > /tmp/p &\r');see(i,'packet loss',12);m=re.search(r'(\d+) packets transmitted, (\d+)',text(i));ck(f'VM erreicht das Netz weiter ({m and m[0]} angekommen)',bool(m) and int(m[1])-int(m[2])<=2 and int(m[2])>3)
    q.cmd(f'set_link {weg} on');ck('Kabel steckt wieder: Entwarnung, kein unnötiger Wechsel',until(lambda:not al('Netzwerkkarte'),12) and n()==da)
time.sleep(5);runde('k1',[(1,0),(1,1)],[(0,0),(1,1)],1);time.sleep(5);runde('k2',[(1,1),(1,0)],[(1,1),(0,0)],2)
q.cmd('set_link k1 off');q.cmd('set_link k2 off');time.sleep(3);q.cmd('set_link k2 on')
def da():
    try:return login()
    except Exception:return False
ck('beide weg, dann kommt die zweite zurück',until(da,60))
ck('gleiche Adresse, Karte 1 im Alarm',n()==[(0,0),(1,1)] and until(lambda:al('Netzwerkkarte 1'),5));q.cmd('set_link k1 on')
q.send('w');q.wait('MAC-Adresse',5);ck('MAC des Hosts ist unverändert',mac in q.text());q.send('\x1b')
L=req('GET','/api/log')[1].decode();ck('Protokoll nennt die Wechsel',L.count('übernimmt')==3)
d=open(f'/tmp/uplink-{a}.pcap','rb').read();ck('Rundrufe für Host und VM am Kabel',d.count(bytes.fromhex('803500010800060400 03'.replace(' ',''))+bytes.fromhex(mac.replace(':','')))>=3 and d.count(bytes.fromhex('80350001080006040003'))>=6)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
