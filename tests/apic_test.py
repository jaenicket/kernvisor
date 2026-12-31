"""Startet das kleine Testsystem aus apicguest/ in einer VM: APIC, Interrupt-Sperren, Zeitgeber, Gerätebefehle.
Aufruf: apic_test.py <amd|intel> <Live-ISO mit serieller Konsole> <Test-ISO> [Prozessoren der VM]"""
from h import Q;import subprocess,socket,time,pyte,threading,sys,ctypes,random
import os
w,live,iso=sys.argv[1:4];nv=int((sys.argv+[1])[4]) if len(sys.argv)>4 else 1;PORT=random.randint(20000,30000)
if w=='amd':q=Q('apic','-drive',f'file={live},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0','-drive',f'file={iso},format=raw,if=none,id=u','-device','qemu-xhci','-device','usb-storage,drive=u',smp=nv+(nv>1))
else:
    subprocess.run(['rm','-f',iso+'.lock']);q=Q.__new__(Q);q.n='bochs';q.p=subprocess.Popen(['bochs','-q','-f','bochsrc',f'com1: enabled=1, mode=socket-server, dev=localhost:{PORT}',f'usb_xhci: enabled=1, port1=disk:{iso}, options1="speed:high"',f'ata0-master: type=cdrom, path={live}, status=inserted','megs: 1536',f'cpu: model=broadwell_ult, count={nv+(nv>1)}, ips=150000000, reset_on_triple_fault=0'],
        stdout=open('/tmp/bx/out','w'),stderr=subprocess.STDOUT,stdin=subprocess.PIPE,env={'BXSHARE':'/usr/share/bochs','PATH':'/usr/bin','HOME':'/tmp'},preexec_fn=lambda:ctypes.CDLL(None).prctl(1,9))
    def vnc():                                       # Bochs startet erst mit einem VNC-Betrachter
        for _ in range(200):
            try:c=socket.create_connection(('localhost',5900));break
            except OSError:time.sleep(.1)
        c.recv(12);c.sendall(b'RFB 003.003\n');c.recv(4);c.sendall(b'\x01')
        while c.recv(65536):pass
    threading.Thread(target=vnc,daemon=True).start()
    def cont():                                  # „weiter“ für den Debugger, mehrfach, falls eine Eingabe verloren geht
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
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
ck('Host startet',q.wait('N Neu',200));q.send('i');q.wait('APICTEST +USB',20);q.send('\r',.2);q.wait('Fertig',10);q.send('\r');time.sleep(.5);q.send('\x1b');time.sleep(1)
q.send('n');q.wait('Gastsystem',9);q.send([b'\x1b[B']);time.sleep(.5);q.send('\r');time.sleep(.5);q.send('\r');time.sleep(.5);q.send([b'\x08']*5,.1);q.send('128\r',.1);nv>1 and (time.sleep(.5),q.send(f'\x08{nv}\r',.2));q.wait('virtio: schnell',9);q.send('\r');q.wait('Start mit',9);q.send('\r');ck('VM angelegt',q.wait('ist angelegt',10));q.send('s',1);q.send('c')
r=q.wait('ERGEBNIS',200);print(q.text().rstrip());ck('alle Prüfungen im Gast','ALLES IN ORDNUNG' in q.text());q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
