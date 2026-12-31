"""Eigene Verbindungen des Hosts über IPv6: Router, Nachbarn, Namensauflösung und Zeitabgleich mit Gegenstellen am Netzwerkkabel, dazu Fälschungen.
Aufruf: ip6_out_test.py e1000 | e1000e | igb"""
import sys;s6=open('dhcp6_test.py').read();sys.argv=[sys.argv[0],sys.argv[1],'x'];exec(s6[:s6.index("SL=G('2001:db8:5:6::');seite")].replace("+teil","+'-aus'"))
R2,ME2=a6('fe80::77'),bytes.fromhex('020000000077');U2=a6('2001:db8:5:6::a9');GU=G('2001:db8:5:6::');GF=G('fd00:1:2:3::');W=[];mode='';ZIEL=FAR;nur4=False;nach=None
def ts(t):return struct.pack('>II',int(t)+2208988800&0xFFFFFFFF,int(t%1*2**32))
def dg(src,sp,d,dp,b,gut=True,**k):
    f=bytearray(pk(src,d,17,struct.pack('>HHHH',sp,dp,len(b)+8,0)+b,6,**k))
    if not gut:f[61]^=0x55
    tx(bytes(f))
def ntp(q_,t=None):n=(t or time.time());return bytearray(b'\x24\x02\x06\xec'+bytes(8)+b'TEST'+ts(n-9)+q_[40:48]+ts(n)+ts(n))
def dnsa(b,typ,rr):n=b[12:];return b[:2]+b'\x81\x80\0\1\0\2\0\0\0\0'+n+b'\xc0\x0c\0\5\0\1\0\0\0\x3c\0\7\4echt\xc0\x0c'+b'\4echt\xc0\x0c'+struct.pack('>HHIH',typ,1,60,len(rr))+rr
def aus(s,d,p,hop):
    sp,dp,l,_=struct.unpack('>HHHH',p[:8]);b=p[8:]
    if dp==547:return server(s,d,p,hop)
    f=log[-1][7];W.append((dp,s,d,f[:6],b,sp,time.time()))
    if dp==53:
        ty=struct.unpack('>H',b[-4:-2])[0]
        if mode=='dnsstumm':return
        if mode=='nx':return dg(d,53,s,sp,b[:2]+b'\x81\x83'+b[4:])
        if mode=='dnsid':dg(d,53,s,sp,dnsa(bytes([b[0]^1])+b[1:],ty,FAR));return dg(FAR,53,s,sp,dnsa(b,ty,FAR))
        if ty==1 and not nur4:return dg(d,53,s,sp,b[:2]+b'\x81\x80\0\1\0\0\0\0\0\0'+b[12:])
        dg(d,53,s,sp,dnsa(b,ty,ZIEL if ty==28 else ZIEL[:4]))
    if dp==123:
        if mode=='tot':return
        a=ntp(b);k={};src=d;sp_=123
        if mode=='nonce':a[24]^=1
        if mode=='quelle':src=UL
        if mode=='port':sp_=124
        if mode=='alt':a[32:48]=ts(1e9)*2
        if mode=='kurz':a=a[:40]
        dg(src,sp_,s,sp,bytes(a),mode!='summe')
haken=aus;prot=lambda:req('GET','/api/log')[1].decode();setz=lambda srv='zeit.test':(W.clear(),P_(f'time?off=720&dst=0&on=1&srv={srv}'))[1][0]==200
w=lambda dp:[x for x in W if x[0]==dp];ok=lambda t=15:until(lambda:w(123) and time.time()-w(123)[-1][6]>.3 and 0<=st()['time']['age']<=time.time()-w(123)[-1][6]+1,t)
rds=lambda *a,v=1800:b'\x19'+bytes([1+2*len(a)])+b'\0\0'+struct.pack('>I',v)+b''.join(a)
def ankuendigen(opts,src=LL,life=1800,fl=0,**k):icmp(src,ALL,134,struct.pack('>BBHII',64,fl,life,0,0)+opts,**k)
def fest6(m,v4='&ip=10.0.2.15&mask=255.255.255.0'):       # IPv4 ohne Router: von dort hilft niemand
    for x in('v6=0','v6='+m):r=P_('hostnet?vlan=0&fixed=1'+v4+'&'+x);time.sleep(1.6);until(lambda:(login() or True) if req('GET','/',t=4)[0]==200 else False,30)
    until(lambda:I6(HL) in adr(),9);return r
