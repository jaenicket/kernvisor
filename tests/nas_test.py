"""Sicherungen auf ein Netzlaufwerk: gegen einen echten NFS-Server (nfs-ganesha, rpcbind), auch von laufenden VMs, nach Zeitplan, mit Störungen.
Aufruf: nas_test.py [e1000 | igb]   (als root, Port 111 und 2049 müssen frei sein)"""
import sys;dev=(sys.argv+['e1000'])[1];sys.argv=['nas_test.py',dev+'-nas'];src=open('backup_test.py').read();src=src[src.index("src=open('web_test.py')"):src.index("i=neu('quelle'")];exec(src)
import signal,datetime as D_,shutil,atexit,glob
W='/tmp/kvnas';shutil.rmtree(W,ignore_errors=True);X_=W+'/x/sicherungen';os.makedirs(X_);os.makedirs(W+'/zu');RB=NF=None
def conf(acc='RW',sq='No_Root_Squash'):
    open(W+'/g.conf','w').write('NFS_CORE_PARAM { Protocols = 3; mount_path_pseudo = false; Enable_NLM = false; Enable_RQUOTA = false; }\nLOG { Default_Log_Level = EVENT; }\n'+''.join(f'EXPORT {{ Export_Id = {n}; Path = {p}; Pseudo = /{n}; Protocols = 3; Transports = TCP; Access_Type = {a}; Squash = {s}; SecType = sys; FSAL {{ Name = VFS; }} }}\n' for n,p,a,s in((1,X_,acc,sq),(2,W+'/zu','NONE',sq))))
