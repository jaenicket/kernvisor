"""Uhr des Hosts: Abgleich mit einem Zeitserver, Zeitzone, Sommerzeit und gefälschte Antworten. Router, DNS- und Zeitserver spielt der Test am Netzwerkkabel.
Aufruf: clock_test.py"""
import sys,ssl;ssl.VERIFY_X509_PARTIAL_CHAIN=ssl.VerifyFlags(0x280000);IP=open('ip6_test.py').read()
a=IP.index("import sys;dev");z=IP.index("a6=lambda");sys.argv=['clock_test.py','e1000'];exec(IP[a:z].replace("'-ipv6'","'-uhr'").replace("'ip6_test.py'","'clock_test.py'"))
import datetime as D;ME=bytes.fromhex('020000000099');GW=bytes([10,0,2,99]);HO=bytes([10,0,2,15]);FAR=bytes([10,9,9,9]);UT=lambda *a:D.datetime(*a,tzinfo=D.timezone.utc).timestamp()
def cs(b):
    b+=b'\0'*(len(b)%2);s=sum(struct.unpack(f'>{len(b)//2}H',b))
    while s>>16:s=(s>>16)+(s&0xFFFF)
    return ~s&0xFFFF
def udp(src,sp,dp,b,good=True):
    u=struct.pack('>HHHH',sp,dp,8+len(b),0)+b;c=cs(src+HO+struct.pack('>HH',17,len(u))+u) or 0xFFFF;u=u[:6]+struct.pack('>H',c if good else c^0x55)+u[8:]
    i=struct.pack('>BBHHHBBH',0x45,0,20+len(u),7,0,64,17,0)+src+HO;i=i[:10]+struct.pack('>H',cs(i))+i[12:];f=HM+ME+b'\x08\0'+i+u;wire.sendto(f+bytes(max(0,60-len(f))),('127.0.0.1',A))
def ts(t):return struct.pack('>II',int(t)+2208988800&0xFFFFFFFF,int(t%1*2**32))
mode='';zeit=[UT(2027,7,1,10,0),time.time()];log=[];asks=[]
now=lambda:zeit[0]+time.time()-zeit[1]
def stell(t):zeit[:]=[t,time.time()]
def answer(q_,**k):
    n=now();b=bytearray(b'\x24\x02\x06\xec'+bytes(8)+b'TEST'+ts(n-9)+q_[40:48]+ts(n)+ts(n));src=FAR;sp=123;good=True
    if mode=='nonce':b[24]^=1
    if mode=='quelle':src=GW
    if mode=='port':sp=124
    if mode=='art':b[0]=0x23
    if mode=='stratum':b[1]=0
    if mode=='alarm':b[0]=0xE4
    if mode=='alt':b[32:48]=ts(UT(2001,1,1))*2
    if mode=='kurz':b=b[:40]
    if mode=='summe':good=False
    return src,sp,bytes(b),good
def rx():
    while True:
        f=wire.recv(4096)
        if f[6:12]!=HM:continue
        if f[12:14]==b'\x08\x06' and f[20:22]==b'\0\1' and f[38:42]==GW and mode!='stumm':log.append('arp');wire.sendto(HM+ME+b'\x08\x06'+f[14:20]+b'\0\2'+ME+GW+HM+HO+bytes(18),('127.0.0.1',A))
        if f[12:14]!=b'\x08\0' or f[23]!=17 or f[:6]!=ME:continue
        sp,dp,l=struct.unpack('>HHH',f[34:40]);b=f[42:34+l];dst=f[30:34]
        if cs(f[26:34]+struct.pack('>HH',17,l)+f[34:34+l]):log.append('SUMME')
        if dp==53:
            log.append('dns');asks.append(b);n=b[12:]
            if mode=='name':udp(GW,53,sp,b[:2]+b'\x81\x83'+b[4:]);continue
            if mode=='dnsid':udp(GW,53,sp,bytes([b[0]^1])+b[1:2]+b'\x81\x80\0\1\0\1\0\0\0\0'+n+b'\xc0\x0c\0\1\0\1\0\0\0\x3c\0\4'+FAR);continue
            udp(GW,53,sp,b[:2]+b'\x81\x80\0\1\0\2\0\0\0\0'+n+b'\xc0\x0c\0\5\0\1\0\0\0\x3c\0\7\4echt\xc0\x0c'+b'\4echt\xc0\x0c\0\1\0\1\0\0\0\x3c\0\4'+FAR)
        if dp==123:
            log.append('ntp');fz.append((sp,b))
            if mode=='tot':continue
            s,p,a,g=answer(b);udp(s,p,sp,a,g)
