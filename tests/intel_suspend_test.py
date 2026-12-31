"""Anhalten und Fortsetzen auf dem Intel-Weg (VT-x) im Emulator Bochs, auch über einen Neustart des Hosts. Der Datenspeicher liegt auf einem USB-Datenträger.
Aufruf: intel_suspend_test.py <ISO>   Die ISO entsteht mit KV_DEFAULT=3, KV_ARGS=" cores=2 usbstore" und „mode=run“ statt „mode=live“ in mkimage.py."""
from h import Q;import subprocess,socket,time,pyte,threading,sys,ctypes,random,os,re
disk='/tmp/bochs-store.img';bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
# Datenspeicher in QEMU anlegen
open(disk,'wb').truncate(700<<20);D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
q=Q('bi',*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0')
for _ in range(12):q.key('down');time.sleep(.3)
q.key('up','ret');q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
def bochs():
    for f in(disk,sys.argv[1]):subprocess.run(['rm','-f',f+'.lock'])
    PORT=random.randint(20000,30000);q=Q.__new__(Q);q.n='bochs'
    q.p=subprocess.Popen(['bochs','-q','-f','bochsrc',f'com1: enabled=1, mode=socket-server, dev=localhost:{PORT}','ata0-master: type=cdrom, path='+sys.argv[1]+', status=inserted','cpu: model=broadwell_ult, count=2, ips=150000000, reset_on_triple_fault=0',f'usb_xhci: enabled=1, port1=disk:{disk}, options1="speed:high"'],
        stdout=open('/tmp/bx/out','w'),stderr=subprocess.STDOUT,stdin=subprocess.PIPE,env={'BXSHARE':'/usr/share/bochs','PATH':'/usr/bin','HOME':'/tmp'},preexec_fn=lambda:ctypes.CDLL(None).prctl(1,9))
    def vnc():
        for _ in range(200):
            try:c=socket.create_connection(('localhost',5900));break
            except OSError:time.sleep(.1)
        try:
            c.recv(12);c.sendall(b'RFB 003.003\n');c.recv(4);c.sendall(b'\x01')
            while c.recv(65536):pass
        except OSError:pass
    def cont():
        try:
            for _ in range(8):q.p.stdin.write(b'c\n');q.p.stdin.flush();time.sleep(1)
        except OSError:pass
    threading.Thread(target=vnc,daemon=True).start();threading.Thread(target=cont,daemon=True).start()
    for i in range(200):
        try:q.ser=socket.create_connection(('localhost',PORT));break
        except OSError:time.sleep(.1)
    else:print(open('/tmp/bx/out').read()[-1500:]);sys.exit(1)
    q.scr=pyte.Screen(80,25);q.st=pyte.ByteStream(q.scr);q.raw=b'';q.lock=threading.Lock();threading.Thread(target=q.rd,daemon=True).start();return q
q=bochs();ok=q.wait('N Neu',200);print(q.text());ck('Start auf Intel-CPU mit Datenspeicher',ok and 'Datenspeicher   keiner' not in q.text())
q.send('n',.1);q.wait('Gastsystem',9);q.send('\r');time.sleep(.5);q.send([b'\x08']*6+[c.encode() for c in 'eins'],.1);q.send('\r',.3);q.send([b'\x08']*4,.1);q.send('64\r',.1);time.sleep(.3);q.send([b'\x08']*4,.1);q.send('32\r',.1);ck('VM angelegt',q.wait('ist angelegt',30))
q.send('s',.5);q.wait('eins +läuft',60);time.sleep(1);q.send('c');ck('Linux läuft unter VT-x',q.wait('Start Nr. 1[^0-9]',120));time.sleep(2)
q.send('G=geheim-$((40+2)); (n=0; while usleep 100000; do n=$((n+1)); echo $n > /tmp/z; done) & true\r',.05);time.sleep(4);k=0
def good():
    global k;k+=1;q.send(f'clear; a=$(cat /tmp/z); sleep 3; b=$(cat /tmp/z); echo $G; [ $b -gt $((a+5)) ] && echo T{k}T $((b-a)); date > /root/d; sync; cat /root/d\r',.05);ok=q.wait(f'(?m)^geheim-42\\s+^T{k}T \\d+[\\s\\S]*UTC',60);print(q.text().strip()[-300:]);return ok
def hold():q.send('\x1d');q.wait('Prozessor',9);q.send('x');q.wait('F = anhalten',9);q.send('f');return q.wait('eins +angehalten',120)
def cont():q.send('s',.3);ok=q.wait('eins +läuft',120);q.send('c');q.wait('Konsole: eins',9);time.sleep(1);return ok
ck('Arbeit im Hintergrund',good());ck('angehalten',hold());ck('fortgesetzt',cont());ck('alles läuft weiter',good())
ck('noch einmal angehalten',hold());q.p.kill();q.p.wait();time.sleep(1);q=bochs();ck('Neustart des Hosts',q.wait('eins +angehalten',200));ck('auf dem neu gestarteten Host fortgesetzt',cont());ck('alles läuft weiter',good())
q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
