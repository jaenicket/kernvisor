"""Fertig installiertes Ubuntu im laufenden Betrieb von einem Host auf einen zweiten umziehen und wieder zurück (aus suspend_linux_test.py und peer_test.py).
Aufruf: peer_linux_test.py <Datenträgerabbild> <virtio|ide> [uefi]   Das Abbild wird verändert, also eine Kopie verwenden."""
import sys,os,select,socket,subprocess,threading
arg=sys.argv[1:];src=open('suspend_linux_test.py').read();pre=src[:src.index("CS='cat")]
src=open('acpi_test.py').read();MEM=os.environ.get('KV_HMEM','3072')
# beide Hosts und ein Netz zum Testrechner hängen an einem Switch
px=open('peer_test.py').read();sw=px[px.index('def switch():'):px.index('class Host:')]
import random;W=random.randrange(30000,60000,8);sw=sw.replace('10.0.2.16','10.0.2.17');PA=random.randint(21000,28000);P=PA;exec(sw)
N=lambda k:['-netdev',f'dgram,id=w,local.type=inet,local.host=127.0.0.1,local.port={W+4+k},remote.type=inet,remote.host=127.0.0.1,remote.port={W+k}','-device',f'e1000e,netdev=w,mac=52:54:00:00:00:0{"ab"[k]}']
threading.Thread(target=switch,daemon=True).start();SP='discard=unmap,detect-zeroes=unmap'
real=open
def open(p,*a,**k):                                # dieselben Hilfen, aber am gemeinsamen Switch
    if p!='acpi_test.py':return real(p,*a,**k)
    import io;s=src.replace("P=random.randint(21000,29000);","P=PA;").replace("'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443','-device','e1000e,netdev=n'","*N(0)").replace("mem='3072');menu(q,1)","mem=MEM);menu(q,1)");return io.StringIO(s)
sys.argv=['x']+arg;exec(pre.replace("sys.argv[3:]==['uefi']","sys.argv[3:]==['uefi']"));qa=q;sa=ses
bdisk='/tmp/peer-linux-b.img';real(bdisk,'wb').truncate(12<<30);DB=['-drive',f'file={bdisk},format=raw,if=none,id=d,cache=unsafe,{SP}','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
qb=Q('plb-i',*DB,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0');menu(qb,2);qb.wait('Willkommen',50);qb.send('\r');qb.wait('LOESCHEN',5);qb.send('loeschen\r');ck('zweiter Host installiert',qb.wait('Installation abgeschlossen',60));qb.kill()
qb=Q('plb',*DB,*N(1),mem=MEM);menu(qb,1);qb.wait(r'10\.0\.2\.17',60);qb.send('w');qb.wait('Netzwerk',5);qb.send('p');time.sleep(.3);qb.send('geheim-123\r');time.sleep(.3);qb.send('geheim-123\r');time.sleep(1.5);qb.send('\x1b')
H={'a':[PA,ses],'b':[PA+1,'']};cur='a'
def on(h):
    global P,ses,cur
    H[cur][1]=ses;cur=h;P,ses=H[h]
on('b');login();on('a')
state=lambda:json.loads(req('GET','/api/state'));peer=lambda:json.loads(req('GET','/api/peer'));post=lambda p,b=b'':req('POST','/api/'+p,b).decode()
def step(n,t=60):
    e=time.time()+t
    while time.time()<e:
        if peer()['step']==n:return True
        time.sleep(.3)
    print(peer());return False
def move(von,nach,ip):
    on(nach);post('peerend');post('peer?ip='+ip);ok=step(2);post('peerlogin',b'admin\ngeheim-123');ok=ok and step(5);v=peer()['vms'][0]
    if not ck(f'Umzug von {von} nach {nach} im Betrieb wird angeboten',ok and v['live']):print(v);sys.exit(1)
    t=time.time();print('      ',post(f"peerget?i={v['i']}&name={v['name']}&del=1&live=1"));last=None;stop=0
    while time.time()-t<800:
        x=peer()
        if (x['step'],x['st'])!=last:last=(x['step'],x['st']);print(f'       {time.time()-t:6.1f} s Schritt {last} {x["pct"]} %',flush=True)
        if x['st']==1 and not stop:stop=time.time()
        if not x['job']:break
        time.sleep(.2)
    print(f'       {time.time()-t:.0f} s, davon Pause höchstens {time.time()-(stop or t):.1f} s: {x["msg"]}');n=len(state()['vms']);ok='läuft hier weiter' in x['msg'] and n==1
    on(von);ok=ok and not state()['vms'];on(nach);return ck(f'umgezogen von {von} nach {nach}',ok)
CS='cat /sys/devices/system/clocksource/clocksource0/current_clocksource';UHR=back(CS,60).strip();ck('läuft vor dem Umzug',good())
if move('a','b','10.0.2.15') and ck('alles läuft weiter',good()) and move('b','a','10.0.2.17'):ck('alles läuft auch nach dem Rückweg weiter',good())
ck('keine Fehler im Kernelprotokoll, gleiche Uhr',sh('dmesg | grep -i -e "i/o error" -e "ata.*exception" -e "nobody cared" -e "tx unit hang" -e "call trace" -e "soft lockup" -e "rcu.*stall" -e "clocksource.*unstable" -e "time went backwards" | tail -n 5; echo ENDE; '+CS,rf'^ENDE\s+{UHR}\s') and UHR!='');print(last)
keys('exit\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());start();ck('danach normaler Start',user())
qa.kill();qb.kill();os.unlink(bdisk);print('Fehler:',bad);sys.exit(bad>0)
