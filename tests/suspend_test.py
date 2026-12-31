"""VM anhalten und fortsetzen mit dem mitgelieferten Linux: Zustand, Sperren, Stromausfall, Abbruch, beschädigte Daten, Neustart des Hosts, Bedienung am Host.
Aufruf: suspend_test.py <Kerne> <a|b|c>   (drei unabhängige Teile, die gleichzeitig laufen können)"""
import sys;K,T=sys.argv[1:3];import os;os.environ['KV_SMP']=K;sys.argv=['suspend_test.py','e1000-halt'+K+T];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda n,o:req('POST',f"/api/vm?op={o}&i={vm(n)['i']}",b'');tx=lambda r:json.loads(r[1])['text']
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
mk=100
def sh(n,c,p='',t=60):
    global mk;mk+=1;typ(vm(n)['i'],f'clear; {c}; echo M$(({mk}+0))M\r');ok=see(vm(n)['i'],f'(?m)^M{mk}M',t);x=text(vm(n)['i']);ok=ok and re.search(p,x) is not None
    if not ok:print(x)
    return ok
def boot(n):r=do(n,'start');return r[0]==200 and see(vm(n)['i'],r'Start Nr\. \d+',90) and time.sleep(2) is None
ready=lambda n,t=120:until(lambda:vm(n)['prep']<0,t)
def hold(n):
    r=do(n,'hold');ok=r[0]==200 and until(lambda:vm(n)['sus']==1 and vm(n)['state']==0,60)
    if not ok:print(r,vm(n),log()[-600:])
    return ok
def cont(n):
    r=do(n,'start');ok=r[0]==200 and until(lambda:vm(n)['state']==1 and vm(n)['sus']==0,60)
    if not ok:print(r,vm(n),log()[-600:])
    return ok
log=lambda:req('GET','/api/log')[1].decode()
def up_():
    global q;q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:not login(),10)
def power():q.kill();up_()
def sus(i):                                         # Eintrag im Verwaltungsblock: Lage und Länge in MiB
    with open(disk,'rb') as f:
        a=[]
        for c in(0,8):f.seek((135168+c)*512);a.append(f.read(4096))
    b=max(a,key=lambda b:struct.unpack_from('<I',b,28)[0]);return struct.unpack_from('<IIB',b,SUS+12*i)