def nfs_an():
    global NF;NF=subprocess.Popen(['ganesha.nfsd','-F','-L',W+'/g.log','-f',W+'/g.conf','-p',W+'/g.pid'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(60):
        time.sleep(.5)
        if subprocess.run(['rpcinfo','-t','127.0.0.1','nfs','3'],capture_output=True).returncode==0 and '100005' in subprocess.run(['rpcinfo','-p','127.0.0.1'],capture_output=True,text=True).stdout:return
def nfs_aus():NF.send_signal(signal.SIGCONT);NF.kill();NF.wait()
RB=subprocess.Popen(['rpcbind','-w','-f'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1);atexit.register(lambda:(nfs_aus(),RB.kill()));conf();nfs_an()
nas=lambda:json.loads(req('GET','/api/nas')[1])
def ruhig(t=90):until(lambda:not nas()['job'],t);n=nas();return n
def setz(srv='10.0.2.2',path=X_,uid=0,gid=0):r=req('POST',f'/api/nas?srv={srv}&uid={uid}&gid={gid}',path.encode());return r if r[0]!=200 else (200,ruhig())
op=lambda o,b='',**k:req('POST',f'/api/nasop?op={o}'+''.join(f'&{a}={c}' for a,c in k.items()),b.encode())
def liste():op('list');return ruhig()['files']
dat=lambda:sorted(os.listdir(X_))
typ=lambda i,s:req('POST',f'/api/text?i={i}',s.encode())
f0=lambda:st()['dsfree']
# Einrichten und verständliche Meldungen
i=neu('quelle',128,301);ck('ohne Einrichtung keine Sicherung',do('nas',i)[0]==409)
ck('unbrauchbare Angaben',setz('fd00::1')[0]==409 and setz('nas')[0]==409 and setz(path='sicherungen')[0]==409 and setz('10.0.2.15')[0]==409)
r=setz('10.0.2.77');ck('Adresse ohne Gerät',r[1]['bad'] and 'antwortet nicht' in r[1]['msg']);r=setz(path=W+'/fehlt');ck('fehlender Ordner',r[1]['bad'] and 'Pfad' in r[1]['msg']);r=setz(path=W+'/zu');ck('gesperrter Ordner',r[1]['bad'] and 'Netzlaufwerk' in r[1]['msg']);print('      ',r[1]['msg'])
os.chmod(X_,0o755);r=setz(uid=1234,gid=1234);ck('Benutzer ohne Schreibrecht',r[1]['bad'] and 'schreiben' in r[1]['msg']);r=setz();ck('Netzlaufwerk ist bereit',not r[1]['bad'] and 'bereit' in r[1]['msg'] and r[1]['free']>1000 and not dat());print('      ',r[1]['msg'])
ck('leere Liste',liste()==[] and nas()['listed'])
# ausgeschaltete VM
do('start',i);ck('VM läuft',see(i,'Start Nr. 1[^0-9]'));typ(i,'head -c 60000000 /dev/urandom > zufall; md5sum zufall > summe; sync; echo gemacht-$((1+1))\r');ck('Daten geschrieben',see(i,'gemacht-2',60));time.sleep(2)
# laufende VM: Die Datei zeigt genau den Anfang, obwohl die VM währenddessen alles überschreibt
a,l,_=lage('quelle');o=lies(a,l);fr=f0();NF.send_signal(signal.SIGSTOP);ck('Sicherung der laufenden VM beginnt',do('nas',i)[0]==200);time.sleep(1);NF.send_signal(signal.SIGCONT)
until(lambda:st()['nas']['vm']==i and st()['nas']['pct']>0,20);NF.send_signal(signal.SIGSTOP)
typ(i,'cat /dev/urandom | head -c 60000000 | dd of=zufall conv=notrunc bs=64k 2>/dev/null; dd if=/dev/zero of=neu bs=1M count=100 2>/dev/null; echo NEU > marke; sync; echo ueber-$((1+2))\r');ck('VM schreibt weiter, während das Netzlaufwerk stockt',see(i,'ueber-3',90));time.sleep(1)
ck('alte Inhalte liegen vorübergehend daneben',f0()<fr);ck('Löschen wartet, Ausschalten geht',do('delete',i)[0]==409 and do('stop',i)[0]==200);ck('Einschalten während der Sicherung',do('start',i)[0]==200)
NF.send_signal(signal.SIGCONT);n=ruhig(120);ck('Sicherung fertig',not n['bad'] and 'fertig' in n['msg']);print('      ',n['msg']);ck('Zwischenablage ist wieder frei',f0()==fr)
d=dat();ck('eine Datei, nichts Vorläufiges',len(d)==1 and re.fullmatch(r'quelle@host-\w{6}_\d{4}-\d\d-\d\d_\d{6}\.kvsicherung',d[0]));b=open(X_+'/'+d[0],'rb').read();x,nv=lesen(b);ck('Datei zeigt jeden Sektor vom Anfang der Sicherung',bytes(x)==o)
ck('die VM hat inzwischen anderes auf der Platte',lies(a,l)!=o);ck('Zeitpunkt in der Übersicht',abs(vm('quelle')['bok']-st()['clock'])<120 and not vm('quelle')['berr'])
# zurückholen
L=liste();ck('Liste mit Größe',len(L)==1 and L[0]['n']==d[0] and L[0]['z']==len(b));ck('Wiederherstellen: Name vergeben, fremde Datei',op('restore',d[0],name='quelle')[0]==409 and op('restore','../g.conf',name='x')[0]==409)
ck('Wiederherstellen',op('restore',d[0],name='zurueck')[0]==200);n=ruhig(120);ck('VM ist zurück',not n['bad'] and until(lambda:vm('zurueck') and vm('zurueck')['prep']<0,60));a2,l2,_=lage('zurueck');ck('jeder Sektor stimmt',l2==l and lies(a2,l2)==o)
do('stop',i);z=vm('zurueck')['i'];do('start',z);ck('sie startet, die Daten sind heil',see(z,'Start Nr. 2[^0-9]'));typ(z,'md5sum -c summe; ls marke\r');ck('Prüfsumme im Gastsystem',see(z,'zufall: OK',30) and 'NEU' not in text(z));do('stop',z);do('delete',z)
# auch der Download im Browser geht jetzt bei laufender VM
do('start',i);see(i,'Start Nr. 3[^0-9]');s,b2,_=sichern(i);ck('Download der laufenden VM',s==200 and len(lesen(b2)[0])==l)
# Störungen
def lauf():do('nas',i);until(lambda:st()['nas']['pct']>3,20)
lauf();nfs_aus();time.sleep(3);ck('Sicherung wartet auf das Netzlaufwerk',nas()['job']==3);nfs_an();n=ruhig(120);print('      ',n['msg'])
ck('Neustart des Netzlaufwerks: vollständig oder ehrlich gemeldet',(not n['bad'] and len(dat())==2) or ('neu gestartet' in n['msg'] and len(dat())==1 and until(lambda:any('Netzlaufwerk' in x['text'] for x in st()['alarms']),5)))
for f in dat():ck('jede Datei ist vollständig',len(lesen(open(X_+'/'+f,'rb').read())[0])==l)
lauf();op('stop');n=ruhig(30);ck('Abbruch räumt auf',n['bad'] and 'abgebrochen' in n['msg'] and not any('teil' in f for f in dat()) and f0()==fr)
do('nas',i);n=ruhig(120);ck('danach klappt es, der Alarm geht',not n['bad'] and until(lambda:not st()['alarms'],5))
k=len(dat());op('del',liste()[0]['n']);n=ruhig();ck('Löschen auf dem Netzlaufwerk',not n['bad'] and len(dat())==k-1)
# Zeitplan mit Aufbewahrung
pl=lambda d,H,M,k:do('bplan',i,days=d,h=H,m=M,keep=k);ck('Zeitplan: unbrauchbare Angaben',pl(200,2,0,3)[0]==409 and pl(127,24,0,3)[0]==409 and pl(127,2,0,0)[0]==409)
hand=set(dat());h_=hand and sorted(hand)[0].split('_')[0];[open(f'{X_}/{h_}_2020-01-0{j}_030000-auto.kvsicherung','wb').write(b'x') for j in(1,2,3)];open(f'{X_}/{h_}_2020-01-01_030000-auto.kvsicherung.teil','wb');open(X_+'/fremd@anderer_2020-01-01_030000-auto.kvsicherung','wb')
wann=lambda:D_.datetime.fromtimestamp(st()['clock'],D_.timezone.utc)
t=wann();n=t+D_.timedelta(minutes=2 if t.second>45 else 1);ck('Zeitplan gesetzt',pl(127,n.hour,n.minute,2)[0]==200 and vm('quelle')['bplan']==[127,n.hour,n.minute,2])
ck('Sicherung zur geplanten Minute',until(lambda:any('-auto' in f and '2020' not in f for f in dat() if 'teil' not in f),150));ruhig()
ck('zwei nach Zeitplan bleiben, Handgemachte und Fremde auch',(lambda e:len([f for f in e if f.startswith(h_) and '-auto' in f])==2 and f'{h_}_2020-01-03_030000-auto.kvsicherung' in e and hand<=set(e) and any('fremd' in f for f in e) and not any('teil' in f for f in e))(dat()))
time.sleep(6);ck('nur einmal',not nas()['job'])
# Zeitplan ohne Netzlaufwerk: Alarm
t=wann();n=t+D_.timedelta(minutes=2 if t.second>30 else 1);pl(127,n.hour,n.minute,2);nfs_aus();ck('Alarm, wenn das Netzlaufwerk fehlt',until(lambda:any(x['vm']==i and 'nicht auf das Netzlaufwerk' in x['text'] for x in st()['alarms']),200) and vm('quelle')['berr']!='');print('      ',[x['text'] for x in st()['alarms']]);nfs_an()
ck('VM läuft unbeeindruckt',vm('quelle')['state']==1);r=setz('',path='');ck('Einrichtung entfernen',st()['nas']['on']==0 and vm('quelle')['bplan'][0]==0 and until(lambda:not st()['alarms'],5))
print(req('GET','/api/log')[1].decode()[-900:]);q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
