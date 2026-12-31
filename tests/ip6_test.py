"""IPv6 des Hosts: ein kleiner Router und Rechner am Kabel mit eigener TCP-Umsetzung prüft Adressen, Nachbarn, Web und gefälschte Pakete.
Aufruf: ip6_test.py e1000 | e1000e | igb"""
import sys;dev=sys.argv[1];sys.argv=['ip6_test.py',dev+'-ipv6'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
import socket as so,random as ra,struct,threading,time,ssl
from ipaddress import IPv6Address as I6
A,B=ra.sample(range(30000,60000),2);src=src.replace("f'user,id=n,","f'user,ipv6=off,restrict=on,id=n,").replace("'-device',f'{dev},netdev=n']","""'-netdev',f'dgram,id=w,local.type=inet,local.host=127.0.0.1,local.port={A},remote.type=inet,remote.host=127.0.0.1,remote.port={B}','-netdev','hubport,id=h1,hubid=0,netdev=n','-netdev','hubport,id=h2,hubid=0,netdev=w','-netdev','hubport,id=h3,hubid=0','-device',f'{dev},netdev=h3']""")
wire=so.socket(so.AF_INET,so.SOCK_DGRAM);wire.bind(('127.0.0.1',B));exec(src)
a6=lambda s:I6(s).packed;ME=bytes.fromhex('020000000099');LL=a6('fe80::99');UL=a6('fd00:1:2:3::99');FAR=a6('2001:db8:9::1');NUL=bytes(16);ALL=a6('ff02::1')
log=[];con={};VL=None;raopt=None;haken=None;NB={LL:ME,UL:ME};dup=set();schlecht=[]
def cs(b):
    b+=b'\0'*(len(b)%2);s=sum(struct.unpack(f'>{len(b)//2}H',b))
    while s>>16:s=(s>>16)+(s&0xFFFF)
    return ~s&0xFFFF
def pk(src,dst,nh,b,ck=None,hop=255,mac=None):
    if ck is not None:b=b[:ck]+b'\0\0'+b[ck+2:];b=b[:ck]+struct.pack('>H',cs(src+dst+struct.pack('>II',len(b),nh)+b))+b[ck+2:]
    if mac is None:mac=b'\x33\x33'+dst[12:] if dst[0]==255 else HM
    f=mac+ME+(b'' if VL is None else struct.pack('>HH',0x8100,VL))+b'\x86\xdd'+struct.pack('>IHBB',6<<28,len(b),nh,hop)+src+dst+b;return f+bytes(max(0,60-len(f)))
def tx(f):wire.sendto(f,('127.0.0.1',A))
def icmp(src,dst,ty,b,**k):tx(pk(src,dst,58,bytes([ty,0,0,0])+b,2,**k))
def ra_(opts,src=LL,**k):icmp(src,ALL,134,struct.pack('>BBHII',64,0,1800,0,0)+opts,**k)
def pre(p,v=86400,pr=None,l=64,fl=0xC0):return struct.pack('>BBBBIII',3,4,l,fl,v,v if pr is None else pr,0)+a6(p)
def rx():
    while True:
        f=wire.recv(4096);v=None
        if f[6:12]!=HM:continue
        if f[12:14]==b'\x81\0':v=struct.unpack('>H',f[14:16])[0]&0xFFF;f=f[:12]+f[16:]
        if f[12:14]!=b'\x86\xdd':continue
        n,nh,hop=struct.unpack('>HBB',f[18:22]);s,d,p=f[22:38],f[38:54],f[54:54+n]
        if nh==0:nh=p[0];p=p[(p[1]+1)*8:]
        if cs(s+d+struct.pack('>II',len(p),nh)+p) or (d[0]==255 and f[:6]!=b'\x33\x33'+d[12:]):schlecht.append(f)
        log.append((time.time(),v,s,d,nh,hop,p,f))
        if v!=VL:continue
        if nh==58 and p[0]==135:
            t=p[8:24]
            if s==NUL and t in dup:icmp(LL,ALL,136,b'\x20\0\0\0'+t+b'\2\1'+ME)
            elif t in NB:icmp(t,s,136,b'\x60\0\0\0'+t+b'\2\1'+NB[t])
        elif nh==17 and haken:haken(s,d,p,hop)
        elif nh==58 and p[0]==133 and raopt:ra_(raopt)
        elif nh==6 and struct.unpack('>H',p[2:4])[0] in con:con[struct.unpack('>H',p[2:4])[0]].rein(p,n)
class T:                                          # TCP-Gegenstelle: bestätigt lückenlose Daten, wiederholt Unbestätigtes
    def __init__(s,src,dst,port=443,mss=1440,pmtu=1500):
        s.a=(src,dst);s.port=port;s.me=ra.randrange(20000,60000);s.seq=ra.randrange(1<<32);s.ack=0;s.buf=b'';s.fin=s.rst=False;s.una=s.seq;s.big=0;s.mss=None;s.pmtu=pmtu;s.c=threading.Condition();s.nxt=(s.seq+1)&0xFFFFFFFF;con[s.me]=s
        for _ in range(4):
            s.seg(2,s.seq,struct.pack('>BBH',2,4,mss),True)
            with s.c:
                if s.c.wait_for(lambda:s.mss or s.rst,2):break
        if not s.mss:raise OSError('keine Verbindung')
    def seg(s,fl,seq,b=b'',opt=False):tx(pk(*s.a,6,struct.pack('>HHIIBBHHH',s.me,s.port,seq,s.ack,(6 if opt else 5)<<4,fl,65535,0,0)+b,16,64))
    def rein(s,p,n):
        sp,dp,seq,ack,off,fl=struct.unpack('>HHIIBB',p[:14]);h=off>>4<<2;d=p[h:]
        with s.c:
            if fl&4:s.rst=True;s.c.notify_all();return
            if fl&2:s.ack=(seq+1)&0xFFFFFFFF;s.mss=struct.unpack('>H',p[22:24])[0];s.una=s.nxt;s.seg(16,s.nxt);s.c.notify_all();return
            if n+40>s.pmtu:s.zu=getattr(s,'zu',0)+1;q=struct.pack('>IHBB',6<<28,n,6,60)+s.a[1]+s.a[0]+p;icmp(FAR,s.a[1],2,struct.pack('>I',s.pmtu)+q[:1200],hop=64);return
            s.una=ack;s.big=max(s.big,n+40)
            if seq==s.ack and (d or fl&1):
                s.buf+=d;s.ack=(s.ack+len(d))&0xFFFFFFFF
                if fl&1:s.fin=True;s.ack=(s.ack+1)&0xFFFFFFFF
            if d or fl&1:s.seg(16,s.nxt)
            s.c.notify_all()
    def send(s,b):
        while b:
            d,b=b[:1200],b[1200:];q=s.nxt;s.nxt=(q+len(d))&0xFFFFFFFF
            for _ in range(8):
                s.seg(24,q,d)
                with s.c:
                    if s.c.wait_for(lambda:s.una==s.nxt or s.rst,1):break
            if s.rst:raise OSError('zurückgesetzt')
    def recv(s,t=20):
        with s.c:
            s.c.wait_for(lambda:s.buf or s.fin or s.rst,t);b,s.buf=s.buf,b'';return b
def web(dst,m='GET',p='/',b=b'',me=UL,h='',**k):   # eine Anfrage über TLS, liefert Status, Kopf und Inhalt
    c=T(me,dst,**k);X6=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT);X6.check_hostname=False;X6.verify_mode=ssl.CERT_NONE;i,o=ssl.MemoryBIO(),ssl.MemoryBIO();s=X6.wrap_bio(i,o);d=b'';st_=0;rq=f'{m} {p} HTTP/1.1\r\nHost: [{I6(dst)}]\r\nConnection: close\r\nX-KernVisor: 1\r\nContent-Length: {len(b)}\r\n{h}\r\n'.encode()+b
    if m=='GET':rq=rq.replace(b'Content-Length: 0\r\n',b'')
    e=time.time()+40
    while time.time()<e:
        try:
            if st_==0:s.do_handshake();s.write(rq);st_=1
            x=s.read(65536)
            if not x:break
            d+=x;continue
        except ssl.SSLWantReadError:pass
        except (ssl.SSLZeroReturnError,ssl.SSLEOFError):break
        if o.pending:c.send(o.read())
        r=c.recv()
        if r:i.write(r)
        elif c.fin or c.rst:break
    web.c=c;k_,_,bd=d.partition(b'\r\n\r\n');return int(k_.split()[1]) if k_ else 0,k_.decode(),bd
