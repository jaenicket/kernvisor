"""Der Host liest die IPv4-Adresse eines Gastes aus dessen Netzverkehr mit und zeigt sie an.
Aufruf: ip_test.py"""
import sys;sys.argv=['ip_test.py','e1000-ip'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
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
# VM am Hausnetz: bekommt per DHCP 10.0.2.16 (wie im QEMU-Benutzernetz)
new_('netz',0)
ck('ausgeschaltete VM zeigt keine IP',not vm('netz').get('ip'))
ck('VM läuft',boot('netz'))
ck('Gast hat seine Adresse',sh('netz','ifconfig eth0','10\\.0\\.2\\.16'))
sh('netz','ping -c 2 -W 2 10.0.2.2','')          # etwas Verkehr erzeugen, damit der Host die Adresse sicher sieht
ck('der Host zeigt die IP des Gastes',until(lambda:vm('netz').get('ip')=='10.0.2.16',20))
# nach dem Ausschalten verschwindet die Anzeige wieder
do('netz','stop');ck('nach dem Ausschalten keine IP mehr',until(lambda:not vm('netz').get('ip'),20))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
