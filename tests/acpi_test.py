"""ACPI: aktualisiert einen Host mit fertig installiertem Ubuntu (aus ubuntu_test.py) und prüft Ausschalten, Neustart und Host-Ende.
Aufruf: acpi_test.py <Datenträgerabbild> [host]   Mit „host“ läuft nur der letzte Teil auf einem schon aktualisierten Abbild.
  Das Abbild wird verändert, also eine Kopie verwenden."""
from h import Q;import os,ssl,sys,time,json,random,http.client,re,struct
P=random.randint(21000,29000);disk=sys.argv[1];bad=0;t00=time.time()
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'{n} ({time.time()-t00:.0f} s)',flush=True);return ok
D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
def menu(q,n):
    for _ in range(12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
PART=sys.argv[2:]==['host']
if not PART:
    q=Q('ac-i',*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',mem='3072');menu(q,2);q.wait('Willkommen',50);q.send('\r');q.wait('aktualisieren',5);q.send('a');ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen',60));q.kill()
q=Q('ac-r',*D,'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443','-device','e1000e,netdev=n',mem='3072');menu(q,1);q.wait(r'10\.0\.2\.15',60);ses=''
def req(m,p,b=None,to=60):
    global ses
    c=http.client.HTTPSConnection('127.0.0.1',P,timeout=to,context=ssl._create_unverified_context());c.request(m,p,b,{'X-KernVisor':'1','Cookie':ses});r=c.getresponse();d=r.read();h=r.getheader('Set-Cookie');ses=h.split(';')[0] if h else ses;c.close();return d
def login():
    for _ in range(20):
        try:req('POST','/api/login',b'geheim-123');return
        except OSError:time.sleep(1)
login()
NV=int(os.environ.get('KV_VCPU','1'))                    # Zahl der Prozessoren in der VM, dazu KV_SMP größer wählen
if NV>1:print(req('POST',f'/api/vm?op=vcpu&i=0&to={NV}',b'').decode())
src=open('ubuntu_test.py').read();exec(src[src.index('def look('):src.index('t0=time.time()')])
S=lambda:json.loads(req('GET','/api/state'))['vms'][0]
def see(p,t=150):
    e=time.time()+t
    while time.time()<e:
        x=look('/tmp/ac.png')
        if re.search(p,x):return True
        time.sleep(1.5)
    print(x);return False
def off(t=120):
    e=time.time()+t
    while time.time()<e:
        if S()['state']==0:return True
        time.sleep(1)
    print(look('/tmp/ac.png'));return False
def start():req('POST','/api/vm?op=start&i=0',b'')
def user():
    ok=see('ubuntu login:');time.sleep(1);keys('test\n');see('Password',30);keys('test\n');return ok and see(r'test@ubuntu:~\$',60)
if not PART:
    start();ck('Ubuntu startet mit ACPI',user())
    keys('clear\n');keys('sudo dmesg | grep -e ACPI -e acpi | cut -c1-79 | tail -n 23\n');see('password for',20);keys('test\n');time.sleep(6);print(look())
    keys('clear\n');keys('sudo dmesg | grep -i -e "acpi error" -e "acpi bios error" -e "firmware bug" | wc -l\n');ck('keine ACPI-Fehler im Kernelprotokoll',see(r'\n0\n',20))
    keys('clear\n');keys('cat /proc/interrupts | cut -c1-70 | head -n 14\n');ck('Einschalter-Interrupt 9 ist belegt',see(r' 9:.*acpi',20));print(look());ck('Netzwerk aktiv',keys('ip -4 -br addr\n') or see(r'10\.0\.2\.1[67]',20))
    keys('sudo poweroff\n');ck('„poweroff“ schaltet die VM aus',off())
    start();ck('nächster Start',user());keys('sudo reboot\n');see('password for',9);keys('test\n');time.sleep(8);ck('„reboot“ startet neu',user())
    r=req('POST','/api/vm?op=down&i=0',b'');ck('Browser: Herunterfahren angenommen',r==b'{"text":""}' and S()['down']==1);ck('Ubuntu fährt über den Einschalter herunter',off())
    start();see('SeaBIOS|GRUB|Loading|<Grafik',20);r=json.loads(req('POST','/api/vm?op=down&i=0',b''));ck('vor dem Systemstart kommt ein Hinweis','noch nicht bereit' in r['text'])
else:start()
ck('Start vor Host-Neustart',user());req('POST','/api/host?op=reboot',b'');t=time.time()
try:
    while time.time()-t<100:req('GET','/api/state',to=3);time.sleep(.5)
except Exception:pass
dt=time.time()-t;ck(f'Host wartet auf Ubuntu und startet dann neu ({dt:.0f} s)',3<dt<85);menu(q,1);q.wait(r'10\.0\.2\.15',60);login();start();user()
def count(cmd):                                  # Zahl, die ein Befehl als root ausgibt
    keys('clear\n');time.sleep(1);keys(f'echo test | sudo -S sh -c "{cmd}" > n 2> m; echo; echo N=; cat n; echo OK\n');p=r'\nN=\n(\d+)\nOK';see(p,60);m=re.search(p,look('/tmp/ac.png'));return int(m[1]) if m else -1
ck('Protokoll in Ubuntu: Einschalter einmal gedrückt',count("journalctl -b -1 | grep -c 'Power key pressed'")==1)
ck('Protokoll in Ubuntu: Ausschalten erreicht',count("journalctl -b -1 | grep -ci 'Reached target Power-Off'")==1)
ck('Dateisystem brauchte keine Reparatur',count("journalctl -k -b | grep -ci -e 'recovery complete' -e 'recovering journal' -e 'orphan'")==0)
keys('clear\n');keys('sudo journalctl -k -b | grep -i -e ext4 -e orphan | cut -c1-79\n');time.sleep(8);print(look('/tmp/ac.png'))
q.kill();print('Fehler:',bad);sys.exit(bad>0)