def ping(dst,me=UL,n=56,t=3,**k):
    i=ra.randbytes(4);z=len(log);b=i+ra.randbytes(n);icmp(me,dst,128,b,**k);e=time.time()+t
    while time.time()<e:
        if any(x[2]==dst and x[3]==me and x[4]==58 and x[6][0]==129 and x[6][4:]==b for x in log[z:]):return True
        time.sleep(.02)
    return False
def frage(t,me=LL,dst=None,**k):                  # Nachbaranfrage, liefert die Antworten
    z=len(log);icmp(me,dst or a6('ff02::1:ff00:0')[:13]+t[13:],135,bytes(4)+t+(b'' if me==NUL else b'\1\1'+ME),**k);time.sleep(.4);return [x for x in log[z:] if x[4]==58 and x[6][0]==136 and x[6][8:24]==t]
q.send('w');q.wait('MAC-Adresse',5);HM=bytes.fromhex(re.search(r'(?:[0-9a-f]{2}:){5}[0-9a-f]{2}',q.text())[0].replace(':',''));q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b')
threading.Thread(target=rx,daemon=True).start();eui=bytes([HM[0]^2])+HM[1:3]+b'\xff\xfe'+HM[3:];HL=a6('fe80::')[:8]+eui;G=lambda p:a6(p)[:8]+eui
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
P_=lambda u:(lambda r:(r[0],json.loads(r[1]).get('text','')))(req('POST','/api/'+u,b''))
adr=lambda:[I6(x) for x in st()['host']['ip6']];ist=lambda *a:until(lambda:adr()==[I6(x) for x in a],8) or print(adr())
login();time.sleep(1);ck('IPv6 ist zuerst aus',st()['host']['v6']==0 and not log and not ping(HL,LL,t=1) and not frage(HL))
raopt=pre('fd00:1:2:3::')+pre('2001:db8:5:6::',7200,3600)+b'\5\1\0\0'+struct.pack('>I',1400)
ck('IPv6 eingeschaltet',P_('hostnet?fixed=0&vlan=0&v6=1')[0]==200);time.sleep(2);until(lambda:(login() or True) if da() else False,30) if (da:=lambda:req('GET','/',t=4)[0]==200) else 0
ck('Adressen: Heimnetz zuerst, dann öffentlich, dann lokal',ist(G('fd00:1:2:3::'),G('2001:db8:5:6::'),HL));s6=[(x[6][0],x[2]==NUL,x[5]) for x in log if x[4]==58];print('      ',s6[:9])
ck('Reihenfolge beim Einschalten: Gruppe melden, prüfen, melden, Router fragen',s6[:2]==[(143,True,1),(135,True,255)] and (133,False,255) in s6 and s6.count((135,True,255))==3)
ck('Ping über alle drei Adressen',ping(HL,LL) and ping(G('fd00:1:2:3::')) and ping(G('2001:db8:5:6::'),FAR) and ping(HL,LL,n=1300))
ck('Nachbaranfragen: Gruppe, direkt und von noch namenlosen Geräten',[len(frage(HL)),len(frage(HL,dst=HL)),[x[3] for x in frage(HL,me=NUL)]]==[1,1,[ALL]]);n1=frage(G('fd00:1:2:3::'),UL)[0];ck('Antwort nennt die MAC-Adresse',n1[6][24:32]==b'\2\1'+HM and n1[6][4]==0x60 and n1[5]==255 and n1[3]==UL)
ck('fremde Adresse und weitergeleitete Anfrage bleiben ohne Antwort',not frage(HL[:15]+bytes([HL[15]^1])) and not frage(HL,hop=64));ck('Ping an alle, falsche Prüfsumme und fremde MAC bleiben ohne Antwort',not ping(ALL,t=1) and not ping(HL,LL,t=1,mac=ME))
z=len(log);icmp(LL,ALL,130,bytes(4)+NUL+bytes(4),hop=1);time.sleep(.4);icmp(LL,ALL,130,bytes(4)+NUL,hop=1);time.sleep(.4);sn=a6('ff02::1:ff00:0')[:13]+HM[3:];ck('Gruppenabfragen beantwortet (MLD 2 und 1)',[(x[6][0],x[3]) for x in log[z:]]==[(143,a6('ff02::16')),(131,sn)] and log[z][6][12:28]==sn)
seite=open('../src/page.html','rb').read();r=web(HL,me=LL);ck('Seite über die lokale Adresse',r[0]==200 and r[2]==seite);ck(f'Paketgröße folgt dem Router: {web.c.big}, MSS {web.c.mss}',web.c.big==1400 and web.c.mss==1340)
u=G('2001:db8:5:6::');r=web(u,me=FAR,pmtu=1280);ck(f'zu große Pakete unterwegs: {web.c.zu} verworfen, dann höchstens {web.c.big}',r[2]==seite and web.c.big==1280)
c=T(UL,u,80);c.send(f'GET / HTTP/1.1\r\nHost: [{I6(u)}]:80\r\n\r\n'.encode());time.sleep(.5);ck('HTTP verweist auf HTTPS',f'Location: https://[{I6(u)}]/\r\n' in c.recv().decode())
c=T(UL,u,80);c.send(b'GET / HTTP/1.1\r\nHost: [x"<\r\n\r\n');time.sleep(.5);ck('seltsamer Hostname wird nicht übernommen',b'x"' not in c.recv())
r=web(G('fd00:1:2:3::'),'POST','/api/login',b'geheim-123');ke=re.search('kvsitzung=(\\w+)',r[1]);ck('Anmeldung über IPv6',r[0]==200 and ke is not None);r=web(u,p='/api/state',me=FAR,h=f'Cookie: kvsitzung={ke[1]}\r\n');ck('Zustand über IPv6',r[0]==200 and json.loads(r[2])['host']['v6']==1);ck('Protokoll nennt die Adresse','Anmeldung von admin (fd00:1:2:3::99' in req('GET','/api/log')[1].decode())
z=len(log)
try:T(UL,u,22);ck('andere Anschlüsse',False)
except OSError:ck('andere Anschlüsse bleiben stumm',not [x for x in log[z:] if x[4]==6])
# Ankündigungen: Fristen und Fälschungen
alt=adr();ra_(pre('fd00:1:2:3::',0));ra_(pre('fd66::'),hop=64);ra_(pre('fd66::'),src=UL);ra_(pre('fd66::')+b'\3\0');ra_(pre('fd66::')+b'\3\0'+bytes(6));ra_(pre('fd66::')+b'\1\2'+bytes(6));ra_(pre('fd66::',l=48));ra_(pre('fd66::',fl=0x80));ra_(pre('fe80::'));ra_(pre('ff02::'));ra_(pre('fd66::',10,20));time.sleep(2);ck('gefälschte und unpassende Ankündigungen entfernen und erzeugen keine Adresse',sorted(adr())==sorted(alt) or print(adr()))
ra_(pre('fd77::',5));ck('dritter Bereich',until(lambda:I6(G('fd77::')) in adr(),4));ra_(b''.join(pre(f'fd80:{k}::') for k in range(9)));ck('Bereich mit kurzer Frist verschwindet wieder',until(lambda:I6(G('fd77::')) not in adr(),9) and sorted(adr())==sorted(alt));ck('abgelaufene Adresse antwortet nicht mehr',not ping(G('fd77::'),t=1) and not frage(G('fd77::')))
ra_(raopt);ck('erneute Ankündigung stellt die Reihenfolge wieder her',ist(*alt));ra_(pre('fd00:1:2:3::',7200,0));ck('auslaufende Adresse rückt nach hinten',ist(u,G('fd00:1:2:3::'),HL) and ping(G('fd00:1:2:3::')));ra_(raopt)
ck('jedes Paket des Hosts hat stimmige Prüfsummen',not schlecht)
# zufällig veränderte Pakete
R=ra.Random(6);basis=[pk(LL,HL,58,bytes([t,0,0,0])+R.randbytes(28),2) for t in(1,2,128,130,131,133,134,135,136,143)]+[pk(LL,ALL,58,b'\x86\0\0\0'+bytes(12)+pre('fd99::'),2),pk(LL,HL,58,b'\x87\0\0\0'+bytes(4)+HL+b'\1\1'+ME,2),pk(UL,u,6,struct.pack('>HHIIBBHHH',999,443,5,0,0xF0,2,9,0,0)+R.randbytes(40),16),pk(LL,ALL,0,b'\x3a\0\5\2\0\0\1\0\x82\0\0\0'+bytes(24))]
for k in range(6000):
    f=bytearray(R.choice(basis));g=R.random()
    for _ in range(R.randrange(4)):f[R.randrange(14,len(f))]=R.randrange(256)
    if g<.3:f=f[:R.randrange(14,len(f))]
    elif g<.7:                                    # Prüfsumme wieder passend machen, damit der Inhalt wirklich gelesen wird
        n=min(len(f)-54,struct.unpack('>H',f[18:20])[0]);p=bytes(f[54:54+n]);ck_={58:2,6:16}.get(f[20])
        if ck_ and n>ck_+2:f=bytearray(pk(bytes(f[22:38]),bytes(f[38:54]),f[20],p,ck_,f[21],bytes(f[:6])))
    tx(bytes(f));k%50 or time.sleep(.02)
