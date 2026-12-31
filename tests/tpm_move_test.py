"""TPM unter Dauerlast (jede Runde verlängert ein PCR, unterschreibt und zählt im dauerhaften Speicher) beim Anhalten, bei Snapshots mit Arbeitsspeicher, beim Umzug auf einen zweiten Host und mit einem Klon daneben.
Aufruf: tpm_move_test.py virtio | ide [Prozessoren]   Braucht /tmp/tpmos.iso aus mktpmos.sh"""
import sys;mode=sys.argv[1];NV=int((sys.argv+['2'])[2]);src=open('peer_test.py').read();a=src.index('B=Host(');import collections;SP=collections.deque(maxlen=1500000);sys.argv=['peer_test.py','t'+mode];exec(src[src.index('from h import'):a].replace("mem='2048'","mem='3072'").replace("f=x.recv(9999);","f=x.recv(9999);SP.append((time.time(),so.index(x),len(f),f[:80]));"))
from PIL import Image
G={};z=open('../build/linux-source-6.8.0/lib/fonts/font_8x16.c').read();z=bytes(int(x,16) for x in re.findall(r'^\s*0x([0-9a-f]{2}),',z,re.M))
for n in range(32,127):G[z[n*16:n*16+16]]=chr(n)
def lies(s,v):                                             # Text der Linux-Konsole im Grafikbild erkennen
    d=s.req('GET',f"/api/screen?i={s.vm(v)['i']}&v=9&full=1")[1];w=struct.unpack(f'<{len(d)//2}H',d)
    if w[0]!=2:return ''
    im=Image.new('L',(w[1],w[2]));p=6
    for _ in range(w[5]):
        x,y,n=w[p]*32,w[p+1]*32,w[p+2];p+=3;a=b''
        for k in range(p,p+n,2):a+=bytes([255 if w[k+1]&0x8410 else 0])*w[k]
        p+=n;tw=min(32,w[1]-x);im.paste(Image.frombytes('L',(tw,len(a)//tw),a),(x,y))
    W,H=im.size;by=im.convert('1').tobytes();st=(W+7)//8
    return '\n'.join(''.join(G.get(bytes(by[(r*16+k)*st+c] for k in range(16)),'?') for c in range(W//8)).rstrip() for r in range(H//16)).strip()
def warte(s,v,p,t=200):
    e=time.time()+t;a=''
    while time.time()<e:
        a=lies(s,v)
        if re.search(p,a):return a
        time.sleep(1)
    print(re.sub(r'[? \n]{9,}',' ',a),s.vm(v),s.log()[-500:]);return ''
def taste(s,v,k):s.req('POST',f"/api/keys?i={s.vm(v)['i']}",bytes([k,0,k|128,0,28,0,156,0]))
def runde(s,v):r=re.findall(r'RUNDE (\d+) GUT ZAEHLER ([0-9a-f]{6})',lies(s,v));return (int(r[-1][0]),int(r[-1][1],16)) if r else (0,0)
def weiter(s,v,n=10,t=90):                                 # die Last kommt weiter, ohne Fehler
    r=runde(s,v);ok=until(lambda:runde(s,v)[0]>=r[0]+n,t);a=lies(s,v);x=runde(s,v);gut=ok and x[1]-x[0]==warte.d and not re.search('NICHT GELUNGEN|FALSCH|(?i:error|call trace|lockup)',a)
    if not gut:print(a,s.log()[-500:])
    return gut
fertig=False
_req=Host.req
def nochmal(s,m,p,b=None,t=60):                            # Das Testnetz (libslirp) verliert selten eine Verbindung, wenn der Host kurz nicht antwortet: Abfragen dann wiederholen
    for k in range(4 if m=='GET' and t==60 else 1):
        try:return _req(s,m,p,b,15 if m=='GET' and t==60 else t)
        except TimeoutError:
            print('       neue Verbindung',flush=True)
            if k==3 or m!='GET':raise
Host.req=nochmal
def ende():
    if bad or not fertig:
        import pickle;pickle.dump(list(SP),open(f'/tmp/pakete-{mode}','wb'))
        for h in(A,B):print(h.q.text());h.q.mlog=b'';h.q.cmd('info registers -a');time.sleep(1);print(re.findall(rb'RIP=\w+|CPL=\d',h.q.mlog));time.sleep(.5);h.q.cmd('info registers -a');time.sleep(1);open(f'/tmp/reg-{mode}-'+h.n,'wb').write(h.q.mlog)
import atexit;atexit.register(ende)
threading.Thread(target=switch,daemon=True).start();A=Host('a',P,'10.0.2.15',9);A.up();A.pw();ck('Host A läuft',until(A.login,20))
b=open('/tmp/tpmos.iso','rb').read();ck('ISO hochgeladen',A.req('POST','/api/iso?name=tpmos',b,t=300)[0]==200);del b
ck('VM mit TPM',A.req('POST',f'/api/new?name=u&mem=512&disk=300&guest=2&compat={int(mode=="ide")}&uefi=1&sec=1&vcpu={NV}',b'')[0]==200 and until(lambda:A.vm('u')['prep']<0,60));A.op('u','start');ck('Installation in der VM',warte(A,'u','INSTALLATION FERTIG'))
A.op('u','stop');until(lambda:A.vm('u')['state']!=1);A.op('u','sec&to=3');A.op('u','start');a=warte(A,'u','BEREIT 1');ck('läuft mit TPM und Secure Boot','SECURE BOOT 1' in a and 'IDENTITAET GLEICH' in a)
taste(A,'u',38);warte(A,'u','RUNDE 5 GUT');x=runde(A,'u');warte.d=x[1]-x[0];ck('Dauerlast läuft',weiter(A,'u'))
kurz=os.environ.get('KURZ')
for k in range(0 if kurz else 3):A.op('u','hold');h=until(lambda:A.vm('u')['sus']==1,60);A.op('u','start');ck(f'Anhalten und Fortsetzen {k+1}',h and until(lambda:A.vm('u')['state']==1,60) and weiter(A,'u'))
if not kurz:
    ck('Snapshot mit Arbeitsspeicher',A.op('u','snap&name=s&mem=1')==200 and weiter(A,'u') and until(lambda:'sn' not in A.vm('u'),120));r1=runde(A,'u')
    A.op('u','stop');until(lambda:A.vm('u')['state']!=1);s=A.vm('u')['snaps'][0];ck('Snapshot enthält den Arbeitsspeicher',s['m']);A.op('u',f"revert&s={s['s']}&mem=1");until(lambda:A.vm('u')['prep']<0 and A.vm('u')['sus']==1,120);A.op('u','start');until(lambda:A.vm('u')['state']==1,60);r2=runde(A,'u');ck(f'zurückgesetzt: Runde {r1[0]}, dann {r2[0]}',0<r2[0]<r1[0] and weiter(A,'u'))
B=Host('b',P+1,'10.0.2.16',9);B.up();B.pw();ck('Host B läuft',until(B.login,20))
def umzug(q,z,ip,n):
    z.call('peerend');z.call('peer?ip='+ip);z.step(2);z.call('peerlogin',b'admin\ngeheim-123');z.step(5);v=[x for x in z.peer()['vms'] if x['name']==n][0];r1=runde(q,n)
    ok=ck('Umzug im Betrieb angeboten',v['live']) and z.call(f"peerget?i={v['i']}&name={n}&del=1&live=1")[0]==200 and z.ready(300);print('      ',z.peer()['msg']);return ck(f'umgezogen von {q.n} nach {z.n}',ok and until(lambda:z.vm(n) and z.vm(n)['state']==1,30) and not q.vm(n) and weiter(z,n) and runde(z,n)[0]>r1[0])
for k in range(int(os.environ.get('UMZUEGE','1'))):
    if not(umzug(A,B,'10.0.2.15','u') and umzug(B,A,'10.0.2.16','u')):break
A.op('u','stop');until(lambda:A.vm('u')['state']!=1);A.op('u','start');a=warte(A,'u',r'BEREIT 2');ck('Neustart nach allem: Siegel offen, gleiche Identität','SIEGEL OFFEN: geheim wort' in a and 'IDENTITAET GLEICH' in a and 'ABWEICHUNG 0' in a and 'BEGLAUBIGUNG GUT' in a);print(re.findall('ZAEHLER.*',a))
taste(A,'u',24);until(lambda:A.vm('u')['state']!=1,30);A.op('u','clone&name=w');until(lambda:A.vm('w') and A.vm('w')['prep']<0,90)
for n in 'uw':A.op(n,'start')
for n in 'uw':warte(A,n,'BEREIT 3',300);taste(A,n,38)
ck('Original und Klon rechnen gleichzeitig, jede VM mit ihrem eigenen TPM',all(warte(A,n,'RUNDE 5 GUT') for n in 'uw') and (setattr(warte,'d',(lambda x:x[1]-x[0])(runde(A,'u'))) or weiter(A,'u',10,150)) and weiter(A,'w',10,150))
for n in 'uw':A.op(n,'stop')
until(lambda:all(A.vm(n)['state']!=1 for n in 'uw'));d=A.req('GET',f"/api/export?i={A.vm('u')['i']}",t=300)[1];ck('Sicherung der ausgeschalteten VM auf Host B eingelesen',B.req('POST','/api/import?name=x',d,t=300)[0]==200 and until(lambda:B.vm('x')['prep']<0,60) and B.vm('x')['tpm']==1)
B.op('x','start');a=warte(B,'x',r'BEREIT 4');ck('dort öffnet sich das Siegel','SIEGEL OFFEN: geheim wort' in a and 'IDENTITAET GLEICH' in a)
fertig=True;A.q.kill();B.q.kill();os.unlink(A.disk);os.unlink(B.disk);print(f'[{mode}] Fehler: {bad}');sys.exit(bad>0)