NB[U2]=ME;PR=pre('fd00:1:2:3::')+pre('2001:db8:5:6::');raopt=None
fest6('1');ankuendigen(PR+rds(UL));ck('Adressen',ist(GF,GU,HL));log.clear()
ck('Name über IPv6 aufgelöst und Uhr gestellt',setz() and ok()) or print(prot()[-400:],W)
d,n=w(53),w(123);ck('gefragt wird beim angekündigten DNS-Server, zuerst nach IPv4, dann nach IPv6',[struct.unpack('>H',x[4][-4:-2])[0] for x in d]==[1,28] and all(x[2]==UL and x[1]==GF and x[3]==ME for x in d) and d[0][4][12:]==b'\4zeit\4test\0\0\1\0\1')
ck('der Zeitserver über den Router, mit öffentlicher Adresse',len(n)==1 and n[0][1]==GU and n[0][2]==FAR and n[0][3]==ME and len(n[0][4])==48);ns=[(x[2],x[6][8:24]) for x in log if x[4]==58 and x[6][0]==135 and x[2]!=NUL];ck('Nachbaranfragen nach DNS-Server und Router',(GF,UL) in ns and any(t==LL for _,t in ns) and not any(t==FAR for _,t in ns))
ck('Zeitserver als IPv6-Adresse: im Netz, lokal und fern',all(setz(str(I6(x))) and ok(8) and w(123)[0][1:3]==(s,x) for x,s in((UL,GF),(LL,HL),(FAR,GU),(U2,GU))));ck('unbrauchbare Zeitserver',not any(setz(x) for x in('::','::1','ff02::1','fd00:::1','::ffff:1.2.3.4','fd00::1/64','1:2')))
for m,t in(('nx','nicht auflösen'),('dnsid','nicht auflösen'),('dnsstumm','nicht auflösen'),('tot','Zeitserver antwortet nicht'),('alt','unbrauchbare Zeit'),('nonce',''),('quelle',''),('port',''),('kurz',''),('summe','')):
    mode=m;P_('time?off=720&dst=0&on=0&srv=x');z=len(prot());t0=time.time();setz();ck('ohne Wirkung: '+m,(until(lambda:t in prot()[z:],40) if t else time.sleep(4) is None) and (st()['time']['age']<0 or st()['time']['age']>=int(time.time()-t0)) and not(m in('nx','dnsid','dnsstumm') and w(123)))
mode=''
# Router: Vorrang, Ausfall, Ende, Fälschungen
ankuendigen(b'',src=R2,fl=8);NB[R2]=ME2;ck('Router mit höherem Vorrang',setz(str(I6(FAR))) and ok(8) and w(123)[0][3]==ME2);del NB[R2];time.sleep(21);ck('fällt er aus, übernimmt der andere',setz() and ok(30) and w(123)[0][3]==ME)
NB[R2]=ME2;ankuendigen(b'',src=R2,life=0);ankuendigen(b'',life=0);z=len(prot());setz(str(I6(FAR)));ck('ohne Router kein Weg nach außen',until(lambda:'kein Router eingetragen' in prot()[z:],22) and not W);ck('im eigenen Netz geht es weiter',setz(str(I6(U2))) and ok(8))
for k in(dict(hop=64),dict(src=GF),dict(src=UL)):ankuendigen(rds(FAR),**{'src':LL,**k})
ankuendigen(rds(FAR)+b'\x19\0');setz(str(I6(FAR)));time.sleep(2);ck('gefälschte Ankündigungen machen niemanden zum Router',not W)
del NB[LL];time.sleep(21);ankuendigen(b'');z=len(log);setz(str(I6(FAR)));time.sleep(.5);NA=lambda t=LL,fl=b'\x60',mac=ME2,l=1,s=LL,d=GU,**k:icmp(s,d,136,fl+b'\0\0\0'+t+bytes([2,l])+mac,**k)
NA(hop=64);NA(mac=b'\1'+ME2[1:]);NA(l=0);NA(l=9);NA(t=U2);NA(d=ALL);time.sleep(1);ck('gefälschte Nachbarantworten zählen nicht',not W);NA(mac=ME);ck('die richtige zählt',ok(6) and w(123)[0][3]==ME);NA(mac=ME2);setz(str(I6(FAR)));ck('ungefragte Antwort ändert nichts',ok(6) and w(123)[0][3]==ME);NB[LL]=ME
z=len(prot());setz('2001:db8:5:6::dead');ck('niemand unter dieser Adresse',until(lambda:'antwortet nicht' in prot()[z:],12) and not W)
ankuendigen(rds(FAR,v=2)+rds(UL,v=0));time.sleep(3);z=len(prot());setz();ck('abgelaufene DNS-Server',until(lambda:'kein DNS-Server' in prot()[z:],22) and not W)
# feste Adresse mit eingetragenem Router
ck('unbrauchbare Router',all(P_('hostnet?vlan=0&fixed=0&v6=2&ip6=2001:db8:5:6::50/64&gw6='+x)[0]!=200 for x in('::1','ff02::1','fd00','1.2.3.4','2001:db8:5:6::50')));ck('feste Adresse mit Router',fest6('2&ip6=2001:db8:5:6::50/64&gw6=fe80::77')[0]==200 and st()['host']['gw6']=='fe80::77');F=a6('2001:db8:5:6::50')
ck('Name und Zeit über den eingetragenen Router',ist(F,HL) and setz() and ok() and w(53)[0][1:4]==(HL,R2,ME2) and w(123)[0][1:4]==(F,FAR,ME2));P_('host?op=reboot');time.sleep(5);W.clear();menu(q,1);q.wait('N Neu',60);q.wait(r'10\.0\.2\.15',30);cert();login();ck('nach dem Neustart gleich wieder',st()['host']['gw6']=='fe80::77' and ok(25) and w(123)[-1][1:4]==(F,FAR,ME2))
# DNS-Server von DHCPv6, ganz ohne Router
D4=a6('2001:db8:5:6::d5');NB[D4]=ME
def plan(t,x,o):
    if t==1:ant(2,x,S1,ia(GU[:8]+b'\0'*7+b'\xa1'))
    elif t in(3,5,6):ant(7,x,S1,ia(GU[:8]+b'\0'*7+b'\xa1'),opt(23,D4+UL))
