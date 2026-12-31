"""Gespiegelter Datenspeicher: einrichten, Ausfall im Betrieb, Neustart mit einem Datenträger, alter Stand, Stromausfall, Ersatz.
Aufruf: mirror_test.py <sata|nvme> <sata|nvme> [uefi]     erster und zweiter Datenträger. Vom NVMe-Datenträger startet nur UEFI."""
import sys;a,b=sys.argv[1:3];U='uefi' if 'uefi' in sys.argv else 'bios'
sys.argv=['mirror_test.py',f'e1000e-{U}-mirror-{a}-{b}'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("if 'update' in v:")])
import shutil
F={k:f'/tmp/mirror-{a}-{b}-{U}-{k}.img' for k in 'abc'}
for f in F.values():open(f,'wb').truncate(2<<30)
def dv(k,typ,port,boot):return ['-drive',f'file={F[k]},format=raw,if=none,id=d{k},cache=unsafe','-device',(f'nvme,drive=d{k},serial=kv{k},bootindex={boot}' if typ=='nvme' else f'ide-hd,drive=d{k},bus=ide.{port},model=PLATTE-{k.upper()},bootindex={boot}')+K4]
A,B,C=dv('a',a,0,2),dv('b',b,1,3),dv('c','nvme' if K4 else 'sata',3,4)
D=A;fresh(inst(new))
def boot(*d,need=True):
    global q,jar;q=Q(v+'-r',*[y for x in d for y in x],*N,mem='3072',uefi=uefi);menu(q,1);ok=q.wait('N Neu',60) and q.wait(r'10\.0\.2\.15',20)
    if need and not ck('Host startet',ok):print(q.text());sys.exit(1)
    cert();jar={}
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
def post(p):return json.loads(req('POST','/api/'+p,b'')[1])['text']
dk=lambda k:next((d for d in st()['disks'] if d['n']==k),{});mir=lambda:st()['mir'];log=lambda:req('GET','/api/log')[1].decode('utf-8','replace')
al=lambda w:next((x for x in st()['alarms'] if w in x['text']),None)
nr=lambda role:next((d['n'] for d in st()['disks'] if d['mir']==role),None)
exec(src[src.index('jar={};PEM='):src.index('p0=cert()')]+src[src.index('def req('):src.index('o=lambda *a,i=None')])
X=None;boot(A,B);q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
ck('zwei Datenträger, noch kein Spiegel',len(st()['disks'])==2 and mir()=={'st':0,'pct':0,'lost':0} and dk(nr(1))['store']==1);one=nr(1);two=3-one
i=json.loads(req('POST','/api/new?name=x&guest=0&mem=128&disk=96')[1])['i'];until(lambda:vm('x')['prep']<0,60);post(f'vm?op=start&i={i}');ck('VM läuft',see(i,'Start Nr. 1[^0-9]',60))
typ(i,'mount | grep " / "; df -m . | tail -1\n');typ(i,'dd if=/dev/urandom of=fest bs=1M count=8; sync; md5sum fest > summe; sync; echo FE""RTIG\n');ck('Daten liegen in der VM',see(i,'FERTIG',60))
ck('eigener Datenträger abgelehnt','eignet' in post(f'mirror?n={one}'))
# Einrichten, während die VM schreibt
typ(i,'rm -f halt; (n=0; while [ ! -e halt ]; do n=$((n+1)); dd if=/dev/urandom of=lauf bs=64k count=16 2>/dev/null; sync; md5sum lauf > laufs; sync; echo RUNDE $n; done; echo ANGE""HALTEN) &\n');see(i,'RUNDE 2',30)
t=time.time();ck('Spiegel einrichten',post(f'mirror?n={two}')=='' and mir()['st']==1);ck('Spiegel ist gefüllt',until(lambda:mir()['st']==2,200));print(f'       {time.time()-t:.0f} s');ck('Rollen stimmen',nr(1)==one and nr(2)==two)
rn=lambda:max([int(x) for x in re.findall(r'RUNDE (\d+)',text(i))] or [0])
n=rn();ck('VM schreibt dabei weiter',until(lambda:rn()>n+1,30))
def stop():typ(i,'touch halt\n');see(i,'ANGEHALTEN',30)
def cmpimg(x,y):                                 # alles hinter der Partitionstabelle, ohne Merkblock und Tabelle am Ende
    d=0;e=(2<<30)-(2<<20);rec=135168*512+1024*512
    with open(F[x],'rb') as f,open(F[y],'rb') as g:
        for o in range(1<<20,e,1<<20):
            f.seek(o);g.seek(o);p,r=f.read(1<<20),g.read(1<<20)
            if o==rec//(1<<20)*(1<<20):k=rec-o;p=p[:k]+p[k+8192:];r=r[:k]+r[k+8192:]
            if p!=r:d+=1;d<4 and print('      ungleich bei MiB',o>>20)
    return d==0
