"""Übernahme von einem anderen Host: zwei Hosts am selben Netzwerk, dazu eine gefälschte Gegenstelle in Python.   Aufruf: peer_test.py [a|b|c|d]
Teil a: kopieren und umziehen zwischen zwei echten Hosts, Abbruch mitten in der Übertragung. Teil c: Umzug im laufenden Betrieb. Teil d: über IPv6. Teil b: falsche und bösartige Gegenstellen (braucht Port 443 am Testrechner).
Mit KV_ISO_A=<ISO> läuft Host a mit einer älteren Version."""
from h import Q;import sys,os,ssl,time,json,random,re,struct,subprocess,http.client,threading,socket,select
part=sys.argv[1] if len(sys.argv)>1 else 'a';bad=0;P=random.randint(21000,29000);W=random.randrange(30000,60000,8)
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
def until(f,t=60):
    e=time.time()+t
    while time.time()<e:
        if f():return True
        time.sleep(.4)
    return False
def switch():                                            # Ein Switch für beide Hosts und das Netz zum Testrechner (eigenes QEMU ohne Maschine)
    so=[socket.socket(socket.AF_INET,socket.SOCK_DGRAM) for _ in range(3)];mac={}
    for k,x in enumerate(so):x.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4<<20);x.bind(('127.0.0.1',W+k))
    subprocess.Popen([os.environ.get('QEMU','qemu-system-x86_64'),'-M','none','-display','none','-monitor','none','-serial','none','-netdev',f'user,ipv6=off,id=n,hostfwd=tcp:127.0.0.1:{P}-10.0.2.15:443,hostfwd=tcp:127.0.0.1:{P+1}-10.0.2.16:443','-netdev',f'dgram,id=w,local.type=inet,local.host=127.0.0.1,local.port={W+6},remote.type=inet,remote.host=127.0.0.1,remote.port={W+2}','-netdev','hubport,id=h1,hubid=0,netdev=n','-netdev','hubport,id=h2,hubid=0,netdev=w'],preexec_fn=lambda:__import__('ctypes').CDLL(None).prctl(1,9))
    while True:
        for x in select.select(so,[],[])[0]:
            f=x.recv(9999);k=so.index(x);mac[f[6:12]]=k;t=mac.get(f[:6])
            for j in range(3) if t is None else [t]:
                if j!=k:so[j].sendto(f,('127.0.0.1',W+4+j))
