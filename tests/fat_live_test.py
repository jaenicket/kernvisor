"""Probebetrieb ohne Installation: eine VM startet direkt von einer zerstückelten ISO-Datei auf dem USB-Stick.
Aufruf: fat_live_test.py [Stick-Abbild]   (Vorgabe: das FAT32-Abbild aus fat_test.py, benötigt /tmp/bochs.iso, siehe README)"""
from h import Q;import sys,time
f=(sys.argv+['/tmp/fatt-32.img'])[1];bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
q=Q('fatl','-drive','file=/tmp/bochs.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0','-device','qemu-xhci','-drive',f'file={f},format=raw,if=none,id=u,readonly=on','-device','usb-storage,drive=u')
ck('Start',q.wait('N Neu',60));q.send('i');ck('ISO-Datei gefunden',q.wait(r'iso +Datei',20));q.send([b'\x1b[B']);time.sleep(.5);q.send('\r',.2);ck('ausgewählt',q.wait('Fertig',10));q.send('\r');time.sleep(.5);q.send('\x1b');time.sleep(1)
q.send('n');q.wait('Gastsystem',9);q.send([b'\x1b[B']);time.sleep(.5);q.send('\r');time.sleep(.5);q.send('\r');time.sleep(.5);q.send([b'\x08']*5,.1);q.send('512\r',.1);time.sleep(.5);q.send('\r');q.wait('Start mit',9);q.send('\r');ck('VM angelegt',q.wait('ist angelegt',10));q.send('s',1);q.send('c')
ck('Kernel startet von der ISO-Datei',q.wait('Installation von CD',150));q.send('echo $((6*7))-ok\r',.2);ck('Eingabe',q.wait('\n42-ok',20))
import hashlib;b=open('/tmp/testos.iso','rb').read();q.send(f'clear; head -c {len(b)} /dev/sr0 | md5sum; echo EN""DE\r',.05);q.wait('ENDE',90);ck('Inhalt der CD stimmt Byte für Byte',hashlib.md5(b).hexdigest() in q.text()) or print(q.text())
q.kill();print('Fehler:',bad);sys.exit(bad>0)
