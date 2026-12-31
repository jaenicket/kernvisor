"""Feste IPv6-Adresse und DHCPv6 des Hosts: ein kleiner DHCPv6-Server am Kabel prüft Ablauf, Fristen, Fehlerfälle und veränderte Antworten.
Aufruf: dhcp6_test.py e1000 | e1000e | igb  a (DHCPv6) | b (feste Adresse und Speicherung)"""
import sys;teil=sys.argv[2]
src6=open('ip6_test.py').read();exec(src6[:src6.index("raopt=pre('fd00")].replace("dev+'-ipv6'","dev+'-dhcp6'+teil"))
P6=lambda s:P_('hostnet?fixed=0&vlan=0&'+s);host=lambda:st()['host'];rufe=lambda n:[x for x in msgs if x[1]==n]
opt=lambda c,b:struct.pack('>HH',c,len(b))+b
def opts(b):
    r=[]
    while b:c,n=struct.unpack('>HH',b[:4]);assert len(b)>=4+n;r.append((c,b[4:4+n]));b=b[4+n:]
    return r
S1,S2=b'\0\3\0\1'+ME,b'\0\2\0\0\x01\x37server-2';CID=b'\0\3\0\1'+HM;IAID=HM[2:];msgs=[];krumm=[]
A1,A2,A3=map(a6,('2001:db8:5:6::a1','2001:db8:5:6::b2','fd00:1:2:3::c3'))
def ia(a=A1,t1=0,t2=0,pr=3000,v=4000,iid=IAID,st_=None,sa=b''):return opt(3,iid+struct.pack('>II',t1,t2)+(b'' if a is None else opt(5,a+struct.pack('>II',pr,v)+sa))+(b'' if st_ is None else opt(13,struct.pack('>H',st_)+b'nein')))
def dhp(ty,xid,o,s=LL,d=None,sp=547,dp=546,**k):b=struct.pack('>HHHH',sp,dp,len(o)+12,0)+bytes([ty])+xid+o;return pk(s,d or HL,17,b,6,**k)
def ant(ty,xid,sid,*o,cid=CID,**k):tx(dhp(ty,xid,opt(1,cid)+opt(2,sid)+b''.join(o),**k))
def server(s,d,p,hop):                            # jede Nachricht streng lesen, dann nach dem aktuellen Plan antworten
    try:
        sp,dp,n,_=struct.unpack('>HHHH',p[:8]);o=opts(p[12:]);do=dict(o);t,xid=p[8],p[9:12]
        if (s,d,sp,dp,n)!=(HL,a6('ff02::1:2'),546,547,len(p)) or do[1]!=CID or len(do[8])!=2 or do[3][:12]!=IAID+bytes(8) or (2 in do)!=(t in(3,5,9)) or (t!=9)!=(do.get(6)==b'\0\x17\0\x52') or len(o)!=len(do):krumm.append(p)
        if t!=1 and [c for c,_ in opts(do[3][12:])]!=[5]:krumm.append(p)
        msgs.append((time.time(),t,do,xid));plan(t,xid,do)
    except Exception as e:krumm.append((repr(e),p))
haken=server;leer=lambda t,x,o:None;plan=leer
def einfach(sid=S1,**k):                          # Server, der alles bestätigt
    def f(t,x,o):
        if t==1:ant(2,x,sid,ia(**k))
        elif t in(3,5,6):ant(7,x,sid,ia(**k))
        elif t==9:ant(7,x,sid,opt(13,b'\0\0'))
    return f
M=lambda b,**k:icmp(LL,ALL,134,struct.pack('>BBHII',64,0x80,1800,0,0)+b,**k)
def neu(mode='v6=1',anders='v6=0'):               # Einstellung wechseln und bestätigen
    for m in(anders,mode):
        r=P6(m);ck(f'Einstellung {m}',False) if r[0]!=200 and 'bereits' not in r[1] else 0;time.sleep(1.6);until(lambda:(login() or True) if req('GET','/',t=4)[0]==200 else False,30)
