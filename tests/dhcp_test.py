"""Adressvergabe (DHCP) für interne Netzwerke: der Host vergibt selbst Adressen.
Zwei VMs an einem internen Netzwerk bekommen automatisch je eine Adresse und erreichen sich.
Aufruf: dhcp_test.py"""
import sys;sys.argv=['dhcp_test.py','e1000-dhcp'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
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
# internes Netzwerk mit Adressvergabe
req('POST','/api/netnew?name=intern&up=0',b'');w=st()['nets'][0]['i']
ck('neues internes Netzwerk ohne Adressvergabe',st()['nets'][0]['dhcp']==0)
ck('Adressvergabe lässt sich einschalten',req('POST',f'/api/netdhcp?n={w}&to=1',b'')[0]==200 and st()['nets'][0]['dhcp']==1)
new_('eins',0);do('eins',f'net&to={w}')
new_('zwei',0);do('zwei',f'net&to={w}')
ck('beide VMs laufen',boot('eins') and boot('zwei'))
# jede VM bekommt von selbst eine Adresse 10.<Netz>.0.x – ohne statische Einstellung
ck('eins bekommt automatisch eine Adresse',sh('eins','ifconfig eth0',fr'inet addr:10\.{w}\.0\.\d+'))
ck('zwei bekommt automatisch eine Adresse',sh('zwei','ifconfig eth0',fr'inet addr:10\.{w}\.0\.\d+'))
ck('der Host zeigt beide Adressen',until(lambda:vm('eins').get('ip','').startswith(f'10.{w}.0.') and vm('zwei').get('ip','').startswith(f'10.{w}.0.'),20))
a,b=vm('eins')['ip'],vm('zwei')['ip']
ck(f'die Adressen sind verschieden ({a} / {b})',a!=b)
ck('die VMs erreichen sich unter den vergebenen Adressen',sh('eins',f'ping -c 2 -W 2 {b}',r'2 packets received'))
# ausschalten lässt sich wieder
ck('Adressvergabe lässt sich ausschalten',req('POST',f'/api/netdhcp?n={w}&to=0',b'')[0]==200 and st()['nets'][0]['dhcp']==0)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
