"""Sicherheitsrichtlinie je VM: fremde Absenderadressen. Zwei VMs an einem internen Netzwerk.
Der Switch verwirft gefälschte Absenderadressen; mit erlaubter Richtlinie kommen sie durch.
Aufruf: macfree_test.py"""
import sys;sys.argv=['macfree_test.py','e1000-macfree'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda n,o:req('POST',f"/api/vm?op={o}&i={vm(n)['i']}",b'')
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
mk=100
def sh(n,c,p='',t=60):
    global mk;mk+=1;typ(vm(n)['i'],f'clear; {c}; echo M$(({mk}+0))M\r');ok=see(vm(n)['i'],f'(?m)^M{mk}M',t);x=text(vm(n)['i']);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
def boot(n):r=do(n,'start');return r[0]==200 and see(vm(n)['i'],f'root@{n}',120) and time.sleep(2) is None
# internes Netzwerk: quelle hat eth0 am Hausnetz und eth1 am internen Netzwerk, senke steht ganz im internen Netzwerk
req('POST','/api/netnew?name=intern&up=0',b'');w=st()['nets'][0]['i']
new_('quelle',0);do('quelle',f'net2&to={w}')
new_('senke',0);do('senke',f'net&to={w}')
ck('neue VM beginnt mit eingeschaltetem Schutz',vm('quelle')['macfree']==0)
ck('beide VMs laufen',boot('quelle') and boot('senke'))
sh('quelle','ifconfig eth1 172.16.0.1 netmask 255.255.255.0 up','172\\.16\\.0\\.1')
sh('senke','ifconfig eth0 172.16.0.2 netmask 255.255.255.0 up','172\\.16\\.0\\.2')
ck('mit eigener Adresse erreichen sich die VMs',sh('quelle','ping -c 2 -W 2 172.16.0.2',r'2 packets received'))
# eine fremde Absenderadresse auflegen
forge='ifconfig eth1 down; ifconfig eth1 hw ether 02:00:00:00:00:09; ifconfig eth1 172.16.0.1 netmask 255.255.255.0 up'
ck('gefälschte Absenderadresse wird verworfen',sh('quelle',f'{forge}; ping -c 2 -W 1 172.16.0.2',' 0 packets received'))
# Richtlinie einschalten: fremde Absenderadressen zulassen
ck('Schalter lässt sich setzen und bleibt gesetzt',do('quelle','macfree&to=1')[0]==200 and vm('quelle')['macfree']==1)
sh('senke','ip neigh flush all; echo geleert','geleert')     # alten Eintrag der Gegenstelle entfernen, damit sie die neue Adresse lernt
sh('quelle','ip neigh flush all; echo geleert','geleert')    # eigenen Fehlversuch-Eintrag verwerfen, damit neu aufgelöst wird
ck('mit erlaubter Richtlinie kommt die fremde Adresse durch',sh('quelle','ping -c 3 -W 2 172.16.0.2',r'[123] packets received'))
# Richtlinie wieder ausschalten
ck('Schalter wieder aus',do('quelle','macfree&to=0')[0]==200 and vm('quelle')['macfree']==0)
sh('senke','ip neigh flush all; echo geleert','geleert')
ck('ohne Richtlinie wird wieder verworfen',sh('quelle',f'{forge}; ping -c 2 -W 1 172.16.0.2',' 0 packets received'))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
