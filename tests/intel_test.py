"""Prüft den Intel-Weg (VT-x/EPT) im Emulator Bochs: Probebetrieb, VM starten, rechnen, neu starten.
Aufruf mit einer ISO, die mit KV_ARGS=" cores=3" gebaut wurde: prüft dasselbe mit drei Prozessorkernen."""
from h import Q;import subprocess,socket,time,pyte,threading,sys,ctypes
import random;PORT=random.randint(20000,30000)
q=Q.__new__(Q);q.n='bochs';q.p=subprocess.Popen(['bochs','-q','-f','bochsrc',f'com1: enabled=1, mode=socket-server, dev=localhost:{PORT}',*(['ata0-master: type=cdrom, path='+sys.argv[1]+', status=inserted','cpu: model=broadwell_ult, count=3, ips=150000000, reset_on_triple_fault=0'] if len(sys.argv)>1 else [])],stdout=open('/tmp/bx/out','w'),stderr=subprocess.STDOUT,stdin=subprocess.PIPE,env={'BXSHARE':'/usr/share/bochs','PATH':'/usr/bin','HOME':'/tmp'},preexec_fn=lambda:ctypes.CDLL(None).prctl(1,9))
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
bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True)
r=q.wait('N Neu',200);ck('Start auf Intel-CPU',r)
if not r:q.p.kill();sys.exit(1)
def new(n):q.send('n',.1);q.wait('Gastsystem',9);q.send('\r');time.sleep(.5);q.send([b'\x08']*6+[c.encode() for c in n],.1);q.send('\r',.3);q.send([b'\x08']*4,.1);q.send('128\r',.1);return q.wait(n+' ist angelegt',10)
ck('VM angelegt',new('eins'));q.send('s',.5);q.send('c');ck('Linux läuft unter VT-x',q.wait('Maschine "eins"',90))
q.send('echo $((6*7))-ok; uname -r\r',.1);ck('Eingabe und Ausgabe',q.wait('\n42-ok',20));print(q.text());q.send('\x1d')
q.wait('Prozessor',9);ck('zweite VM',new('zwei'));q.send('s',.5);q.send('c');ck('zweite VM läuft parallel',q.wait('Maschine "zwei"',90))
q.send('ifconfig eth0 10.1.1.2 netmask 255.255.255.0\r',.1);time.sleep(1);q.send('\x1d');q.wait('Prozessor',9);q.send([b'\x1b[A']);time.sleep(1);q.send('c');q.wait('Konsole: eins',9)
q.send('ifconfig eth0 10.1.1.1 netmask 255.255.255.0; ping -c 3 10.1.1.2\r',.1);ck('VM zu VM über den Switch',q.wait('3 packets received',40));q.send('\x1d');q.wait('Prozessor',9);q.send([b'\x1b[B']);time.sleep(1);q.send('c');q.wait('Konsole: zwei',9);q.send('clear\r',.1)
q.send('reboot\r',.1);time.sleep(3);ck('Neustart der VM',q.wait('Maschine "zwei"[^#]*#\\s*$',90));q.send('poweroff\r',.1);ck('poweroff',q.wait(r'\(aus\)',30));q.send('\x1d');q.wait('Prozessor',9);q.send([b'\x1b[A']);time.sleep(1);q.send('x');q.wait('H = herunterfahren',9);q.send('h');ck('Herunterfahren über die Taste X',q.wait('eins +aus',60))
q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
