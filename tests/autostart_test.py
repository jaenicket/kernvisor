"""Auto-Start der VMs mit Reihenfolge und Verzögerung.
Zwei VMs starten mit dem Host: die zweitangelegte zuerst (Reihenfolge), die erstangelegte erst nach einer Wartezeit.
Aufruf: autostart_test.py"""
import sys;sys.argv=['autostart_test.py','e1000-autostart'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda n,o:req('POST',f"/api/vm?op={o}&i={vm(n)['i']}",b'')
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
DEL=20                                           # Wartezeit zwischen den beiden Starts in Sekunden
new_('erste',0);new_('zweite',0)                 # erste = Index 0, zweite = Index 1
# zweite soll zuerst starten (Reihenfolge 1), danach DEL Sekunden warten; erste hat Reihenfolge 2
for n,(au,order,sd) in {'erste':(1,2,0),'zweite':(1,1,DEL)}.items():
    do(n,'auto&to=1');do(n,f'order&to={order}');do(n,f'sdelay&to={sd}')
ck('Einstellungen gespeichert',vm('erste')['order']==2 and vm('zweite')['order']==1 and vm('zweite')['sdelay']==DEL and vm('erste')['auto']==1)
# Host neu starten: jetzt greift der Auto-Start
restart()
t0=time.time();tz=ta=None
while time.time()-t0<DEL+90 and (tz is None or ta is None):
    s={x['name']:x for x in st()['vms']}
    if tz is None and (s['zweite']['state']!=0 or s['zweite']['prep']>=0):tz=time.time()
    if ta is None and (s['erste']['state']!=0 or s['erste']['prep']>=0):ta=time.time()
    time.sleep(.5)
ck('die zweite VM startet zuerst',tz is not None and (ta is None or tz<=ta))
gap=(ta-tz) if (tz and ta) else -1
ck(f'die erste VM startet erst nach der Wartezeit (Abstand {gap:.0f}s, erwartet ~{DEL}s)',tz and ta and 12<=gap<=55)
ck('beide VMs laufen am Ende',until(lambda:vm('erste')['state']!=0 and vm('zweite')['state']!=0,120))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
