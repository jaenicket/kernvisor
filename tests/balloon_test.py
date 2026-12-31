"""Ballon-Gerät: Gastspeicher mit altem Inhalt kommt zurück, wenn das Gastsystem ihn freigibt. Dazu Obergrenze, knapper Speicher, Neustart, Anhalten.
Aufruf: balloon_test.py [Kerne]   (Vorgabe 2)"""
import sys;K=int((sys.argv+['2'])[1]);src=open('reclaim_test.py').read();src=src[src.index("sys.argv=['recl"):src.index("f0=frei()")].replace('reclaim','ballon');exec(src)
def voll(i,n,mb):return run(i,f'dd if=/dev/urandom of=/tmp/w bs=1M count=20 2>/dev/null; n=0; while [ $n -lt {mb//20} ]; do cat /tmp/w; n=$((n+1)); done > /tmp/{n}; md5sum /tmp/{n} > /tmp/{n}.md5','',200)
gut=lambda i,n:run(i,f'md5sum -c /tmp/{n}.md5',n+': OK',120)
bal=lambda n:vm(n)['bal']
f0=frei();a=neu('a',1024);ck('Treiber im mitgelieferten Linux aktiv',until(lambda:bal('a')>=0,20));time.sleep(3);u0=used('a');print('       nach dem Start',u0,'MB')
ck('Prüfdaten',voll(a,'r',40));ck('600 MB echter Inhalt',voll(a,'v',600));u1=used('a');print('       belegt',u1,'MB');ck('Inhalt belegt Speicher',u1>u0+600)
t=time.time();run(a,'rm /tmp/v');until(lambda:used('a')<u0+60+128+20,240);print(f'       {time.time()-t:.0f} s nach dem Löschen {used("a")} MB');ck('gelöschte Daten geben den Speicher zurück',used('a')<u0+60+128+20)
ck('übrige Daten unverändert',gut(a,'r'));ck('Speicher lässt sich gleich wieder füllen',voll(a,'v',600) and gut(a,'v') and gut(a,'r'));run(a,'rm /tmp/v')
# Bis zu einem Achtel des Speichers hält Linux ab 6.7 nach dem Löschen noch in Listen je Prozessor zurück, deshalb oben 128 MB Spielraum
# Obergrenze: der Gast lebt damit, statt anzuhalten
b=json.loads(req('POST','/api/new?name=b&mem=1024&disk=0&guest=0',b'')[1])['i'];req('POST',f'/api/vm?op=limit&i={b}&to=256',b'');do(b,'start');see(b,r'root@b',90);ck('Obergrenze füllt den Ballon',until(lambda:bal('b')>700,40));print('       Ballon',bal('b'),'MB, belegt',used('b'),'MB')
time.sleep(1);ck('zu großer Bedarf trifft nur das Programm, die VM läuft weiter',run(b,'dd if=/dev/zero of=/dev/null bs=500M count=1; free -m','',60) and vm('b')['state']==1);print('       nach 500 MB in einer VM mit 256 MB Grenze:',vm('b')['state'],used('b'),'MB, Ballon',bal('b'),vm('b')['err']);ck('Obergrenze wird nie überschritten',used('b')<=256);print(text(b).strip()[-500:])
do(b,'stop')
# knapper Speicher: Andere VMs geben her
c,d=neu('c',1500),neu('d',1500);ck('VMs c und d gefüllt',voll(c,'v',900) and voll(d,'v',900));print('       frei',frei(),'MB, belegt',[used(n) for n in 'acd'])
ck('VM a füllt sich weiter',voll(a,'v',760) and gut(a,'v'));bs=[bal(n) for n in 'acd'];print('       frei',frei(),'MB, Ballon',bs)
ck('knapper Speicher bläst Ballons auf',until(lambda:max(bal(n) for n in 'acd')>20,30));print('       Ballon',[bal(n) for n in 'acd'],'frei',frei(),'MB')
ck('alle VMs laufen, Daten unverändert',all(vm(n)['state']==1 for n in 'acd') and gut(c,'v') and gut(d,'v') and gut(a,'r'))
run(c,'rm /tmp/v');run(d,'rm /tmp/v');ck('Ballons gehen zurück, wenn wieder Platz ist',until(lambda:max(bal(n) for n in 'acd')==0,120));print('       frei',frei(),'MB')
typ(a,'clear; reboot\r');time.sleep(8);ck('Neustart, Treiber wieder aktiv',see(a,r'root@a',90) and until(lambda:bal('a')>=0,20))
for i in(a,c,d):do(i,'stop')
time.sleep(2);f1=frei();print('       frei vorher',f0,'MB, nachher',f1,'MB');ck('Ausschalten gibt alles zurück',f1>=f0-30)
q.kill();print('Fehler:',bad);sys.exit(bad>0)
