"""Sicherungen auf ein Netzlaufwerk, zweiter Teil: ein eigener NFS-Server, der sich an die Regeln hält, aber alles tut, was sie erlauben (Stücke, Teilmengen, Bitten um Geduld,
verlorene Antworten, abgerissene Verbindungen), und einer, der Unsinn schickt.   Aufruf: nas2_test.py [e1000]   (als root, Port 111 muss frei sein)"""
import sys;dev=(sys.argv+['e1000'])[1];sys.argv=['nas2_test.py',dev+'-nas2'];src=open('backup_test.py').read();src=src[src.index("src=open('web_test.py')"):src.index("i=neu('quelle'")];exec(src)
import socketserver
R=random.Random(7);FS={};M=dict(frag=False,short=False,wait=0,cut=0,lost=set(),plus=True,nohandle=False,full=0,fuzz=0,verf=b'VERFVERF',deny=0);LOG=[]
U=struct.Struct('>I');u=lambda *a:b''.join(U.pack(x) for x in a);L=lambda x:struct.pack('>Q',x);op_=lambda b:u(len(b))+b+bytes(-len(b)%4)
def at(z,d=False):return u(2 if d else 1,0o755,1,0,0)+L(z)+L(z)+u(0,0)+L(1)+L(1)+u(0,0,0,0,0,0)
class C:
    def __init__(s,b):s.b=b;s.p=0
    def i(s):v=U.unpack_from(s.b,s.p)[0];s.p+=4;return v
    def q(s):v=struct.unpack_from('>Q',s.b,s.p)[0];s.p+=8;return v
    def o(s):n=s.i();v=s.b[s.p:s.p+n];s.p+=(n+3)//4*4;return v
NM={0:'NULL',3:'LOOKUP',6:'READ',7:'WRITE',8:'CREATE',12:'REMOVE',14:'RENAME',16:'READDIR',17:'READDIRPLUS',18:'FSSTAT',19:'FSINFO',21:'COMMIT'}
H=lambda n:b'F'+n.encode();N_=lambda h:h[1:].decode()
def nfs(p,c):
    LOG.append(NM.get(p,p));W0=u(0,0)
    if M['wait'] and p in(3,6,7,8,14,17,21) and R.random()<.15 and M['wait']>0:M['wait']-=1;return u(10008)+(W0 if p in(7,8,12,21) else u(0))+(W0 if p==14 else b'')
    if p==19:return u(0,1)+at(0,True)+u(1<<20,1<<20,1,1<<20,1<<20,1,4096)+L(1<<40)+u(0,1,27)
    if p==18:return u(0,1)+at(0,True)+L(9<<30)+L(8<<30)+L(5<<30)+L(9)+L(9)+L(9)+u(0)
    if p==3:
        c.o();n=c.o().decode();return u(0)+op_(H(n))+u(1)+at(len(FS[n]))+u(0) if n in FS else u(2,0)
    if p==8:c.o();n=c.o().decode();FS[n]=bytearray();return u(0)+(u(0,0) if M['nohandle'] else u(1)+op_(H(n))+u(1)+at(0))+W0
    if p==7:
        n=N_(c.o());o=c.q();c.i();st=c.i();d=c.o()
        if n not in FS:return u(70)+W0
        if M['full'] and o+len(d)>M['full']:return u(28)+W0
        if M['short'] and len(d)>5000 and R.random()<.4:d=d[:R.randrange(1,len(d))]
        f=FS[n]
        if len(f)<o:f.extend(bytes(o-len(f)))
        f[o:o+len(d)]=d;return u(0)+W0+u(len(d),0)+M['verf']
    if p==21:return u(0)+W0+M['verf']
    if p==6:
        n=N_(c.o());o=c.q();k=c.i();d=bytes(FS[n][o:o+k])
        if M['short'] and len(d)>5000 and R.random()<.4:d=d[:R.randrange(1,len(d))]
        return u(0,0)+u(len(d),o+len(d)>=len(FS[n]))+op_(d)
    if p==14:
        c.o();a=c.o().decode();c.o();b=c.o().decode()
        if a not in FS:return u(2)+W0+W0
        FS[b]=FS.pop(a);return u(0)+W0+W0
    if p==12:c.o();n=c.o().decode();return u(0 if FS.pop(n,None) is not None else 2)+W0
    if p in(16,17):
        if p==17 and not M['plus']:return u(10004,0)
        c.o();k=c.q();e=sorted(['.','..','lost+found','x'*200]+list(FS));o=u(0,0)+b'COOKIEVF'
        for j in range(k,min(k+3,len(e))):o+=u(1)+L(j+1)+op_(e[j].encode())+L(j+1)+(b'' if p==16 else (u(1)+at(len(FS.get(e[j],b'')))+u(0)))
        return o+u(0,k+3>=len(e))
    return None