SL=G('2001:db8:5:6::')
SL=G('2001:db8:5:6::');seite=open('../src/page.html','rb').read()
if teil=='a':
    # Router ohne und mit Hinweis auf DHCPv6
    raopt=pre('2001:db8:5:6::');plan=einfach();neu();ck('ohne Hinweis des Routers keine DHCPv6-Anfrage',ist(SL,HL) and time.sleep(2) is None and not msgs);raopt=None
    def zwei(t,x,o):
        if t==1:ant(2,x,S1,ia(A1),opt(7,b'\5'));ant(2,x,S2,ia(A2),opt(7,b'\x09'));ant(2,x,S1+b'x',ia(None,st_=2),opt(7,b'\xc8'))
        elif t==3:ant(7,x,o[2],ia({S1:A1,S2:A2}[o[2]]))
    plan=zwei;M(b'');ck('mit Hinweis: Adresse vom Server mit dem höheren Vorrang, sie steht vorn',ist(A2,SL,HL));ck('Ablauf Anfrage und Anforderung beim gewählten Server',[x[1] for x in msgs]==[1,3] and msgs[1][2][2]==S2 and msgs[0][3]!=msgs[1][3] and not krumm) or print(msgs,krumm)
    ck('Adresse geprüft und in eigener Gruppe gemeldet',[x for x in log if x[4]==58 and x[6][0]==135 and x[6][8:24]==A2 and x[2]==NUL]!=[] and any(x[6][0]==143 and a6('ff02::1:ff00:b2') in x[6] for x in log if x[4]==58));ck('Ping und Nachbaranfrage über die neue Adresse',ping(A2) and len(frage(A2,UL))==1 and ping(SL));M(b'');time.sleep(2);ck('weitere Hinweise lösen keine neue Vergabe aus',len(msgs)==2)
    ck('Weboberfläche über die Adresse von DHCPv6',web(A2)[2]==seite)
    z=len(log);icmp(LL,ALL,130,bytes(4)+NUL+bytes(4),hop=1);time.sleep(.4);icmp(LL,ALL,130,bytes(4)+NUL,hop=1);time.sleep(.5);v2=[x for x in log[z:] if x[4]==58 and x[6][0]==143];v1=[x for x in log[z:] if x[4]==58 and x[6][0]==131];g=lambda a:a6('ff02::1:ff00:0')[:13]+a[13:]
    ck('Gruppenabfrage nennt beide Gruppen',len(v2)==1 and v2[0][6][6:8]==b'\0\2' and {v2[0][6][12:28],v2[0][6][32:48]}=={g(HL),g(A2)} and {x[3] for x in v1}=={g(HL),g(A2)})
    # Fristen, nur DHCPv6
    msgs.clear();plan=einfach(t1=4,t2=9,pr=15,v=16);neu('v6=3');ck('immer DHCPv6: Adresse ohne Router, kein eigener Bereich',ist(A1,HL));ra_(pre('2001:db8:5:6::'));plan=leer;t0=rufe(3)[-1][0]
    ck('Verlängerung nach T1 beim eigenen Server',until(lambda:rufe(5),8) and 3.5<rufe(5)[0][0]-t0<5.5 and rufe(5)[0][2][2]==S1 and opts(rufe(5)[0][2][3][12:])[0][1][:16]==A1);ck('ohne Antwort ab T2 Anfrage an alle Server',until(lambda:rufe(6),8) and 8.5<rufe(6)[0][0]-t0<10.5 and I6(A1) in adr() and I6(SL) not in adr())
    ck('ohne Antwort verfällt die Adresse und die Suche beginnt neu',until(lambda:rufe(1)[-1][0]>t0+14,14) and 14<rufe(1)[-1][0]-t0<19 and adr()==[I6(HL)]);ck('Hinweis, solange die Adresse fehlt','wartet' in host()['note6'])
    msgs.clear();plan=einfach(t1=3,t2=5,pr=600,v=600);ck('neue Adresse nach der Pause',ist(A1,HL) or until(lambda:adr()==[I6(A1),I6(HL)],30))
    def rebind(t,x,o):
        if t==6:ant(7,x,S2,ia(A1,t1=3,t2=5,pr=600,v=600))
    plan=rebind;ck('ein anderer Server verlängert, danach gehört ihm die Vergabe',until(lambda:rufe(5) and rufe(5)[-1][2][2]==S2,16));plan=lambda t,x,o:ant(7,x,S2,ia(None,st_=3)) if t in(5,6) else ant(7,x,S2,ia(A3,t1=4,t2=6)) if t==3 else None;msgs.clear()
    ck('Server kennt die Vergabe nicht mehr: neue Anforderung mit anderer Adresse',until(lambda:adr()==[I6(A3),I6(HL)],25) and rufe(3)!=[] and not ping(A1,t=1));plan=lambda t,x,o:ant(7,x,S2,ia(A3,pr=0,v=0)) if t in(5,6) else None;ck('Server entzieht die Adresse',until(lambda:adr()==[I6(HL)],15))
    # vergebene Adresse
    msgs.clear();dup={A1};plan=einfach();neu('v6=3');ck('schon benutzte Adresse wird dem Server gemeldet',until(lambda:rufe(9),12) and opts(rufe(9)[0][2][3][12:])[0][1][:16]==A1 and rufe(9)[0][2][2]==S1 and adr()==[I6(HL)]);plan=einfach(a=A2);t0=time.time();ck('danach mit Abstand neue Suche',until(lambda:I6(A2) in adr(),25) and rufe(1)[-1][0]-t0>8);dup=set()
    # Fälschungen: keine davon darf eine Adresse bringen, danach kommt die richtige
    def falsch(t,x,o):
        if t!=1:return
        y=bytes([x[0]^1])+x[1:];C=lambda *q:opt(1,CID)+opt(2,S1)+b''.join(q)
        for f in(dhp(2,y,C(ia())),dhp(7,x,C(ia())),dhp(2,x,opt(1,CID)+ia()),dhp(2,x,opt(2,S1)+ia()),dhp(2,x,opt(1,CID[:-1])+opt(2,S1)+ia()),dhp(2,x,opt(1,CID)+opt(2,b'xx')+ia()),dhp(2,x,opt(1,CID)+opt(2,b'x'*131)+ia()),
            dhp(2,x,C(ia(iid=b'abcd'))),dhp(2,x,C(ia(t1=9,t2=5))),dhp(2,x,C(ia(pr=9,v=5))),dhp(2,x,C(ia(v=0,pr=0))),dhp(2,x,C(ia(st_=2))),dhp(2,x,C(ia(sa=opt(13,b'\0\1')))),dhp(2,x,C(opt(13,b'\0\1'),ia())),dhp(2,x,C(ia())+b'\0\1\0'),dhp(2,x,C(ia())+b'\0\1\xff\xff'),dhp(2,x,C(ia(sa=b'\0\1\0\x09')))
            ,*[dhp(2,x,C(ia(a6(a)))) for a in('::','::1','::ffff:1.2.3.4','fe80::1','fec0::1','ff02::1','ff0e::5')],dhp(2,x,C(ia()),s=UL),dhp(2,x,C(ia()),d=ALL),dhp(2,x,C(ia()),dp=547),dhp(2,x,C(ia()),mac=ME)):tx(f)
        f=bytearray(dhp(2,x,C(ia())));f[60:62]=b'\0\0';tx(bytes(f));f=bytearray(dhp(2,x,C(ia())));f[70]^=1;tx(bytes(f))
    msgs.clear();plan=falsch;neu('v6=3');ck('Fälschungen ohne Wirkung',until(lambda:len(rufe(1))>2,15) and not rufe(3) and adr()==[I6(HL)]);d=[b[0]-a[0] for a,b in zip(rufe(1),rufe(1)[1:])];ck(f'Abstand der Anfragen wächst: {[round(x,1) for x in d]}',1<=d[0]<1.4 and d[1]>1.7*d[0])
    plan=lambda t,x,o:ant(2,x,S1,ia(),opt(7,b'\xff')) if t==1 else None;ck('höchster Vorrang: sofortige Anforderung',until(lambda:rufe(3),15) and rufe(3)[0][0]-rufe(1)[-1][0]<.5);def3=lambda t,x,o:(ant(7,x,S2,ia()),ant(7,x,S1,ia(),cid=CID+b'x')) if t==3 else None
    plan=def3;time.sleep(3);ck('Antworten eines fremden Servers zählen nicht',adr()==[I6(HL)]);plan=einfach();ck('richtige Antwort zählt',until(lambda:adr()==[I6(A1),I6(HL)],15))
    # zufällig veränderte Antworten auf echte Anfragen
    R=ra.Random(22);zahl=0
    def wild(t,x,o):
        global zahl
        ty=2 if t==1 else 7;sid=o.get(2,S1);g=opt(1,CID)+opt(2,sid)+ia(A1,t1=R.choice((0,1,2)),t2=R.choice((0,2,3)),pr=6,v=R.choice((0,7,8)),st_=R.choice((None,None,0,3)))+opt(7,b'\1')+opt(82,struct.pack('>I',60))
        for k in range(250):
            b=bytearray(g)
            for _ in range(R.randrange(1,4)):b[R.randrange(18,len(b))]=R.choice((0,1,3,5,13,24,255,R.randrange(256)))
            if R.random()<.25:b=b[:R.randrange(len(b))]
            tx(dhp(ty,x,bytes(b)));zahl+=1;k%50 or time.sleep(.01)
    plan=wild;neu('v6=3');e=time.time()+45
    while time.time()<e:time.sleep(5);ra.random()<.4 and dup.symmetric_difference_update({A1})
    dup=set();plan=einfach();ck(f'{zahl} veränderte Antworten überstanden',zahl>3000 and until(lambda:(req('GET','/')[0]==200 and ping(HL,LL)),20));msgs.clear();krumm_=[k for k in krumm];neu('v6=3');ck('danach wieder normale Vergabe',until(lambda:adr()==[I6(A1),I6(HL)],15));ck('alle Nachrichten des Hosts sind wohlgeformt',not krumm_ and not schlecht) or print(krumm_[:3])
    q.kill();print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