class Host:
    def __init__(s,n,port,ip,size=5):
        s.n,s.P,s.ip,s.ses=n,port,ip,'';s.disk=f'/tmp/peer-{part}-{n}.img';open(s.disk,'wb').truncate(size<<30)
        s.D=['-drive',f'file={s.disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
        q=Q('pi'+part+n,*s.D,'-drive',f'file={os.environ.get("KV_ISO_"+n.upper(),"../build/kernvisor.iso")},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0');s.menu(q,2);q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation '+n,q.wait('Installation abgeschlossen',60));q.kill()
    def menu(s,q,n):
        for _ in range(12):q.key('down');time.sleep(.3)
        q.key(*['up']*(n-1),'ret')
    def up(s):
        k=s.n=='b';N=['-netdev',f'dgram,id=w,local.type=inet,local.host=127.0.0.1,local.port={W+4+k},remote.type=inet,remote.host=127.0.0.1,remote.port={W+k}','-device',f'e1000,netdev=w,mac=52:54:00:00:00:0{s.n}']
        s.q=Q('p'+part+s.n,*s.D,*N,mem='2048');s.menu(s.q,1);return s.q.wait(re.escape(s.ip),60)
    def pw(s):q=s.q;q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b')
    def req(s,m,p,b=None,t=60):
        c=http.client.HTTPSConnection('127.0.0.1',s.P,timeout=t,context=ssl._create_unverified_context());c.request(m,p,b,{'X-KernVisor':'1','Cookie':s.ses});r=c.getresponse();d=r.read();h=r.getheader('Set-Cookie');s.ses=h.split(';')[0] if h else s.ses;c.close();return r.status,d
    def login(s):return s.req('POST','/api/login',b'geheim-123')[0]==200
    def st(s):return json.loads(s.req('GET','/api/state')[1])
    def vm(s,n):return next((x for x in s.st()['vms'] if x['name']==n),None)
    def op(s,n,o):return s.req('POST',f"/api/vm?op={o}&i={s.vm(n)['i']}",b'')[0]
    def text(s,n):
        d=s.req('GET',f"/api/screen?i={s.vm(n)['i']}&v=7&full=1")[1];w=struct.unpack(f'<{len(d)//2}H',d);return '\n'.join(bytes(c&255 for c in w[6+y*80:86+y*80]).decode('cp437').rstrip() for y in range(25)) if w[0]==1 else ''
    def see(s,n,p,t=60):
        ok=until(lambda:re.search(p,s.text(n)),t)
        if not ok:print(s.text(n))
        return ok
    def typ(s,n,x):s.req('POST',f"/api/text?i={s.vm(n)['i']}",x.encode())
    def new(s,n,disk,mem=128):return s.req('POST',f'/api/new?name={n}&mem={mem}&disk={disk}&guest=0',b'')[0]==200 and until(lambda:s.vm(n)['prep']<0,90)
    def boot(s,n):s.op(n,'start');return s.see(n,r'Start Nr\. \d+',90) and time.sleep(2) is None
    def off(s,n):s.op(n,'down');return until(lambda:s.vm(n)['state']==0,60)
    def peer(s):return json.loads(s.req('GET','/api/peer')[1])
    def call(s,p,b=b''):r=s.req('POST','/api/'+p,b);return r[0],json.loads(r[1]).get('text','')
    def step(s,n,t=30):return until(lambda:s.peer()['step'] in(n if isinstance(n,tuple) else (n,)),t)
    def ready(s,t=200):                                  # Ablauf zu Ende
        ok=until(lambda:not s.peer()['job'] and s.peer()['step'] in(0,2,5),t)
        if not ok:print(s.peer())
        return ok
    def log(s):return s.req('GET','/api/log')[1].decode()
B=Host('b',P+1,'10.0.2.16')
if part=='a':
    threading.Thread(target=switch,daemon=True).start();A=Host('a',P,'10.0.2.15');A.up();A.pw();A.login();B.up();B.pw();ck('beide Hosts laufen',until(B.login,20))
    ck('VM auf A',A.new('eins',400) and A.boot('eins'));A.typ('eins','dd if=/dev/urandom of=a bs=1M count=90; md5sum a > a.md5; echo gu\\t-$((40+2)) > stand; sync; echo FE\\RTIG\r'.replace('\\t','t').replace('\\R','""R'));A.see('eins','(?m)^FERTIG',90)
    A.off('eins');A.op('eins','prio&to=2');A.op('eins','snap&name=s1')
    ck('unbrauchbare Adressen',all(B.call('peer?ip='+x)[0]==409 for x in('','1.2.3','10.0.2.16','10.0.2.300')) and B.peer()['step']==0)
    B.call('peer?ip=10.0.2.99');ck('niemand unter dieser Adresse',until(lambda:'antwortet niemand' in B.peer()['msg'],20) and B.peer()['step']==0)
    ck('Verbindung',B.call('peer?ip=10.0.2.15')[0]==200 and B.step(2));A.q.send('w');A.q.wait('Weboberfläche',5);time.sleep(1);fp=B.peer()['fp'];ck('Fingerabdruck wie am Bildschirm von A',len(fp)==64 and fp in re.sub(r'[^0-9A-F]','',''.join(re.findall(r'(?:[0-9A-F]{2}:){15}[0-9A-F]{2}:?',A.q.text()))));A.q.send('\x1b')
    ck('ohne Anmeldung keine VM',B.call('peerget?i=0&name=eins')[0]==409);B.call('peerlogin',b'admin\nfalsch-falsch');ck('falsches Passwort',until(lambda:B.peer()['msg'],15) and B.peer()['step']==2 and 'Anmeldung nicht geklappt' in B.peer()['msg']);time.sleep(1)
    B.call('peerlogin',b'admin\ngeheim-123');ck('Anmeldung und Liste',B.step(5) and [(x['name'],x['state'],x['disk'],x['snaps']) for x in B.peer()['vms']]==[('eins',0,400,1)])
    ck('kopieren',B.call('peerget?i=0&name=eins&del=0')[0]==200 and B.call('peerget?i=0&name=eins&del=0')[0]==409 and B.ready() and 'Die Kopie ist fertig' in B.peer()['msg']);a,b=A.vm('eins'),B.vm('eins')
    ck('Original bleibt, Kopie hat eine eigene Adresse',a and b and a['mac']!=b['mac'] and a['state']==b['state']==0 and b['disk']==400)
    ck('Name ist hier schon vergeben',B.call('peerget?i=0&name=eins&del=1')[0]==409);chk='cat stand; md5sum -c a.md5\r'
    ck('Kopie läuft mit heilen Daten',B.boot('eins') and (B.typ('eins',chk) or B.see('eins',r'(?m)^gut-42\n+a: OK',30)));B.op('eins','stop');B.op('eins','delete')
    ck('Löschen nur bei gleichem Stand',A.req('POST',f"/api/vm?op=delete&i=0&runs={A.vm('eins')['runs']+1}",b'')[0]==409 and A.vm('eins'))
    # laufende VM umziehen
    A.boot('eins');A.typ('eins','echo neu > neu; sync\r');time.sleep(2);B.call('peerget?i=0&name=eins&del=1');ck('inzwischen eingeschaltet: nichts geschieht ungefragt',B.ready(20) and 'inzwischen eingeschaltet' in B.peer()['msg'] and A.vm('eins')['state']==1 and A.vm('eins')['down']==0);t=time.time();ck('laufende VM umziehen',B.call('peerget?i=0&name=eins&del=1')[0]==200 and B.ready() and 'läuft jetzt hier' in B.peer()['msg']);print(f'       {time.time()-t:.0f} s',B.peer()['msg'])
    if bad:print(A.vm('eins'),A.text('eins'),A.log()[-700:]);sys.exit(1)
    b=B.vm('eins');ck('auf A verschwunden, hier mit denselben Adressen und Einstellungen',A.vm('eins') is None and b['mac']==a['mac'] and b['prio']==2 and b['state']==1)
    ck('Daten heil',B.see('eins',r'Start Nr\. \d+',90) and time.sleep(2) is None and (B.typ('eins',chk+'cat neu\r') or B.see('eins',r'(?m)^gut-42\n+a: OK[\s\S]*^neu',30)))
    # Original wird vor dem Löschen wieder benutzt
    A.new('leer',2200,64);A.boot('leer');A.typ('leer','dd if=/dev/urandom of=a bs=1M count=60; sync; echo FE""RTIG\r');A.see('leer','(?m)^FERTIG',90);A.off('leer');B.call('peerlogin',b'admin\ngeheim-123');B.step(5);i=A.vm('leer')['i'];B.call(f'peerget?i={i}&name=leer&del=1');e=time.time()+200
    while time.time()<e and B.peer()['pct']<1:pass
    while time.time()<e and A.req('POST',f'/api/vm?op=start&i={i}',b'')[0]!=200:pass
    ck('Original startet gleich nach der Übertragung',A.vm('leer') and A.vm('leer')['state']==1);print('      ',B.peer());time.sleep(1);A.op('leer','stop')
    ck('dann bleibt es erhalten',B.ready() and 'inzwischen verwendet' in B.peer()['msg'] and A.vm('leer') and B.vm('leer'));B.op('leer','delete');A.op('leer','delete')
    # Abbruch mitten in der Übertragung
    A.new('drei',700);A.boot('drei');A.typ('drei','dd if=/dev/urandom of=a bs=1M count=600; md5sum a > a.md5; sync; echo FE""RTIG\r');A.see('drei','(?m)^FERTIG',200);A.off('drei');f0=B.st()['dsfree'];B.call('peerlogin',b'admin\ngeheim-123');B.step(5)
    i=A.vm('drei')['i'];B.call(f'peerget?i={i}&name=drei&del=1');until(lambda:B.peer()['pct']>=15,60);x=B.peer();A.q.kill();print('       Stromausfall von A bei',x['pct'],'%, Schritt',x['step'])
    B.q.key('l');time.sleep(45);A.up();until(A.login,20);until(B.login,20);ck('Übernahme endet mit Hinweis, ohne Reste',until(lambda:not B.peer()['job'],60) and B.peer()['bad']==1 and B.vm('drei') is None and B.st()['dsfree']==f0);print('      ',B.peer()['msg'])
    ck('Original ist heil',A.vm('drei') and A.boot('drei') and (A.typ('drei','md5sum -c a.md5\r') or A.see('drei','a: OK',60)));A.off('drei')
    B.call('peerend');B.call('peer?ip=10.0.2.15');B.step(2);B.call('peerlogin',b'admin\ngeheim-123');B.step(5);B.call(f'peerget?i={i}&name=drei&del=1');until(lambda:B.peer()['pct']>=15,60);B.q.kill();B.up();until(B.login,20)
    ck('Stromausfall von B: keine halbe VM, Original bleibt',B.vm('drei') is None and A.vm('drei') is not None and B.vm('eins') is not None);A.q.kill()
elif part=='c':
    threading.Thread(target=switch,daemon=True).start();A=Host('a',P,'10.0.2.15');A.up();A.pw();A.login();B.up();B.pw();ck('beide Hosts laufen',until(B.login,20))
    ck('VMs auf A',A.new('eins',600,256) and A.new('zeuge',64) and A.boot('eins') and A.boot('zeuge'));ip=re.search(r'eth0, ([0-9.]+)',A.text('eins'))[1]
    # im Arbeitsspeicher: eine Zufallsdatei und ein Zähler, auf der Festplatte: ständig neue Dateien mit Prüfsumme
    A.typ('eins','mkdir -p /ram; mount -t tmpfs -o size=150m x /ram; dd if=/dev/urandom of=/ram/a bs=1M count=100; md5sum /ram/a > /ram/s; dd if=/dev/urandom of=fest bs=1M count=80; md5sum fest > fest.md5; sync; echo FE""RTIG\r');ck('Daten angelegt',A.see('eins','(?m)^FERTIG',150))
    A.typ('eins','clear; n=0; while [ ! -e ende ]; do n=$((n+1)); dd if=/dev/urandom of=d$((n%40)) bs=64k count=9 2>/dev/null; md5sum d$((n%40)) > m$((n%40)); echo $n >> log; sleep 0.2; done &\r')
    def con():B.call('peerend');B.call('peer?ip=10.0.2.15');B.step(2);B.call('peerlogin',b'admin\ngeheim-123');return B.step(5) and B.peer()
    def heil(H):                                      # dieselbe VM ohne Neustart, Zähler ohne Lücke, alle Prüfsummen stimmen
        H.typ('eins','clear\r');time.sleep(1);H.typ('eins','touch ende; sleep 2; md5sum -c /ram/s; md5sum -c fest.md5; i=0; b=0; while [ $i -lt 40 ]; do [ -e m$i ] && { md5sum -c m$i >/dev/null || b=$((b+1)); }; i=$((i+1)); done; echo kaputt $b; echo zeilen $(wc -l < log) n $n; seq 1 $(wc -l < log) | cmp - log && echo LUECKE""NLOS; dmesg | grep -ci error; echo FE""RTIG\r')
        ok=H.see('eins','(?m)^FERTIG',60);x=H.text('eins');print('       '+' | '.join(l for l in x.split('\n') if l.strip())[-330:]);return ok and all(w in x for w in('/ram/a: OK','fest: OK','kaputt 0','LUECKENLOS'))
    weiter='rm ende; n=$(wc -l < log); while [ ! -e ende ]; do n=$((n+1)); dd if=/dev/urandom of=d$((n%40)) bs=64k count=9 2>/dev/null; md5sum d$((n%40)) > m$((n%40)); echo $n >> log; sleep 0.2; done &\r'
    v=con()['vms'];ck('Umzug im Betrieb wird angeboten',[x['live'] for x in v]==[1,1]);a=A.vm('eins')
    def geht(H,n='eins'):return H.vm(n) and H.vm(n)['state']==1 and not H.vm(n)['sus']
    # Abbruch vor und während der Pause: Die VM läuft auf A weiter
    B.call(f"peerget?i={a['i']}&name=eins&del=1&live=1");until(lambda:B.peer()['pct']>=20,60);ck('rechnet während der Übertragung',geht(A));B.call('peerend');ck('Abbruch beim Übertragen: läuft auf A weiter',until(lambda:'abgebrochen' in A.log().split('Umzug begonnen')[-1],40) and geht(A) and B.vm('eins') is None)
    con();B.call(f"peerget?i={a['i']}&name=eins&del=1&live=1");ck('Arbeitsspeicher folgt im Betrieb',until(lambda:B.peer()['st']==3,120) and geht(A));B.call('peerend');ck('Abbruch dabei: läuft auf A weiter',until(lambda:'abgebrochen' in A.log().split('Umzug begonnen')[-1],40) and geht(A) and B.vm('eins') is None and B.st()['dsfree']>5000)
    # ein Abnehmer, der alles holt und dann verschwindet
    def holen(ende):
        c=ssl._create_unverified_context().wrap_socket(socket.create_connection(('127.0.0.1',A.P),timeout=60));c.sendall(f"GET /api/export?i={a['i']}&live=1 HTTP/1.1\r\nHost: x\r\nCookie: {A.ses}\r\nX-KernVisor: 1\r\n\r\n".encode());t=time.time();n=0;go=0;d=b'';still=[]
        def schau():
            while not still:
                if A.vm('eins')['sus']:still.append(1)
        while True:
            x=c.recv(1<<20);n+=len(x);d=(d+x)[-9:]
            if not go and time.time()-t>25:go=time.time();ok=geht(A);c.sendall(b'G');ende and threading.Thread(target=schau,daemon=True).start()
            if still:break
            if not x or d.endswith(b'0\r\n\r\n'):break
        still.append(0);c.close();return ok
    r0=a['runs'];ck('ohne Freigabe keine Pause, danach steht sie still',holen(False) and A.vm('eins')['sus']==2 and A.vm('eins')['runs']==r0);t=time.time()
    ck('nach einer Minute läuft sie von selbst weiter',until(lambda:geht(A),80) and time.time()-t>45);ck('Löschen mit altem Stand geht nicht',A.req('POST',f"/api/vm?op=delete&i={a['i']}&runs={r0}",b'')[0]==409 and geht(A))
    ck('Abbruch in der Pause',holen(True) and until(lambda:geht(A),20));ck('nichts verloren',heil(A));A.typ('eins','clear; '+weiter);a=A.vm('eins')
    con();t=time.time();B.call(f"peerget?i={a['i']}&name=eins&del=1&live=1");stop=0;last=None
    while time.time()-t<240 and (B.peer()['job'] or not geht(B)):
        x=B.peer()
        if (x['step'],x['st'])!=last:last=(x['step'],x['st']);print(f"       {time.time()-t:5.1f} s Schritt {last} {x['pct']} %")
        if not stop and A.vm('eins') and A.vm('eins')['sus']:stop=time.time()
        if x['bad'] or (not x['job'] and not B.vm('eins')):break
        time.sleep(.1 if not stop else 0)
    print(f"       insgesamt {time.time()-t:.0f} s, davon Pause {time.time()-stop:.1f} s:",B.peer()['msg']);b=B.vm('eins')
    if not ck('umgezogen und läuft',b and geht(B) and A.vm('eins') is None and b['mac']==a['mac']):print(A.log()[-900:],B.log()[-900:]);sys.exit(1)
    A.typ('zeuge',f'clear; ping -c 5 {ip}\r');ck('im Netzwerk unter derselben Adresse erreichbar',A.see('zeuge','[1-5] packets received',20));ck('ohne Neustart, nichts verloren',heil(B))
    # angehalten umziehen, danach B neu starten und erst dort fortsetzen
    A.op('zeuge','hold');until(lambda:A.vm('zeuge')['sus']==1,40);z=[x for x in con()['vms'] if x['name']=='zeuge'][0];ck('angehaltene VM umziehen',z['live'] and B.call(f"peerget?i={z['i']}&name=zeuge&del=1&live=1")[0]==200 and B.ready() and 'bleibt angehalten' in B.peer()['msg'] and B.vm('zeuge')['sus']==1)
    B.op('eins','hold');until(lambda:B.vm('eins')['sus']==1,60);B.q.kill();B.up();until(B.login,20);B.op('zeuge','start');B.op('eins','start');ck('nach einem Neustart fortgesetzt',until(lambda:geht(B) and geht(B,'zeuge'),40));B.typ('zeuge',f'clear; ping -c 5 {ip}\r');ck('beide leben',B.see('zeuge','[1-5] packets received',20) and heil(B));A.q.kill()
elif part=='d':                                          # alles über IPv6: feste und lokale Adressen, kein Router im Netz
    threading.Thread(target=switch,daemon=True).start();A=Host('a',P,'10.0.2.15');A.up();A.pw();A.login();B.up();B.pw();ck('beide Hosts laufen',until(B.login,20))
    def v6(H,m):H.call('hostnet?vlan=0&fixed=0&'+m);time.sleep(3);return until(lambda:H.login() and H.st()['host']['v6']==int(m[3]) and len(H.st()['host']['ip6'])==(2 if m[3]=='2' else 1),30)
    ck('ohne IPv6: Hinweis',B.call('peer?ip=fd00:7::15')[1].startswith('Dieser Host hat noch keine passende IPv6'));ck('IPv6 auf beiden Hosts',v6(A,'v6=2&ip6=fd00:7::15/64') and v6(B,'v6=2&ip6=fd00:7::16/64'));LA=A.st()['host']['ip6'][1]
    ck('unbrauchbare Adressen',all(B.call('peer?ip='+x)[0]==409 for x in('fd00:7::16','ff02::1','::1','fd00:7:::15','fd00:7::15/64','fd00:8::15')) and B.peer()['step']==0) or print([(x,B.call('peer?ip='+x)) for x in('fd00:7::16','ff02::1','::1','fd00:7:::15','fd00:7::15/64','fd00:8::15')],B.peer())
    B.call('peer?ip=fd00:7::99');ck('niemand unter dieser Adresse',until(lambda:'antwortet niemand' in B.peer()['msg'],20) and B.peer()['step']==0)
    ck('VM auf A',A.new('eins',300) and A.boot('eins'));A.typ('eins','dd if=/dev/urandom of=a bs=1M count=60; md5sum a > a.md5; mkdir /ram; mount -t tmpfs x /ram; dd if=/dev/urandom of=/ram/a bs=1M count=20; md5sum /ram/a > /ram/s; sync; echo FE""RTIG\r');A.see('eins','(?m)^FERTIG',90)
    def con(ip):B.call('peerend');ck('Verbindung über '+ip,B.call('peer?ip='+ip)[0]==200 and B.step(2) and B.peer()['ip']==ip);B.call('peerlogin',b'admin\ngeheim-123');return B.step(5) and B.peer()
    v=con(LA)['vms'];ck('Liste über die lokale Adresse',[x['name'] for x in v]==['eins']);v=con('fd00:7::15')['vms'];a=A.vm('eins');t=time.time()
    ck('Umzug im laufenden Betrieb',v[0]['live']==1 and B.call(f"peerget?i={a['i']}&name=eins&del=1&live=1")[0]==200 and B.ready() and until(lambda:B.vm('eins') and B.vm('eins')['state']==1,20) and A.vm('eins') is None) or print(B.peer(),A.log()[-500:]);print(f'       {time.time()-t:.0f} s',B.peer()['msg'])
    ck('Anmeldung kam über IPv6','(fd00:7::16)' in A.log());B.typ('eins','clear; md5sum -c a.md5 /ram/s\r');ck('Daten heil, ohne Neustart',B.see('eins',r'a: OK\n+/ram/a: OK',60))
    A.q.kill();B.q.kill()
else:
    # B hängt allein am Netz, unter 10.0.2.2 antwortet dieser Testrechner
    os.system('cd /tmp;for k in 1 2;do openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout pk$k.pem -out pc$k.pem -days 30 -subj /CN=x 2>/dev/null;done;openssl req -x509 -newkey rsa:2048 -nodes -keyout pk3.pem -out pc3.pem -days 30 -subj /CN=x 2>/dev/null')
    B.up=lambda:(setattr(B,'q',Q('pbb',*B.D,'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P+1}-:443','-device','e1000,netdev=n',mem='2048')),B.menu(B.q,1),B.q.wait(r'10\.0\.2\.15',60))[2];B.up();B.pw();B.login()
    cert=1;ans=None;seen=[]
    def ctx():c=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);c.load_cert_chain(f'/tmp/pc{cert}.pem',f'/tmp/pk{cert}.pem');return c
    def serve(s):
        try:
            if cert==0:s.recv(99);s.sendall(random.randbytes(3000));s.close();return
            s=ctx().wrap_socket(s,server_side=True);d=b''
            while b'\r\n\r\n' not in d:
                x=s.recv(9999)
                if not x:return
                d+=x
            n=int(re.search(rb'Content-Length: (\d+)',d)[1])
            while len(d.split(b'\r\n\r\n',1)[1])<n:d+=s.recv(9999)
            seen.append(d);ans(s,d);s.close()
        except (OSError,ssl.SSLError):pass
    L=socket.create_server(('127.0.0.1',443))
    threading.Thread(target=lambda:[threading.Thread(target=serve,args=(L.accept()[0],),daemon=True).start() for _ in iter(int,1)],daemon=True).start()
    def go(c):
        global cert
        cert=c;B.call('peerend');B.call('peer?ip=10.0.2.2');until(lambda:B.peer()['step'] in(0,2),20);return B.peer()
    ck('Unsinn statt TLS',go(0)['step']==0);ck('Zertifikat mit RSA: keine Verbindung',go(3)['step']==0)
    p=go(1);ok=p['step']==2;fp=subprocess.run('openssl x509 -in /tmp/pc1.pem -noout -fingerprint -sha256',shell=True,capture_output=True,text=True).stdout.split('=')[1].strip().replace(':','');ck('Fingerabdruck stimmt, noch keine Anfrage gesendet',ok and p['fp']==fp and not seen)
    cert=2;B.call('peerlogin',b'admin\ngeheim-456');ck('anderes Zertifikat: Passwort bleibt hier',until(lambda:B.peer()['msg'],20) and 'anderes Zertifikat' in B.peer()['msg'] and not seen)
    R=lambda b,h=b'',c=b'200 OK':b'HTTP/1.1 '+c+b'\r\n'+h+b'Content-Length: %d\r\n\r\n'%len(b)+b;CK=b'Set-Cookie: kvsitzung='+b'ab'*16+b'; Path=/\r\n'
    good={'vms':[{'i':3,'name':'fern','state':0,'sus':0,'mem':64,'disk':16,'disk2':0,'runs':7,'prio':0,'cap':100,'mac':'02:11:22:33:44:55','snaps':[]}]}
    import zlib;hd=lambda disk,ver=1:(lambda h:h[:8]+struct.pack('<I',zlib.crc32(h))+h[12:])(b'KVBACKUP'+bytes(4)+struct.pack('<IQII',ver,disk,64,0)+b'fern'.ljust(32,b'\0')+bytes(512-64))
    def rec(k,a,d=b''):h=struct.pack('<IIQI',k,len(d),a,zlib.crc32(d) if d else 0);return h+struct.pack('<I',zlib.crc32(h))+d
    ra=random.Random(4);data=[ra.randbytes(131072) if k%3 else None for k in range(32)];datei=hd(32768)+b''.join(rec(1,k,d) for k,d in enumerate(data) if d)+rec(4,sum(d is not None for d in data))
    chunk=lambda b,n=50000:b''.join(b'%x\r\n'%len(b[k:k+n])+b[k:k+n]+b'\r\n' for k in range(0,len(b),n))+b'0\r\n\r\n'
    exp=lambda:b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n'+chunk(datei);state=lambda:R(json.dumps(good).encode());deleted=[]
    def brav(s,d):
        if b'/api/login' in d:s.sendall(R(b'{}',CK))
        elif b'/api/state' in d:s.sendall(state())
        elif b'/api/export' in d:s.sendall(exp())
        elif b'op=delete' in d:deleted.append(d);s.sendall(R(b'{}'))
        else:s.sendall(R(b'{"text":"nein"}',c=b'409 Conflict'))
    def anm(a=brav):
        global ans
        ans=a;go(1);B.call('peerlogin',b'admin\ngeheim-456');B.step((2,5),20);return B.peer()
    ck('nachgebaute Gegenstelle: Anmeldung',anm()['step']==5 and seen[-2].split(b'\r\n\r\n')[1]==b'admin\ngeheim-456' and b'kvsitzung='+b'ab'*16 in seen[-1] and B.peer()['vms'][0]['name']=='fern')
    ck('umziehen',B.call('peerget?i=3&name=fern&del=1')[0]==200 and B.ready() and len(deleted)==1 and b'i=3&runs=7 ' in deleted[0] and B.vm('fern')['mac']=='02:11:22:33:44:55')
    if bad:print(B.peer(),deleted,B.st()['vms'],B.log()[-900:],seen[-1][:300]);sys.exit(1)
    r=B.req('POST',f"/api/vm?op=backup&i={B.vm('fern')['i']}",b'');ex=B.req('GET',f"/api/export?i={B.vm('fern')['i']}")[1];k=512;got={}
    while k<len(ex):
        kd,n,a=struct.unpack('<IIQ',ex[k:k+16]);k+=24
        if kd==1:got[a]=ex[k:k+n]
        k+=n
    ck('jeder Sektor stimmt',got=={k:d for k,d in enumerate(data) if d});B.op('fern','delete');f0=B.st()['dsfree']
    del good['vms'][0]['runs'];anm();ck('ältere Gegenstelle: nur kopieren',B.call('peerget?i=3&name=fern&del=1')[0]==409 and 'mindestens' in B.call('peerget?i=3&name=fern&del=1')[1] and B.peer()['step']==5);good['vms'][0]['runs']=7
    # Listen: beschädigt und bösartig
    def liste(b):
        def f(s,d):s.sendall(R(b'{}',CK) if b'login' in d else R(b))
        return anm(f)
    ck('unsinnige Listen',all(liste(b)['step']==2 or not B.peer()['vms'] for b in(b'',b'{',b'[]',b'{"vms":',b'{"vms":[',b'{"vms":[{',b'{"vms":[{"i":1,"name":"a',b'"vms"',b'{'*5000,b'['*300000,b'{"a":"'+b'\\'*999,b'{"vms":[{"i":77,"name":"x"}]}',b'{"vms":[{"name":""}]}')))
    ck('zu viele und seltsame VMs',len(liste(json.dumps({'vms':[dict(good['vms'][0],i=k%16,name='"<b>\\\n'+'x'*40+str(k)) for k in range(300)]}).encode())['vms'])<=16 and all(re.fullmatch('[A-Za-z0-9_-]{1,19}',x['name']) for x in B.peer()['vms']))
    ck('endloser Kopf',anm(lambda s,d:[s.sendall(b'HTTP/1.1 200 OK\r\nX: '+b'a'*9000)])['step']==2);ck('riesige Länge',anm(lambda s,d:s.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 99999999999999999999\r\n\r\n'+bytes(3000000)))['step']==2)
    good0=json.dumps(good).encode();n=0;ra=random.Random(9)
    for _ in range(60):
        b=bytearray(good0)
        for _ in range(ra.randrange(1,8)):b[ra.randrange(len(b))]=ra.choice(b'{}[]",:\\0a\n')
        n+=liste(bytes(b))['step'] in(2,5)
    ck('60 zufällig veränderte Listen',n==60 and B.st()['up']>0)
    # Übertragungen: abgeschnitten, verändert, falsche Stücke
    def holen(x):
        global ans
        def f(s,d):
            if b'/api/export' in d:s.sendall(x)
            else:brav(s,d)
        deleted.clear();anm(f);B.call('peerget?i=3&name=fern&del=1');B.ready(60);return B.peer()['bad']==1 and not deleted and B.vm('fern') is None
    e=exp();ck('abgeschnittene Übertragung',all(holen(e[:k]) for k in(40,300,60000,len(e)-5,len(e)-60)))
    x=bytearray(e);x[90000]^=1;ck('ein Bit verändert',holen(bytes(x)));ck('Ende fehlt',holen(b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n'+chunk(datei[:-24])));ck('falsche Stückgröße',holen(e.replace(b'\r\nc350\r\n',b'\r\nzz\r\n',1)) and holen(e.replace(b'\r\nc350\r\n',b'\r\nffffffffffffffff\r\n',1)))
    ck('Fehlermeldung der Gegenstelle erscheint',holen(R(b'{"text":"Gerade \\"nicht\\" <b>"}',c=b'409 Conflict')) and 'Gerade' in B.peer()['msg']);ck('nichts bleibt liegen',until(lambda:B.st()['dsfree']==f0,20))
    for k in range(25):
        x=bytearray(e)
        for _ in range(ra.randrange(1,5)):x[ra.randrange(len(x) if k%2 else 1200)]=ra.randrange(256)
        if not holen(bytes(x)) and B.vm('fern'):B.op('fern','delete')
    ck('25 zufällig veränderte Übertragungen, Host läuft',B.st()['up']>0 and until(lambda:B.st()['dsfree']==f0,20) and 'Ausnahme' not in B.log())
if part=='b':
    # Umzug im Betrieb mit einem echten, aber veränderten Datenstrom
    B.new('fern',16,64);B.boot('fern');mac=B.vm('fern')['mac'];i=B.vm('fern')['i']
    def rohr():                                       # Datenstrom einer laufenden VM, mit Freigabe für die Pause
        c=ssl._create_unverified_context().wrap_socket(socket.create_connection(('127.0.0.1',B.P),timeout=60));c.sendall(f"GET /api/export?i={i}&live=1 HTTP/1.1\r\nHost: x\r\nCookie: {B.ses}\r\nX-KernVisor: 1\r\n\r\n".encode());d=bytearray();go=False
        while not d.endswith(b'\r\n0\r\n\r\n'):
            x=c.recv(1<<20);d+=x
            if not x:break
            if not go and len(d)>1<<20:c.sendall(b'G');go=True
        c.close();d=bytes(d).split(b'\r\n\r\n',1)[1];o=b'';k=0
        while True:
            e=d.index(b'\r\n',k);n=int(d[k:e],16);o+=d[e+2:e+2+n];k=e+4+n
            if not n:return o
    lauf=rohr();ck('Datenstrom im Betrieb, danach steht die VM still',len(lauf)>8<<20 and B.vm('fern')['sus']==2);ck('läuft von selbst weiter',until(lambda:B.vm('fern')['state']==1 and not B.vm('fern')['sus'],80));B.op('fern','hold');until(lambda:B.vm('fern')['sus']==1,40)
    strom=B.req('GET',f'/api/export?i={i}&live=1')[1];ck('Datenstrom mit Zustand, VM bleibt angehalten',len(strom)>8<<20 and B.vm('fern')['sus']==1)
    ck('Host gibt sie nach dem Löschen frei',B.op('fern','delete')==200);S=B.st();f0=S['dsfree'];good={'sid':S['sid'],'khz':S['khz'],'vms':[dict(good['vms'][0],state=1,vcpu=1,mac=mac)]}
    def teile(x):
        z=[];k=512
        while k<len(x):n=struct.unpack('<I',x[k+4:k+8])[0];z.append(x[k:k+24+n]);k+=24+n
        return z
    recs=teile(strom);lr=teile(lauf);lk=lauf[:512]
    kind=lambda r:r[0];zu=[k for k,r in enumerate(recs) if kind(r)==5];kopf=strom[:512];wie=lambda k,a:rec(k,a)
    def neu(h):h=h[:8]+bytes(4)+h[12:];return h[:8]+struct.pack('<I',zlib.crc32(h))+h[12:]
    def live(x,roh=False,an=False):
        global ans
        y=x if roh else b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n'+chunk(x)
        def f(s,d):
            if b'/api/export' in d:good['vms'][0].update(state=0,sus=1);s.sendall(y);s.settimeout(1.5);[0 for _ in iter(lambda:s.recv(99),b'')]      # die Freigabe abholen, sonst verwirft das Schließen den Rest
            else:brav(s,d)
        good['vms'][0].update(state=int(an),sus=int(not an));deleted.clear();p=anm(f)
        if not p['vms'][0]['live'] or B.call('peerget?i=3&name=fern&del=1&live=1')[0]!=200:return 'nicht angeboten'
        B.ready(90);return B.peer()['msg']
    weg=lambda m:ck_(m) and B.peer()['bad']==1 and not deleted and B.vm('fern') is None
    ck_=lambda m:m!='nicht angeboten'
    ck('abgeschnitten vor, am Anfang und mitten im Zustand',all(weg(live(kopf+b''.join(recs[:k]))) for k in(zu[0],zu[0]+1,zu[8],zu[-1],len(recs)-1)))
    ck('Zustand ohne Verwaltung',weg(live(kopf+b''.join(recs[:zu[0]]+recs[zu[0]+1:]))));ck('Stück des Zustands fehlt',weg(live(kopf+b''.join(recs[:zu[20]]+recs[zu[20]+1:]))))
    ck('Zustand außerhalb des Bereichs',weg(live(kopf+b''.join(recs[:zu[1]])+rec(5,1<<30,bytes(131072))+recs[-1])));ck('Festplatte nach dem Zustand',weg(live(kopf+b''.join(recs[:zu[1]])+rec(1,0,bytes(131072))+recs[-1])))
    x=live(strom);ck('angehalten umgezogen',len(deleted)==1 and 'bleibt angehalten' in x and B.vm('fern')['sus']==1);B.op('fern','start');until(lambda:B.vm('fern')['state']==1,20);B.typ('fern','clear; echo le""bt\r');ck('VM antwortet',B.see('fern','(?m)^lebt',20));B.op('fern','stop');B.op('fern','delete')
    # dasselbe mit dem Strom einer laufenden VM: erst der Arbeitsspeicher, zuletzt die Verwaltung (Nummern 0 bis 15)
    num=lambda x:struct.unpack('<Q',x[8:16])[0];lz=[k for k,x in enumerate(lr) if kind(x)==5 and num(x)>15];lv=[k for k,x in enumerate(lr) if kind(x)==5 and num(x)<16];Lauf=lambda x:live(lk+b''.join(x),an=True)
    ck('im Betrieb: überall abgeschnitten',all(weg(Lauf(lr[:k])) for k in(1,lz[0]+1,lz[-1],lv[0],lv[-1],len(lr)-1)));ck('im Betrieb: Stück fehlt',weg(Lauf(lr[:lz[9]]+lr[lz[9]+1:])) and weg(Lauf(lr[:lv[0]]+lr[lv[0]+1:])))
    n=sum(kind(x)in(1,5) for x in lr);fremd=lambda a,d=bytes(131072):lr[:lv[0]]+[rec(5,a,d)]+lr[lv[0]:-1]+[rec(4,n+1)]
    ck('im Betrieb: Stück außerhalb des Speichers',weg(Lauf(fremd(1<<40))) and weg(Lauf(fremd((1+32+9)*16))))
    m=bytearray(lr[lv[0]][24:]);m[5000]^=1;ck('im Betrieb: Verwaltung verändert',weg(Lauf(lr[:lv[0]]+[rec(5,num(lr[lv[0]]),bytes(m))]+lr[lv[0]+1:])) and 'beschädigt' in B.peer()['msg'])
    x=Lauf(lr);ck('im Betrieb umgezogen und läuft',len(deleted)==1 and 'läuft hier weiter' in x and B.vm('fern')['state']==1);B.typ('fern','clear; echo le""bt\r');ck('VM antwortet',B.see('fern','(?m)^lebt',20));B.op('fern','stop');B.op('fern','delete')
    h=bytearray(lk);h[24:28]=struct.pack('<I',60000);ck('im Betrieb: zu wenig Arbeitsspeicher',weg(live(neu(bytes(h))+lauf[512:],an=True)));f1=B.st()['memfree'];ck('Arbeitsspeicher ist wieder frei',f1>=S['memfree']-8)
    o=strom[:512].index(struct.pack('<I',S['khz']))-40;h=bytearray(kopf);h[o]^=1;ck('anderer Prozessor',weg(live(neu(bytes(h))+strom[512:])) and 'verschiedene Prozessoren' in B.peer()['msg'])
    h=bytearray(kopf);h[24:28]=struct.pack('<I',60000);ck('zu wenig Arbeitsspeicher',weg(live(neu(bytes(h))+strom[512:])) and 'Arbeitsspeicher' in B.peer()['msg'])
    h=bytearray(kopf);h[o+52:o+56]=struct.pack('<I',4);ck('falsche Größe des Zustands',weg(live(neu(bytes(h))+strom[512:])))
    ck('normale Sicherung statt Umzug',weg(live(datei)));good['sid']^=1;ck('andere Version: wird nicht angeboten',live(kopf)=='nicht angeboten');good['sid']^=1;ck('nichts bleibt liegen',until(lambda:B.st()['dsfree']==f0,20) and 'Ausnahme' not in B.log())
B.q.kill();print('Fehler:',bad);sys.exit(bad>0)
