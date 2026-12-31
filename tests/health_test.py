"""Gesundheit der Datenträger: Der Host liest SMART (SATA) und das Gesundheitsprotokoll (NVMe), zeigt die Werte und schlägt Alarm.
Aufruf: health_test.py     Mit QEMU4K (ide4k.patch) meldet auch die SATA-Platte einen drohenden Ausfall."""
import sys;sys.argv=['health_test.py','igb-uefi-health'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("if 'update' in v:")])
BAD='/tmp/health-bad';os.path.exists(BAD) and os.unlink(BAD)
if 'QEMU4K' in os.environ:os.environ.update(QEMU=os.environ['QEMU4K'],KV_SMARTBAD=BAD)
open('/tmp/health-s.img','wb').truncate(1<<30);D+=['-drive','file=/tmp/health-s.img,format=raw,if=none,id=s,cache=unsafe','-device','ide-hd,drive=s,bus=ide.3,id=sata1'];D[3]=D[3].replace('nvme,','nvme,id=nv1,')
src2=src[src.index("else:fresh(inst(new))")+5:src.index("o=lambda *a,i=None")];exec(src2)
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
dk=lambda bus:next((d for d in st()['disks'] if d['bus']==bus),{})
al=lambda w:next((a for a in st()['alarms'] if w in a['text']),None)
ck('beide Datenträger geben Auskunft',until(lambda:'bad' in dk('NVMe') and 'bad' in dk('SATA'),20));print('      ',st()['disks'])
n,s=dk('NVMe'),dk('SATA')
ck('NVMe: 50 °C, nicht abgenutzt, Datenspeicher',n.get('temp')==50 and n.get('used')==0 and n.get('err')==0 and n['store']==1)
ck('SATA: Temperatur und keine Fehler',s.get('temp')==31 and s.get('err')==0 and s['store']==0)
ck('ohne Grund kein Alarm',al('Datenträger') is None)
for bits,w,sev in((8,'nimmt keine Daten mehr an',3),(1,'kaum noch Reserveblöcke',3),(4,'baldigen Ausfall',3),(2,'sehr warm',2)):
    q.cmd(f'qom-set /machine/peripheral/nv1 smart_critical_warning {bits}');ok=until(lambda:al(w),40);a=al(w) or {};ck(f'NVMe meldet: {w}',ok and a['sev']==sev and a['vm']==-1)
q.cmd('qom-set /machine/peripheral/nv1 smart_critical_warning 0');ck('Entwarnung',until(lambda:not al('Datenträger'),40))
if 'QEMU4K' in os.environ:
    open(BAD,'w').close();ck('SATA-Platte erwartet ihren Ausfall',until(lambda:al('baldigen Ausfall'),40) and al('baldigen Ausfall')['sev']==3 and dk('SATA')['bad']==1);os.unlink(BAD);ck('Entwarnung für die SATA-Platte',until(lambda:not al('Datenträger'),40))
L=req('GET','/api/log')[1].decode('utf-8','replace');ck('Alarm und Entwarnung stehen im Protokoll','Alarm: Datenträger' in L and 'ist wieder in Ordnung' in L)
ck('der Host arbeitet weiter',json.loads(req('POST','/api/new?name=x&guest=0&mem=64&disk=64')[1]).get('i') is not None and until(lambda:vm('x')['prep']<0,60))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