# feste Adresse
F='fd00:1:2:3::50';FB=a6(F)
for a in('','fd00::5/','fd00::5/0','fd00::5/129','fd00::5/64x','1:2:3:4:5:6:7','1:2:3:4:5:6:7:8:9','1::2::3',':1::','fd00::12345','fd00::5:','fd00:::5','g::1','192.168.1.5','fd00:1:2:3:4:5:6:7:8/64','fe80::1','ff02::1','::1','::','fec0::1','fd00::/64','fd00:1:2:3::/64','fd00:0:0:0:1::/80','::ffff:102:304'):
    r=P6('v6=2&ip6='+a);
    if r[0]==200:ck(f'„{a}“ wird abgelehnt',False)
ck('ungeeignete feste Adressen werden abgelehnt',host()['v6']==0);ck('unbekannte Vergabe abgelehnt',P6('v6=4')[0]!=200)
msgs.clear();raopt=pre('2001:db8:5:6::');neu('v6=2&ip6=FD00:1:2:3:0:0::50/64','v6=1');h=host();ck('feste Adresse: nur sie und die lokale',ist(F,HL) and h['v6']==2 and h['ip6f']==F+'/64' and h['note6']=='');M(raopt);time.sleep(2);ck('Ankündigungen und Hinweise des Routers ändern daran nichts',ist(F,HL) and not msgs)
ck('Ping, Nachbaranfrage und Weboberfläche über die feste Adresse',ping(FB) and len(frage(FB,UL))==1 and web(FB)[2]==seite);ck('dieselben Einstellungen noch einmal','bereits' in P6('v6=2&ip6=fd00:1:2:3::50')[1]);
# Probe ohne Bestätigung ist in hostnet_test.py geprüft, hier: gespeichert wird erst nach der Anmeldung
P_('host?op=reboot');time.sleep(5);log.clear();menu(q,1);q.wait('N Neu',60);q.wait(r'10\.0\.2\.15',30);cert();login();ck('nach dem Neustart gilt die feste Adresse weiter',ist(F,HL) and ping(FB))
neu('v6=0','v6=1');ck('ausgeschaltet, die Adresse bleibt als Vorschlag',adr()==[] and host()['ip6f']==F+'/64' and not ping(FB,t=1))
q.send('w');q.wait('IPv6 +aus',5);dup={FB};run=lambda n:(q.send('i'),q.wait('IPv6 des Hosts',5),q.send([b'\x1b[A']*3,.3),q.send([b'\x1b[B']*n,.3),q.send('\r'),time.sleep(.5));run(2);ck('Eingabe am Host schlägt sie vor',q.wait(re.escape(F+'/64'),5));q.send('\r');time.sleep(.3);q.send('\r')
ck('vergebene feste Adresse: Hinweis am Host und im Browser',q.wait('benutzt schon ein anderes',8) and (login() or 'benutzt schon' in host()['note6']) and ist(HL) and not ping(FB,t=1));dup=set()
run(2);q.wait('fd00::50/64',5);q.send([b'\x08']*43,.03);q.send('fe80::7\r');time.sleep(.3);q.send('\r');ck('ungeeignete Eingabe am Host',q.wait('eignet sich nicht',5));q.send('\r');time.sleep(.5);run(2);time.sleep(.5);q.send([b'\x08']*43,.03);q.send('fd00:1:2:3:aaaa:bbbb:cccc:dddd/112\r');time.sleep(.3);q.send('\r');L='fd00:1:2:3:aaaa:bbbb:cccc:dddd';ck('andere feste Adresse am Host eingetragen',q.wait(r'IPv6 +'+L,8) and ping(a6(L)))
msgs.clear();plan=einfach();run(3);ck('am Host auf DHCPv6 umgestellt',q.wait(r'IPv6 +'+str(I6(A1)),8) and rufe(3)!=[]);run(2);q.send('\r');time.sleep(.3);q.send('\r');q.wait(r'IPv6 +'+L,8);q.send('\x1b');time.sleep(1);q.kill()
# Datenträger: Kopien, Reste einer früheren Installation, beschädigte Angaben
import zlib,shutil;B0=(135168+16)*512
img=re.search(r'file=([^,]+)',' '.join(D))[1]
def start(n,soll):
    global q;q=Q(v+'-r2',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait('N Neu',50);q.wait(r'10\.0\.2\.15',30);q.send('w');ck(n,q.wait(soll,15));q.kill()
def rw(j,f):
    with open(img,'r+b') as h:
        h.seek(B0+j*4096);b=bytearray(h.read(4096));f(b);h.seek(B0+j*4096);h.write(b)
raopt=None
rd=[None,None]
for j in(0,1):rw(j,lambda b,j=j:rd.__setitem__(j,bytes(b)))
nr=[struct.unpack('<I',b[12:16])[0] for b in rd];ck(f'zwei gültige Kopien, Nummern {nr}',all(b[:8]==b'KVEXTRA1' and zlib.crc32(b[:8]+bytes(4)+b[12:])==struct.unpack('<I',b[8:12])[0] for b in rd) and nr[0]==nr[1])
rw(0,lambda b:b.__setitem__(40,b[40]^1));start('eine beschädigte Kopie: die andere gilt',r'IPv6 +'+L)
def fremd(b):
    b[16]^=1;b[8:12]=bytes(4);b[8:12]=struct.pack('<I',zlib.crc32(bytes(b)))
rw(0,lambda b:b.__setitem__(slice(None),rd[1]));rw(0,fremd);rw(1,fremd);start('Reste einer früheren Installation zählen nicht',r'IPv6 +fe80')
print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
