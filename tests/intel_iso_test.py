"""Intel-Weg (Bochs) mit fremder ISO vom USB-Stick: Firmware, Bootloader und Ubuntu-Kernel in einer VM.
Aufruf mit einer ISO, die mit KV_ARGS=" cores=3" gebaut wurde: prüft dasselbe mit drei Prozessorkernen.
Mit KV_UEFI=1 in der Umgebung startet die VM über die UEFI-Firmware. Ihr Bild ist dann grafisch, deshalb zählt, dass sie eingetippte Befehle ausführt."""
from h import Q;import subprocess,socket,time,pyte,threading,sys,ctypes
import os;os.path.exists('/tmp/testos.iso.lock') and os.unlink('/tmp/testos.iso.lock')   # Rest eines abgebrochenen Bochs-Laufs
import random;PORT=random.randint(20000,30000)
subprocess.run(['rm','-f','/tmp/testos.iso'+'.lock']);q=Q.__new__(Q);q.n='bochs';q.p=subprocess.Popen(['bochs','-q','-f','bochsrc',f'com1: enabled=1, mode=socket-server, dev=localhost:{PORT}',*(['ata0-master: type=cdrom, path='+sys.argv[1]+', status=inserted','cpu: model=broadwell_ult, count=3, ips=150000000, reset_on_triple_fault=0'] if len(sys.argv)>1 else []),'usb_xhci: enabled=1, port1=disk:/tmp/testos.iso, options1="speed:high"','megs: 1536'],stdout=open('/tmp/bx/out','w'),stderr=subprocess.STDOUT,stdin=subprocess.PIPE,env={'BXSHARE':'/usr/share/bochs','PATH':'/usr/bin','HOME':'/tmp'},preexec_fn=lambda:ctypes.CDLL(None).prctl(1,9))
def vnc():                                       # Bochs startet erst mit einem VNC-Betrachter
    for _ in range(200):
        try:c=socket.create_connection(('localhost',5900));break
        except OSError:time.sleep(.1)
    c.recv(12);c.sendall(b'RFB 003.003\n');c.recv(4);c.sendall(b'\x01')
    while c.recv(65536):pass
threading.Thread(target=vnc,daemon=True).start()
def cont():                                      # „weiter“ für den Debugger, mehrfach, falls eine Eingabe verloren geht
    try:
        for _ in range(8):q.p.stdin.write(b'c\n');q.p.stdin.flush();time.sleep(1)
    except OSError:pass
threading.Thread(target=cont,daemon=True).start()
for i in range(200):
    try:q.ser=socket.create_connection(('localhost',PORT));break
    except OSError:time.sleep(.1)
else:print(open('/tmp/bx/out').read()[-1500:]);sys.exit(1)
q.scr=pyte.Screen(80,25);q.st=pyte.ByteStream(q.scr);q.raw=b'';q.lock=threading.Lock();threading.Thread(target=q.rd,daemon=True).start()
bad=0;UEFI=bool(os.environ.get('KV_UEFI'))
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True)
r=q.wait('N Neu',200);ck('Start auf Intel-CPU',r)
if not r:q.p.kill();sys.exit(1)
def new(n):q.send('n',.1);q.wait('abbrechen',9);q.send([b'\x08']*6+[c.encode() for c in n],.1);q.send('\r',.3);q.send([b'\x08']*4,.1);q.send('128\r',.1);return q.wait(n+' ist angelegt',10)
q.send('i');ck('ISO auf USB-Stick gefunden',q.wait('KVTESTOS +USB',20));q.send('\r',.2);q.wait('Fertig',10);q.send('\r');time.sleep(.5);q.send('\x1b');time.sleep(1)
q.send('n');q.wait('Gastsystem',9);q.send([b'\x1b[B']);time.sleep(.5);q.send('\r');time.sleep(.5);q.send('\r');time.sleep(.5);q.send([b'\x08']*5,.1);q.send('512\r',.1);time.sleep(.5);len(sys.argv)>1 and (q.send('\x082\r',.2),time.sleep(.5));q.send('\r');q.wait('Start mit',9);UEFI and (q.send([b'\x1b[B']),time.sleep(.5));q.send('\r');ck('VM angelegt',q.wait('ist angelegt',10));q.send('s',1);q.send('c')
if UEFI:
    time.sleep(20);q.send('\x1d');q.wait('N Neu',9);n=0;t=time.time()
    while n<5 and time.time()-t<700:                        # das Gastsystem ist fertig gestartet, sobald es dauerhaft ruht
        time.sleep(2);m=__import__('re').search(r'läuft +(\d+) %',q.text());n=n+1 if m and int(m[1])<6 else 0
        if not m:break
    print(f'{time.time()-t:.0f} s bis zur Ruhe');print(q.text());ck('Gastsystem mit UEFI gestartet',n==5);q.send('c');time.sleep(1);q.send('busybox poweroff -f\r',.2)
    ck('Befehl in der VM schaltet sie aus',q.wait('hat sich ausgeschaltet|\\(aus\\)|aus +0 %',60));print(q.text());q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
ck('Gast-Firmware startet',q.wait('SeaBIOS|GRUB|Installation',60));ck('Ubuntu-Kernel startet von der CD',q.wait('Installation von CD',150));time.sleep(2);print(q.text().strip())
q.send('echo $((6*7))-ok\r',.2);ck('Tastatur in der VM',q.wait('\n42-ok',20));q.send('busybox poweroff -f\r',.2);ck('fremdes System schaltet seine VM aus',q.wait('hat sich ausgeschaltet',40))
q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