SUS=32+16*64+8*64+4+12+4+16+32+32+8+8*24+16*4+16*2+8*76+16*64+16*8
i=new_('eins',200);ready('eins');f0=st();boot('eins')
if T=='a':
 ck('anhalten geht nur bei laufender VM',do('eins','stop')[0]==200 and do('eins','hold')[0]==409 and do('eins','discard')[0]==409)
 boot('eins');ck('Zustand im Gast vorbereitet',sh('eins','G=geheim-$((40+2)); dd if=/dev/urandom of=/tmp/z bs=1M count=20 2>/dev/null; md5sum /tmp/z > /tmp/z.md5; echo A > /root/stand; sync; (n=0; while usleep 100000; do n=$((n+1)); echo $n > /tmp/zaehler; done) & true'))
 sh('eins','clear; echo VORHER; cut -d. -f1 /proc/uptime');u0=int(re.search(r'VORHER\s+(\d+)',text(i))[1]);t0=time.time()
 ck('angehalten',hold('eins'));ck('Arbeitsspeicher ist frei',abs(st()['memfree']-f0['memfree'])<=8);ck('Platz ist belegt',st()['dsfree']==f0['dsfree']-130 and sus(i)[1:]==(65*2,1));print('       belegt',f0['dsfree']-st()['dsfree'],'MB')
 r=[(o,do('eins',o)[0]) for o in('snap&name=x','clone&name=kopie','grow&k=0&to=400','disk2&to=100','net2&to=0','mem&to=256','hold','down')];ck('solange bleiben Festplatte und Geräte unverändert',all(c==409 for _,c in r) or print(r));ck('Umbenennen und Autostart gehen',do('eins','rename&name=erste')[0]==200 and do('erste','rename&name=eins')[0]==200)
 ck('Bildschirm am Host zeigt den Zustand',q.wait('angehalten',5));time.sleep(12)
 ck('fortgesetzt',cont('eins'));sh('eins','echo NACHHER $G; cut -d. -f1 /proc/uptime; md5sum -c /tmp/z.md5; cat /root/stand',r'NACHHER geheim-42[\s\S]*z: OK\s+A');u1=int(re.search(r'NACHHER \S+\s+(\d+)',text(i))[1]);dt=time.time()-t0;ck('für den Gast ist keine Zeit vergangen',u0<=u1<=u0+dt-10);print(f'       Betriebszeit {u0} s, danach {u1} s, wirklich {dt:.0f} s')
 ck('Hintergrundarbeit läuft weiter',sh('eins','a=$(grep . /tmp/zaehler || grep . /tmp/zaehler); sleep 2; b=$(grep . /tmp/zaehler || grep . /tmp/zaehler); echo D $((b-a))',r'D 1[2-9]|D 2'));ck('Uhr geht wieder richtig',until(lambda:sh('eins','date -u +U%s') and abs(int(re.search(r'(?m)^U(\d+)',text(i))[1])-time.time())<4,15))
 ck('Netzwerk und Festplatte arbeiten weiter',sh('eins','ping -c 2 -W 2 10.0.2.2; dd if=/dev/urandom of=/root/g bs=1M count=20 2>/dev/null; sync; md5sum /root/g > /root/g.md5; echo 3 > /proc/sys/vm/drop_caches; md5sum -c /root/g.md5',r'2 packets received[\s\S]*g: OK'));ck('Platz ist wieder frei',st()['dsfree']==f0['dsfree'])
 # Stromausfall im angehaltenen Zustand: Der Zeitzähler des Hosts beginnt von vorn
 hold('eins');power();ck('nach einem Stromausfall noch angehalten',vm('eins')['sus']==1 and vm('eins')['state']==0);ck('auf dem neu gestarteten Host fortgesetzt',cont('eins') and sh('eins','echo $G; md5sum -c /tmp/z.md5; sleep 1; echo WACH',r'geheim-42[\s\S]*z: OK\s+WACH'))
 ck('Uhr und Zeitgeber',sh('eins','a=$(grep . /tmp/zaehler || grep . /tmp/zaehler); time sleep 2; b=$(grep . /tmp/zaehler || grep . /tmp/zaehler); echo D $((b-a))',r'real\s+0m 2\.[\s\S]*D (1[2-9]|2)'))
 sh('eins','echo B > /root/stand; sync');power();x=vm('eins');ck('Stromausfall nach dem Fortsetzen: der alte Zustand gilt nicht mehr',x['sus']==0 and x['state']==0 and st()['dsfree']==f0['dsfree']);ck('VM startet mit dem neuesten Stand der Festplatte',boot('eins') and sh('eins','cat /root/stand; echo $G.','B\\s+\\.'))
if T=='b':
 # Stromausfall während des Speicherns
 sh('eins','dd if=/dev/urandom of=/tmp/y bs=1M count=50 2>/dev/null');do('eins','hold');until(lambda:vm('eins')['sus']==2 and vm('eins')['susp']>5,10);p=vm('eins')['susp'];power();x=vm('eins');ck(f'Stromausfall beim Anhalten ({p} %): VM ist aus, Platz ist frei',x['sus']==0 and x['state']==0 and st()['dsfree']==f0['dsfree']);boot('eins')
 # Abbruch
 sh('eins','dd if=/dev/urandom of=/tmp/y bs=1M count=50 2>/dev/null');do('eins','hold');until(lambda:vm('eins')['sus']==2,10);r=do('eins','stop');x=vm('eins');ck('Ausschalten während des Anhaltens',r[0]==200 and x['sus']==0 and x['state']==0 and st()['dsfree']==f0['dsfree'] and abs(st()['memfree']-f0['memfree'])<=8)
 boot('eins');sh('eins','H=x7y; dd if=/dev/urandom of=/tmp/y bs=1M count=50 2>/dev/null');hold('eins');do('eins','start');r=do('eins','stop');x=vm('eins');ck('Ausschalten während des Fortsetzens: der Zustand bleibt',r[0]==200 and x['sus']==1 and x['state']==0);ck('danach normal fortgesetzt',cont('eins') and sh('eins','echo $H-','x7y-'))
 # Verwerfen und Löschen
 hold('eins');ck('verworfen',do('eins','discard')[0]==200 and vm('eins')['sus']==0 and st()['dsfree']==f0['dsfree']);ck('danach normaler Start',boot('eins') and sh('eins','echo $H-','(?m)^-'))
 new_('weg',0,64);do('weg','start');see(vm('weg')['i'],'Netzwerk:',60);ck('VM ohne Festplatte anhalten',hold('weg'));ck('angehaltene VM löschen',do('weg','delete')[0]==200 and st()['dsfree']==f0['dsfree'])
 # beschädigter und fremder Zustand
 hold('eins');at=(135168+sus(i)[0]*2048)*512;q.kill()
 with open(disk,'r+b') as f:f.seek(at);kopf=f.read(4096);f.seek(at+3000);f.write(bytes([kopf[3000]^1]))
 up_();r=do('eins','start');ck('beschädigter Zustand wird erkannt',r[0]==409 and 'beschädigt' in tx(r) and vm('eins')['sus']==1 and abs(st()['memfree']-f0['memfree'])<=8);q.kill()
 with open(disk,'r+b') as f:f.seek(at+3000);f.write(kopf[3000:3001]);f.seek(at+12);f.write(struct.pack('<I',99))
 up_();r=do('eins','start');ck('Zustand einer anderen Version wird erkannt',r[0]==409 and 'Version' in tx(r));q.kill()
 with open(disk,'r+b') as f:f.seek(at);f.write(kopf[:24]+bytes([kopf[24]^1])+kopf[25:])
 up_();r=do('eins','start');ck('anderer Prozessor wird erkannt',r[0]==409 and 'Prozessor' in tx(r));q.kill()
 with open(disk,'r+b') as f:f.seek(at);f.write(kopf)
 up_();ck('unverändert lässt er sich fortsetzen',cont('eins') and sh('eins','echo gut','gut'))
 # zu wenig Platz
 n=st()['dsfree']-100;new_('voll',n);r=do('eins','hold');ck('ohne genug Platz läuft die VM weiter',r[0]==409 and 'Platz' in tx(r) and sh('eins','echo weiter','weiter'));do('voll','delete')