def off(op='off',hold=0):
    post(f'host?op={op}&hold={hold}')
    try:q.p.wait(100);return True
    except subprocess.TimeoutExpired:q.kill();return False
heil=lambda i:(typ(i,'clear; md5sum -c summe laufs\n'),see(i,'fest: OK',30) and see(i,'lauf: OK',30))[1]
stop();ck('Host schaltet sich aus',off());ck('beide Datenträger haben denselben Inhalt',cmpimg('a','b'))
# Start mit beiden, dann fällt der erste im Betrieb aus
boot(A,B);login();ck('nach dem Neustart gespiegelt, ohne Abgleich',mir()['st']==2);post(f'vm?op=start&i={i}');see(i,'Start Nr. 2[^0-9]',60);ck('Daten in der VM sind heil',heil(i))
typ(i,'rm -f halt; (n=0; while [ ! -e halt ]; do n=$((n+1)); dd if=/dev/urandom of=lauf bs=64k count=16 2>/dev/null; sync; md5sum lauf > laufs; sync; echo RUNDE $n; done; echo ANGE""HALTEN) &\n');see(i,'RUNDE 2',30)
q.cmd('drive_del da');t=time.time();ck('Ausfall erkannt, Alarm',until(lambda:al('nicht mehr gespiegelt'),40) and al('nicht mehr gespiegelt')['sev']==3 and mir()['lost']==1);print(f'       {time.time()-t:.1f} s:',(al('nicht mehr') or {}).get('text'));n=rn()
ck('die VM schreibt weiter',until(lambda:rn()>n+2,30));ck('der zweite Datenträger trägt den Datenspeicher',nr(1)==two and nr(2) is None);stop();ck('Daten nach dem Ausfall heil',heil(i));typ(i,'echo neu > stand; sync; echo GESI""CHERT\n');see(i,'GESICHERT',20)
ck('Protokoll nennt den Ausfall','ist ausgefallen' in log());ck('Host schaltet sich aus',off())
# nur der zweite: muss allein starten
boot(B);login();post(f'vm?op=start&i={i}');see(i,'Start Nr. 3[^0-9]',60);ck('Start allein vom zweiten Datenträger, Daten heil',heil(i));ck('Alarm bleibt',al('nicht mehr gespiegelt'));ck('Host schaltet sich aus',off())
# der alte kommt zurück: gilt nicht, obwohl er vorn steht
boot(A,B);login();post(f'vm?op=start&i={i}');see(i,'Start Nr. 4[^0-9]',60);typ(i,'clear; cat stand\n');ck('der neuere Stand gilt',see(i,r'^neu',20) and nr(1)==two and mir()['st']==0)
ck('erneut spiegeln',post(f'mirror?n={one}')=='' and until(lambda:mir()['st']==2 and not al('nicht mehr gespiegelt'),200))
# Stromausfall beim Schreiben
typ(i,'while :; do dd if=/dev/urandom of=lauf2 bs=64k count=16 2>/dev/null; sync; done\n');time.sleep(4);q.kill()
with open(F['b'],'r+b') as f:f.seek((135168+2048)*512+(8<<20));f.write(b'verschieden'*400)      # so weit können beide nach einem Stromausfall auseinanderliegen
boot(A,B);login();s=mir();ck('nach dem Stromausfall wird abgeglichen',s['st']==3 or 'abgeglichen' in log());ck('Abgleich fertig',until(lambda:mir()['st']==2,200));time.sleep(1)
post(f'vm?op=start&i={i}');ck('VM startet',see(i,'Start Nr. 5[^0-9]',60));typ(i,'clear; md5sum -c summe\n');ck('Daten heil',see(i,'fest: OK',30))
typ(i,'clear; sync; echo RUHE\n');time.sleep(26);q.kill();ck('beide Datenträger haben denselben Inhalt',cmpimg('a','b'))
# in Ruhe ausgeschaltet: kein Abgleich nötig. Danach fällt der zweite aus, ein dritter ersetzt ihn
boot(A,B,C);login();ck('Stromausfall in Ruhe: kein Abgleich',mir()['st']==2 and 'abgeglichen' not in log());g=nr(2);q.cmd('drive_del d'+'ab'[g-1] if g<3 else '');post(f'vm?op=start&i={i}')
ck('zweiter Ausfall erkannt',until(lambda:al('nicht mehr gespiegelt'),60));ck('VM läuft',see(i,'Start Nr. 6[^0-9]',60))
c=next(d['n'] for d in st()['disks'] if d['mir']==0 and d['n']!=g);e=post(f'mirror?n={c}')
ck('Ersatz füllen',e=='' and until(lambda:mir()['st']==2 and not al('nicht mehr gespiegelt'),200));ck('Spiegel entfernen',post('mirror?n=0')=='' and mir()=={'st':0,'pct':0,'lost':0});typ(i,'clear; md5sum -c summe\n');ck('Daten heil',see(i,'fest: OK',30))
q.kill();[os.unlink(f) for f in F.values()] if not bad else 0;print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