time.sleep(2);until(lambda:web(HL,me=LL)[2]==seite,20);ck('6000 veränderte Pakete überstanden',ping(HL,LL) and web(HL,me=LL)[2]==seite and req('GET','/')[0]==200)
# Doppelte Adresse, Neustart
dup={G('fd00:1:2:3::')};P_('host?op=reboot');time.sleep(5);log.clear();menu(q,1);q.wait('N Neu',60);q.wait(r'10\.0\.2\.15',30);cert();login()
ck('nach dem Neustart: vergebene Adresse wird nicht benutzt',ist(u,HL) and 'benutzt schon ein anderes' in req('GET','/api/log')[1].decode() and not ping(G('fd00:1:2:3::'),t=1));dup=set();q.send('w');ck('Adresse am Bildschirm des Hosts',q.wait(re.escape(str(I6(u))),5))
# VLAN ohne IPv4: nur IPv6, mit Zertifikat
VL=30;raopt=pre('fd00:1:2:3::');q.send('v');time.sleep(.4);q.send([b'\x08']*4);q.send('30\r');ck('im VLAN ganz ohne IPv4 zeigt der Host seine IPv6-Adresse',q.wait(re.escape(f'https://[{I6(G("fd00:1:2:3::"))}]'),15));ck('und die Weboberfläche ist dort erreichbar',web(G('fd00:1:2:3::'))[2]==seite)
art=lambda n:(q.send('i'),q.wait('IPv6 des Hosts',5),q.send([b'\x1b[A'],.3),q.send([b'\x1b[A'],.3),q.send([b'\x1b[A'],.3),q.send([b'\x1b[B']*n,.3),q.send('\r'))
art(0);ck('IPv6 am Host ausgeschaltet',q.wait(r'IPv6 +aus',5) and not ping(HL,LL,t=1));art(1);ck('und wieder eingeschaltet',q.wait(r'IPv6 +fd00',15) and ping(HL,LL))
q.kill();print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
