"""Snapshots nach Zeitplan und Löschen älterer Snapshots im laufenden Betrieb. Die Uhr des Hosts stellt der Emulator.   Aufruf: plan_test.py"""
import sys;sys.argv=['plan_test.py','e1000-plan'];SN_=src=open('snap_test.py').read();a=src.index("import sys;");z=src.index("i=json.loads(req('POST'")
W='2027-01-03'                                       # ein Sonntag
import h,ssl;Q0=h.Q;ssl.VERIFY_X509_PARTIAL_CHAIN=ssl.VerifyFlags(0x280000)      # das Zertifikat gilt erst ab dem gestellten Datum, deshalb ohne Zeitprüfung
class QT(Q0):
    rtc=W+'T01:59:00'
    def __init__(s,*a,**k):Q0.__init__(s,*a,'-rtc','base='+QT.rtc,**k)
h.Q=QT;exec(src[a:z].replace("sys.argv=['snap_test.py','e1000-snap'];",""));exec(SN_[SN_.index('def up('):SN_.index("ck('VM läuft'")])
import datetime as D_;wann=lambda t:D_.datetime.fromtimestamp(t,D_.timezone.utc)
AU=lambda:[x for x in vm('eins')['snaps'] if x['a']];plan=lambda d,H,M,k:do(i,f'plan&days={d}&h={H}&m={M}&keep={k}')
def restart(rtc):
    global q
    q.kill();QT.rtc=rtc;q=Q(v+'-p',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:not login(),10)
i=json.loads(req('POST','/api/new?name=eins&mem=128&disk=600&guest=0',b'')[1])['i'];ck('VM läuft',boot('eins') and sh('eins','echo A > stand; sync',''))
print('       Uhr:',wann(st()['clock']));ck('Uhr des Hosts',abs(st()['clock']-D_.datetime(2027,1,3,1,59,tzinfo=D_.timezone.utc).timestamp())<200)
ck('unbrauchbare Angaben werden abgelehnt',all(plan(*x)[0]==409 for x in((200,2,0,3),(127,24,0,3),(127,2,60,3),(127,2,0,0),(127,2,0,8))) and vm('eins')['plan'][0]==0)
t=wann(st()['clock']);n=t+D_.timedelta(minutes=2 if t.second>45 else 1);so=1<<n.weekday()
ck('Zeitplan nur für diesen Wochentag',plan(so,n.hour,n.minute,2)[0]==200 and vm('eins')['plan']==[so,n.hour,n.minute,2])
ck('vorher entsteht nichts',not AU());ck('Snapshot zur geplanten Minute',until(lambda:len(AU())==1,150) and AU()[0]['name']=='nach-Zeitplan' and wann(AU()[0]['t']).strftime('%H:%M')==n.strftime('%H:%M'));time.sleep(8);ck('nur einer',len(AU())==1)
do(i,'snap&name=von-Hand');sh('eins','echo B > stand; dd if=/dev/urandom of=b bs=1M count=60 2>/dev/null; md5sum b > b.md5; sync','',90);ck('Plan täglich',plan(127,3,0,2)[0]==200)
restart('2027-01-04T02:59:58');ck('ausgeschaltete VM: Snapshot um 3 Uhr',until(lambda:len(AU())==2,30) and [s['name'] for s in vm('eins')['snaps']]==['nach-Zeitplan','von-Hand','nach-Zeitplan'])
restart('2027-01-05T09:00:00');time.sleep(8);ck('ohne Änderung kein neuer Snapshot',len(AU())==2)
ck('VM läuft wieder',boot('eins') and sh('eins','cat stand; echo C > stand; dd if=/dev/urandom of=c bs=1M count=60 2>/dev/null; md5sum c > c.md5; sync',r'(?m)^B\n',90))
old=[x['s'] for x in vm('eins')['snaps']];r=do(i,f"snapdel&s={old[0]}");ck('der neueste bleibt im laufenden Betrieb geschützt',r[0]==409)
sh('eins','rm b.md5; sync','');off('eins')
restart('2027-01-07T12:00:00');ck('verpasster Snapshot wird nachgeholt, der älteste geht',until(lambda:len(AU())==2 and vm('eins')['prep']<0 and old[2] not in [x['s'] for x in vm('eins')['snaps'][1:]],60) and [s['name'] for s in vm('eins')['snaps']]==['nach-Zeitplan','nach-Zeitplan','von-Hand'])
print('      ',old,vm('eins')['snaps'],req('GET','/api/log')[1].decode()[-300:])
# Löschen des mittleren im laufenden Betrieb, während die VM schreibt
ck('VM läuft',boot('eins'));typ(i,'(n=0; while [ $n -lt 12 ]; do n=$((n+1)); dd if=/dev/urandom of=d$n bs=1M count=10; md5sum d$n >> d.md5; sync; done; echo gut > d.ok) >/dev/null 2>&1 &\r');time.sleep(1)
m=AU()[1]['s'];r=do(i,f'snapdel&s={m}');ck('mittlerer Snapshot im laufenden Betrieb gelöscht',r[0]==200 and until(lambda:vm('eins')['prep']<0 and len(vm('eins')['snaps'])==2,120))
ck('Daten der VM heil',sh('eins','while [ ! -f d.ok ]; do sleep 1; done; md5sum -c d.md5 c.md5 | grep -c OK',r'(?m)^13\n',200));off('eins')
do(i,f"revert&s={SN('eins','von-Hand')}");until(lambda:vm('eins')['prep']<0,60);ck('Rückkehr hinter den gelöschten Snapshot',boot('eins') and sh('eins','cat stand; ls',r'(?m)^A\n(?![\s\S]*b\.md5)'))
off('eins')
# Bedienung am Host
def host(*k):
    for x in k:q.send(x,.05);time.sleep(.6)                     # Rücktaste als Liste