class S_(socketserver.BaseRequestHandler):
    def rx(s,n):
        b=b''
        while len(b)<n:
            x=s.request.recv(n-len(b))
            if not x:raise EOFError
            b+=x
        return b
    def handle(s):
        try:
            while True:
                b=b'';l=0
                while not l:h=U.unpack(s.rx(4))[0];l=h>>31;b+=s.rx(h&0x7FFFFFFF)
                c=C(b);x=c.i();assert c.i()==0 and c.i()==2;pr,ve,p=c.i(),c.i(),c.i();fl=c.i();cr=c.o();c.i();c.o();assert fl==1
                if pr==100000:assert ve==2 and p==3;q=c.i(),c.i(),c.i();r=u(PORT) if q[1:]==(3,6) else u(0)
                elif pr==100005:assert ve==3 and p==1;r=u(0)+op_(b'WURZEL')+u(1,1) if c.o()==b'/daten' else u(13)
                else:assert pr==100003 and ve==3;r=nfs(p,c)
                if M['deny'] and pr==100003:s.tx(u(x,1,1,1,1));continue
                if pr==100003 and NM.get(p) in M['lost']:M['lost'].discard(NM[p]);LOG.append('weg');return
                if pr==100003 and M['cut'] and p in(6,7) and R.random()<.05:M['cut']-=1;LOG.append('ab');return
                if r is not None:
                    a=u(x,1,0,0,0,0)+r
                    if M['fuzz'] and pr==100003 and p!=0:
                        a=bytearray(a);w=R.randrange(5)
                        if w==0:a=a[:R.randrange(24,len(a)+1)]
                        elif w==1:
                            for _ in range(3):a[R.randrange(24,min(len(a),200))]=R.randrange(256)
                        elif w==2:k=R.randrange(6,min(len(a)//4,40));a[k*4:k*4+4]=R.choice([b'\xff'*4,b'\x7f\xff\xff\xff',b'\0\0\xff\xff',b'\0\0\0\1'])
                        elif w==3:a+=os.urandom(R.randrange(4000))
                        a=bytes(a)
                    s.tx(a)
        except(EOFError,ConnectionError,OSError,UnicodeDecodeError,KeyError,struct.error):pass      # der Host schickt verfälschte Angaben des Servers zurück
    def tx(s,a):
        if M['frag']:
            o=b''
            while a:k=R.randrange(1,max(2,len(a)+1)) if len(a)<3000 else R.randrange(1,40000);o+=U.pack((len(a)<=k)<<31|len(a[:k]))+a[:k];a=a[k:]
            s.request.sendall(o)
        else:s.request.sendall(U.pack(1<<31|len(a))+a)
class T_(socketserver.ThreadingTCPServer):allow_reuse_address=True;daemon_threads=True;request_queue_size=50
V1=T_(('127.0.0.1',111),S_);V2=T_(('127.0.0.1',0),S_);PORT=V2.server_address[1]
for w in(V1,V2):threading.Thread(target=w.serve_forever,daemon=True).start()
nas=lambda:json.loads(req('GET','/api/nas')[1])
def ruhig(t=90):until(lambda:not nas()['job'],t);return nas()
def setz(path='/daten'):r=req('POST','/api/nas?srv=10.0.2.2&uid=5&gid=6',path.encode());return ruhig()
op=lambda o,b='',**k:req('POST',f'/api/nasop?op={o}'+''.join(f'&{a}={c}' for a,c in k.items()),b.encode())
def sich(i,t=120):r=do('nas',i);assert r[0]==200,r;return ruhig(t)
gut=lambda:[n for n in FS if n.endswith('.kvsicherung')]
typ=lambda i,s:req('POST',f'/api/text?i={i}',s.encode())
i=neu('zwei',128,60,guest=0);r=do('disk2',i,to=40);until(lambda:vm('zwei')['prep']<0);do('start',i);ck('VM mit zwei Festplatten läuft',r[0]==200 and see(i,'Start Nr. 1[^0-9]'))
typ(i,'head -c 20000000 /dev/urandom > a; md5sum a > a.m; dd if=/dev/urandom of=/dev/vdb bs=1M count=30 2>/dev/null; sync; echo da-$((1+1))\r');ck('Daten auf beiden',see(i,'da-2',60));time.sleep(1)
ck('Einrichtung',not setz()['bad']);n=sich(i);ck('einfache Sicherung',not n['bad'] and len(gut())==1);B=bytes(FS[gut()[0]]);x0,_=lesen(B) if len(B)>1000 else (b'',0)
def lesen2(b):                                  # beide Festplatten hintereinander
    d1,d2=struct.unpack_from('<Q',b,16)[0],struct.unpack_from('<Q',b,66)[0];return b
a,l,_=lage('zwei');ck('erste Platte stimmt',bytes(x0[:l])==lies(a,l))
def haken(t,e,b):                               # Host antwortet nicht: Speicherabbild zum Nachsehen
    sys.__excepthook__(t,e,b)
    if os.environ.get('KV_ABBILD'):
        q.cmd('gdbserver tcp:127.0.0.1:12399');time.sleep(1);A_=os.environ['KV_ABBILD'];elf=os.environ.get('KV_ELF','../src/kernvisor.elf')
        g=['-ex','info threads','-ex','thread apply all bt 12','-ex','detach'];print(subprocess.run(['gdb','-batch',elf,'-ex','target remote 127.0.0.1:12399',*g],capture_output=True,text=True,timeout=60,stdin=subprocess.DEVNULL).stdout)
        time.sleep(2);q.cmd('cont');time.sleep(3);q.cmd(f'pmemsave 0 0x7ff00000 {A_}');time.sleep(20)
    q.kill()
sys.excepthook=haken
NUR=os.environ.get('KV_NUR')                       # nur Fälle mit diesem Wort
def fall(name,ok,log='',**k):
    if NUR and not re.search(NUR,name):return
    M.update(k);FS.clear();LOG.clear();n=sich(i,200);g=gut();e=ok(n,g) and (not log or log in LOG);ck(name,e)
    if not e:
        print('      ',n['msg'],list(FS),LOG[-12:]);z=bytes(FS[g[0]]) if g else b'';print('      ',len(z),len(B),next((j for j in range(512,min(len(z),len(B))) if z[j]!=B[j]),None))
    M.update(frag=False,short=False,wait=0,cut=0,lost=set(),plus=True,nohandle=False,full=0,fuzz=0,deny=0)
heil=lambda n,g:not n['bad'] and len(g)==1 and len(FS)==1 and lesen(bytes(FS[g[0]]))==lesen(B)
do('hold',i);ck('VM angehalten',until(lambda:vm('zwei')['sus']==1,60));n=sich(i);ck('angehaltene VM lässt sich sichern',not n['bad']);B=bytes(FS[sorted(gut())[-1]])
for _ in range(int(os.environ.get('KV_MAL','1'))):
    fall('Antworten in vielen Stücken',heil,frag=True);fall('Server schreibt nur Teile',heil,short=True);fall('Server bittet um Geduld',heil,wait=6)
    fall('Verbindung reißt mehrmals ab, es geht weiter',heil,'ab',cut=5);fall('Antwort auf Umbenennen geht verloren',heil,'weg',lost={'RENAME'});fall('Antwort auf Anlegen und Abschluss gehen verloren',heil,'weg',lost={'CREATE','COMMIT','READDIRPLUS'})
    fall('Server ohne Verzeichnis mit Eigenschaften',heil,'READDIR',plus=False);fall('Server nennt die neue Datei nicht',heil,'LOOKUP',nohandle=True)
    fall('Netzlaufwerk voll: Meldung, nichts bleibt liegen',lambda n,g:n['bad'] and 'kein Platz' in n['msg'] and not FS,full=9000000);fall('Zugriff verweigert',lambda n,g:n['bad'] and 'weist diesen Host ab' in n['msg'],deny=1)
if NUR:q.kill();sys.exit(bad>0)
# Zurück mit denselben Launen
FS.clear();n=sich(i);f=gut()[0];op('list');ruhig()
for t,k in(('stückweise',dict(frag=True,short=True)),('mit Abrissen',dict(cut=4,wait=3))):
    M.update(k);r=op('restore',f,name='neu');n=ruhig(200);M.update(frag=False,short=False,cut=0,wait=0);ok=r[0]==200 and not n['bad'] and until(lambda:vm('neu') and vm('neu')['prep']<0,60);aa=lage('neu') if ok else None;ck('Wiederherstellen '+t,ok and lies(aa[0],aa[1])==lies(a,l) and vm('neu')['disk2']==40);print('      ',n['msg'] if not ok else '');do('delete',vm('neu')['i']) if vm('neu') else 0
FS[f][len(FS[f])//2]^=1;fr=st()['dsfree'];op('restore',f,name='neu');n=ruhig();ck('beschädigte Datei wird abgelehnt, nichts bleibt',n['bad'] and 'beschädigt' in n['msg'] and not vm('neu') and st()['dsfree']==fr);print('      ',n['msg'])
FS['a@b_2020-01-01_000000.kvsicherung']=bytearray(b'Quatsch'*100);op('list');ruhig();op('restore','a@b_2020-01-01_000000.kvsicherung',name='neu');n=ruhig();ck('fremder Inhalt wird abgelehnt',n['bad'] and not vm('neu'))
# Unsinn vom Server: Der Host bleibt stehen, meldet sich und räumt auf
M['fuzz']=1;t0=time.time();c_=0
while time.time()-t0<75:
    w=R.randrange(3);FS.clear();FS[f]=bytearray(B)
    if w==0:do('nas',i)
    elif w==1:op('list')
    else:op('restore',f,name='neu')
    until(lambda:not nas()['job'],3);op('stop');until(lambda:not nas()['job'],8);c_+=1
    if vm('neu'):until(lambda:vm('neu')['prep']<0,30);do('delete',vm('neu')['i'])
M['fuzz']=0;ck(f'{c_} Aufträge mit unsinnigen Antworten überstanden',c_>8 and until(lambda:not nas()['job'],60) and st()['dsfree']==fr);FS.clear();n=sich(i);ck('danach sichert er wie zuvor',heil(n,gut()))
do('start',i);until(lambda:vm('zwei')['state']==1 and not vm('zwei')['sus'],60);typ(i,'md5sum -c a.m\r');ck('die VM rechnet weiter',see(i,'a: OK',40));q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
