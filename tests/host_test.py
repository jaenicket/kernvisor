"""Der Host liest den Hostnamen eines Gastes aus dessen DHCP-Anfrage (Option 12) mit und zeigt ihn an.
Das mitgelieferte Linux setzt seinen Namen auf den VM-Namen und sendet ihn beim DHCP mit.
Aufruf: host_test.py"""
import sys;sys.argv=['host_test.py','e1000-host'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda n,o:req('POST',f"/api/vm?op={o}&i={vm(n)['i']}",b'')
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
def boot(n):r=do(n,'start');return r[0]==200 and see(vm(n)['i'],f'root@{n}',120) and time.sleep(2) is None
new_('webhost',0)
ck('ausgeschaltete VM zeigt keinen Namen',not vm('webhost').get('host'))
ck('VM läuft',boot('webhost'))
ck('der Host zeigt den Hostnamen des Gastes',until(lambda:vm('webhost').get('host')=='webhost',30))
do('webhost','stop');ck('nach dem Ausschalten kein Name mehr',until(lambda:not vm('webhost').get('host'),20))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