if T=='c':
 # viele Runden unter Last
 sh('eins','cat > /tmp/l <<X\ni=0; while :; do i=\\$((i+1)); dd if=/dev/urandom of=/root/w bs=64k count=60 2>/dev/null; md5sum /root/w > /root/w.md5; sync; echo 3 > /proc/sys/vm/drop_caches; md5sum -c /root/w.md5 >/dev/null 2>&1 || echo FEHLT >> /tmp/f; echo \\$i > /tmp/r; done\nX\nsh /tmp/l & true')
 bad1=0
 for n in range(10):time.sleep(random.random()*1.5);bad1+=not hold('eins') or not cont('eins')
 ck('zehnmal unter Last angehalten und fortgesetzt',not bad1 and sh('eins','a=$(cat /tmp/r); sleep 4; b=$(cat /tmp/r); [ $b -gt $a ] && echo RUNDEN $b; cat /tmp/f; echo e','(?m)^RUNDEN \\d+\\s+cat:[^\n]*\\s+e'));sh('eins','kill %2; kill $(pgrep -f /tmp/l)')
 # Neustart des Hosts mit angehaltenen VMs, eine weitere war ausgeschaltet
 new_('zwei',0,64);do('zwei','start');see(vm('zwei')['i'],'Netzwerk:',60);time.sleep(1);sh('eins','J=neu-$((3*3))');sh('zwei','J=neu-$((4*4))');r=req('POST','/api/host?op=reboot&hold=1',b'');time.sleep(3);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(lambda:not login(),15)
 ck('nach dem Neustart des Hosts laufen beide VMs von selbst weiter',r[0]==200 and until(lambda:all(vm(n)['state']==1 for n in('eins','zwei')),40) and sh('eins','echo $J','neu-9') and sh('zwei','echo $J','neu-16'))
 # Bedienung am Host
 q.send('x');ck('Auswahl am Host',q.wait('F = anhalten',5));q.send('f');ck('am Host angehalten',until(lambda:vm('eins')['sus']==1,40) and q.wait('angehalten',5));q.send('c');ck('Hinweis',q.wait('Mit S setzt du sie fort',5));q.send('s');ck('am Host fortgesetzt',until(lambda:vm('eins')['state']==1,40) and sh('eins','echo $J','neu-9'))
 q.send('x');q.wait('F = anhalten',5);q.send('f');until(lambda:vm('eins')['sus']==1,40);q.send('x');ck('am Host verwerfen',q.wait('Zustand verwerfen',5));q.send('j');ck('verworfen, VM ist aus',until(lambda:vm('eins')['sus']==0,5) and vm('eins')['state']==0)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