fest6('3');ZIEL=U2;ck('DNS-Server von DHCPv6 ohne Router',until(lambda:len(adr())==2,10) and setz() and ok() and w(53)[0][2]==D4 and w(123)[0][2]==U2) or print(W[:2],prot()[-300:]);ZIEL=FAR
# veränderte Pakete: Ankündigungen, Nachbarn, Namen und Zeit
fest6('1');ankuendigen(PR+rds(UL));ist(GF,GU,HL);R=ra.Random(23);dnsfrage=None
def wild(s,d,p,hop):
    global dnsfrage
    aus(s,d,p,hop)
    sp,dp=struct.unpack('>HH',p[:4]);b=p[8:]
    if dp not in(53,123):return
    for _ in range(400):
        a=bytearray(dnsa(b,struct.unpack('>H',b[-4:-2])[0],FAR) if dp==53 else ntp(b))
        for _ in range(R.randrange(1,5)):a[R.randrange(2,len(a))]=R.choice((0,1,63,192,255,R.randrange(256)))
        if R.random()<.3:a=a[:R.randrange(1,len(a))]
        dg(d,dp,s,sp,bytes(a))
haken=wild;mode='tot';e=time.time()+40;n=0
while time.time()<e:
    if n%1500==0:setz(R.choice(('zeit.test','zeit.test',str(I6(FAR)))))
    b=bytearray(R.choice((struct.pack('>BBHII',64,R.randrange(256),R.choice((0,1,1800)),0,0)+PR+rds(UL,FAR)+rds(FAR,v=1),b'\x60\0\0\0'+R.choice((UL,LL,FAR))+b'\2\1'+ME)));ty=136 if len(b)==28 else 134
    for _ in range(R.randrange(4)):b[R.randrange(len(b))]=R.choice((0,1,3,25,255,R.randrange(256)))
    if R.random()<.2:b=b[:R.randrange(len(b))]
    icmp(LL,R.choice((ALL,HL)),ty,bytes(b));n+=1;n%50 or time.sleep(.05)
haken=aus;mode='';ck(f'{n} veränderte Ankündigungen und Nachbarn, dazu Antworten: Host läuft',until(lambda:req('GET','/')[0]==200 and ping(HL,LL),20))
fest6('1');ankuendigen(PR+rds(UL));ck('danach wieder normaler Abgleich',ist(GF,GU,HL) and setz() and ok());ck('jedes Paket des Hosts hat stimmige Prüfsummen',not schlecht and not krumm) or print(krumm[:2])
q.kill();print(f'[{dev}] Fehler: {bad}');sys.exit(bad>0)
