"""Lauschmodus (promiscuous): eine VM empfängt allen Verkehr ihres Netzwerks, nicht nur den an sie gerichteten.
Drei VMs an einem internen Netzwerk: quelle und senke tauschen Pakete, lauscher hört zu.
Aufruf: promisc_test.py"""
import sys;sys.argv=['promisc_test.py','e1000-promisc'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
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
rx=lambda n:vm(n)['rx']                                  # vom Host gezählte, an diese VM zugestellte Bytes
# internes Netzwerk, drei VMs daran
req('POST','/api/netnew?name=intern&up=0',b'');w=st()['nets'][0]['i']
for nm in('quelle','senke','lauscher'):new_(nm,0);do(nm,f'net&to={w}')
ck('lauscher beginnt ohne Lauschmodus',vm('lauscher')['promisc']==0)
ck('alle drei VMs laufen',boot('quelle') and boot('senke') and boot('lauscher'))
sh('quelle','ifconfig eth0 172.16.0.1 netmask 255.255.255.0 up','172\\.16\\.0\\.1')
sh('senke','ifconfig eth0 172.16.0.2 netmask 255.255.255.0 up','172\\.16\\.0\\.2')
sh('lauscher','ifconfig eth0 172.16.0.3 netmask 255.255.255.0 up','172\\.16\\.0\\.3')
ck('quelle und senke erreichen sich',sh('quelle','ping -c 2 -W 2 172.16.0.2',r'2 packets received'))
flut='ping -q -c 100 -s 1400 -i 0.1 -W 1 172.16.0.2'     # rund 100 Pakete je Richtung, nicht an lauscher gerichtet
# ohne Lauschmodus: lauscher sieht den fremden Unicast nicht
a=rx('lauscher');sh('quelle',flut,r'packets transmitted',40);time.sleep(1);off=rx('lauscher')-a
ck('ohne Lauschmodus bleibt der fremde Verkehr aus',off<40000)
# Lauschmodus einschalten
ck('Schalter lässt sich setzen und bleibt gesetzt',do('lauscher','promisc&to=1')[0]==200 and vm('lauscher')['promisc']==1)
a=rx('lauscher');sh('quelle',flut,r'packets transmitted',40);time.sleep(1);on=rx('lauscher')-a
ck(f'mit Lauschmodus kommt der fremde Verkehr an (ohne {off} Bytes, mit {on} Bytes)',on>150000 and on>off*5)
# wieder aus
ck('Schalter wieder aus',do('lauscher','promisc&to=0')[0]==200 and vm('lauscher')['promisc']==0)
a=rx('lauscher');sh('quelle',flut,r'packets transmitted',40);time.sleep(1);off2=rx('lauscher')-a
ck(f'ohne Lauschmodus wieder still (wieder {off2} Bytes)',off2<40000)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