host('m');ck('Zeitplan steht am Host',q.wait('Zeitplan: täglich um 03:00, 2 bleiben',5) and 'Uhr des Hosts: 12:' in q.text())
host('p',[b'\x08']*5,'25:00\r','\r');ck('unmögliche Uhrzeit wird abgelehnt',q.wait('Bitte Wochentage und eine Uhrzeit',5));host('p',[b'\x08']*5,'1200\r');ck('Uhrzeit ohne Doppelpunkt',q.wait('Uhrzeit wie 02:00',5) and vm('eins')['plan']==[127,3,0,2])
host('p',[b'\x08']*5,'04:15\r',[b'\x08'],'1\r');ck('am Host geändert',q.wait('täglich um 04:15, 1 bleiben',5) and vm('eins')['plan']==[127,4,15,1])
host('p',[b'\x08']*5,'aus\r');ck('am Host ausgeschaltet',vm('eins')['plan'][0]==0);q.send('\x1b')
# zwei Festplatten und ein voller Datenspeicher
do(i,'delete');i=json.loads(req('POST','/api/new?name=eins&mem=128&disk=600&guest=0',b'')[1])['i'];until(lambda:vm('eins')['prep']<0,90);ck('zweite Festplatte',do(i,'disk2&to=300')[0]==200 and until(lambda:vm('eins')['prep']<0,90));plan(127,3,0,1)
rest=st()['dsfree']-908-60;f=json.loads(req('POST',f'/api/new?name=voll&mem=128&disk={rest}&guest=0',b'')[1])['i']
restart('2027-01-08T02:59:55');ck('Snapshot beider Festplatten',until(lambda:len(AU())==1,60) and st()['dsfree']<100)
def neu():boot('eins');r=sh('eins','echo $RANDOM > x; dd if=/dev/urandom of=y bs=1M count=20 2>/dev/null; sync','');off('eins');return r
a1=AU()[0]['t'];neu();restart('2027-01-09T03:10:00');ck('voller Datenspeicher: der alte macht dem neuen Platz',until(lambda:len(AU())==1 and AU()[0]['t']>a1+80000,60))
do(i,f"snapdel&s={AU()[0]['s']}");do(i,'snap&name=von-Hand');neu();n0=st()['dsfree'];restart('2027-01-10T03:10:00');time.sleep(10);log=req('GET','/api/log')[1].decode()
ck('ohne Platz bleibt der eigene Snapshot, das Protokoll nennt den Grund einmal',[x['name'] for x in vm('eins')['snaps']]==['von-Hand'] and log.count('Snapshot nach Zeitplan: Dafür ist nicht genug Platz')==1 and st()['dsfree']==n0)
do(f,'delete');ck('sobald Platz ist, wird er nachgeholt',until(lambda:len(AU())==1,30))
ck('Zeitplan aus',plan(0,0,0,1)[0]==200 and vm('eins')['plan'][0]==0);plan(127,3,0,2);do(i,'delete');i=json.loads(req('POST','/api/new?name=neu&mem=128&disk=64&guest=0',b'')[1])['i'];ck('neue VM erbt keinen Zeitplan',vm('neu')['plan'][0]==0)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