fz=[]
q.send('w');q.wait('MAC-Adresse',5);HM=bytes.fromhex(re.search(r'(?:[0-9a-f]{2}:){5}[0-9a-f]{2}',q.text())[0].replace(':',''));q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5)
threading.Thread(target=rx,daemon=True).start()
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
P_=lambda u:(lambda r:(r[0],json.loads(r[1]).get('text','')))(req('POST','/api/'+u,b''));prot=lambda:req('GET','/api/log')[1].decode()
setz=lambda off=60,dst=1,on=1,srv='zeit.test':P_(f'time?off={off+720}&dst={dst}&on={on}&srv={srv}')
login();ck('Auslieferung: ohne Abgleich, Weltzeit',st()['time']=={'off':0,'dst':0,'on':0,'age':-1,'srv':''} and abs(st()['clock']-time.time())<3 and not log)
P_('hostnet?fixed=1&vlan=0&ip=10.0.2.15&mask=255.255.255.0&gw=10.0.2.99');time.sleep(3);until(lambda:not login(),20)
ck('unbrauchbare Angaben',all(setz(**k)[0]==409 for k in({'off':-721},{'off':841},{'dst':3},{'srv':''},{'srv':'a..b'},{'srv':'zeit.'},{'srv':'a_b'},{'srv':'x'*50})) and st()['time']['on']==0)
z0=st()['clock']
for m,t in(('name','nicht auflösen'),('dnsid','nicht auflösen'),('stratum','nicht abgeglichen'),('alarm','nicht abgeglichen'),('alt','unbrauchbare Zeit'),('nonce',''),('quelle',''),('port',''),('art',''),('kurz',''),('summe','')):
    mode=m;log.clear();setz(60 if m!='alt' else 60);time.sleep(5 if t else 4);s=st()
    if m=='dnsid':time.sleep(8)
    ck('gefälschte oder kaputte Antwort bleibt ohne Wirkung: '+m,s['time']['age']==-1 and abs(s['clock']-z0-3600)<150 and (t in prot()) and ('ntp' in log or m in('name','dnsid'))) or print(log,s['time'],s['clock']-z0,prot()[-300:])
mode='stumm';setz(on=0);time.sleep(21);log.clear();setz();ck('stummer Router: Hinweis im Protokoll',until(lambda:'Der Router antwortet nicht' in prot(),20) and not log)
mode='tot';setz();ck('stummer Zeitserver: Hinweis im Protokoll',until(lambda:'Der Zeitserver antwortet nicht' in prot(),20))
mode='';stell(UT(2027,7,1,10,0));setz();ck('abgeglichen über Name, Router und Zeitserver',until(lambda:st()['time']['age']>=0,15));c=st()['clock'];ck('Zeit stimmt, mit Sommerzeit',abs(c-now()-7200)<=1.5);print('      ',c-now()-7200)
ck('Anfrage ist sauber','SUMME' not in log and asks[-1][12:]==b'\4zeit\4test\0\0\1\0\1' and fz[-1][1][0]==0x23 and len(fz[-1][1])==48 and len({x[1][40:] for x in fz})==len(fz))
q.wait('zeit.test abgeglichen',5);ck('Anzeige am Host',re.search(r'Uhr des Hosts: 12:0\d, vor 0 Min mit zeit.test abgeglichen',q.text()) is not None)
ck('Adresse statt Name',setz(srv='10.9.9.9')[0]==200 and until(lambda:st()['time']['age'] in(0,1),9))
setz(-300,2);ck('andere Zeitzone wirkt sofort',abs(st()['clock']-now()+4*3600)<=2)
# zufällig veränderte Antworten
mode='tot';setz();until(lambda:log.append(0) or 'ntp' in log[-3:],6);n0=len(prot());ra.seed(5)
for k in range(4000):
    s,p,a,g=answer(fz[-1][1]);a=bytearray(a);x=ra.random()
    if x<.5 and asks:a=bytearray(asks[-1][:2]+b'\x81\x80\0\1\0\3\0\0\0\0'+asks[-1][12:]+b'\xc0\x0c\0\1\0\1\0\0\0\x3c\0\4'+FAR);p=53;s=GW
    for _ in range(ra.randrange(1,6)):a[ra.randrange(2,len(a))]=ra.randrange(256)
    if p==123:a[24:32]=bytes(8)                       # ohne die Zufallszahl der Anfrage
    udp(s,p,fz[-1][0],bytes(a[:ra.randrange(1,len(a)+1)]))
    if k%200==0:time.sleep(.05)
ck('4000 veränderte Pakete: Host läuft, Uhr unverändert',abs(st()['clock']-now()-7200)<=2 and st()['up']>0)
# Sommerzeit endet: die doppelte Stunde löst den Zeitplan nur einmal aus
mode='';i=json.loads(req('POST','/api/new?name=eins&mem=128&disk=64&guest=0',b'')[1])['i'];stell(UT(2027,10,31,0,28));setz();until(lambda:abs(st()['clock']-now()-7200)<=2,15)
SN=lambda:[s for s in vm('eins')['snaps'] if s['a']];P_(f'vm?op=plan&i={i}&days=127&h=2&m=30&keep=5');P_(f'vm?op=start&i={i}');see(i,r'Start Nr\. 1[^0-9]',60);typ(i,'while :; do date > d; sync; sleep 1; done &\r')
stell(UT(2027,10,31,0,29,56));setz();ck('Zeitplan um 2:30 Uhr Sommerzeit',until(lambda:len(SN())==1,25) and abs(SN()[0]['t']-(UT(2027,10,31,2,30)))<15)
stell(UT(2027,10,31,1,29,56));setz();until(lambda:abs(st()['clock']-now()-3600)<=2,15);time.sleep(14);ck('zweites 2:30 Uhr in Winterzeit: kein weiterer',len(SN())==1)
stell(UT(2027,11,1,1,29,56));setz();ck('am nächsten Tag wieder um 2:30 Uhr',until(lambda:len(SN())==2,25) and abs(SN()[0]['t']-(UT(2027,11,1,2,30)))<15)
# Uhr des Rechners wurde gestellt
P_(f'vm?op=stop&i={i}');setz(on=0);q.cmd('system_reset');menu(q,1);q.wait(r'10\.0\.2\.15',60);until(lambda:not login(),10);s=st();ck('Uhr des Rechners ist gestellt und die Einstellungen bleiben',abs(s['clock']-now()-3600)<=3 and s['time']=={'off':60,'dst':1,'on':0,'age':-1,'srv':'zeit.test'})
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
