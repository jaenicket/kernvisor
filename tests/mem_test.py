"""VM mit mehr als 3 GB Arbeitsspeicher: mitgeliefertes Linux im Probebetrieb, jede Seite oberhalb von 4 GB behält ihren Inhalt.
Aufruf: mem_test.py amd   (benötigt /tmp/bochs.iso, siehe README)
        mem_test.py intel <ISO>   Bochs selbst hat höchstens 3 GB. Deshalb eine Serien-ISO bauen, in der vm.c nur 256 statt 1536 Rahmen
        unterhalb von 4 GB anlegt, dann liegt auch bei kleinen VMs ein Teil oberhalb."""
import sys,re,time
amd=sys.argv[1]=='amd'
if amd:
    from h import Q;bad=0
    def ck(n,ok):
        global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
    q=Q('mem','-drive','file=/tmp/bochs.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',mem='7168')
    if not ck('Start',q.wait('N Neu',60)):print(q.text());q.kill();sys.exit(1)
else:
    s=open('intel_test.py').read();s=s[:s.index("def new(")].replace("sys.argv[1]","sys.argv[2]").replace("len(sys.argv)","1")
    s=s.replace("'bochsrc',","'bochsrc','memory: guest=1536, host=1536','ata0-master: type=cdrom, path='+sys.argv[2]+', status=inserted',");exec(s)
MB=4608 if amd else 1200
q.send('n',.1);q.wait('Gastsystem',9);q.send('\r');time.sleep(.5);q.send([b'\x08']*6+[c.encode() for c in 'gross'],.1);q.send('\r',.3);q.send([b'\x08']*5,.1);q.send(f'{MB}\r',.1)
if not ck('VM mit großem Arbeitsspeicher angelegt',q.wait('gross ist angelegt',20)):print(q.text())
q.send('s',.5);q.send('c');ck('Linux startet',q.wait('Maschine "gross"',150))
q.send('clear; free -m; cat /proc/iomem | grep -i "system ram"\r',.05);time.sleep(6);r=q.text();print(r);m=re.search(r'Mem: +(\d+)',r);ck('Arbeitsspeicher vollständig sichtbar',m and int(m[1])>MB-250)
n=3600 if amd else 700                              # Linux vergibt zuerst den Speicher oberhalb von 4 GB
q.send('clear; mkdir -p /t; mount -t tmpfs -o size=4000m t /t; head -c 1048560 /dev/urandom > /t/r\r',.05);time.sleep(3)
# jedes Megabyte endet mit seiner eigenen Nummer, danach werden alle Nummern zurückgelesen
q.send(f'k=0; while [ $k -lt {n} ]; do cat /t/r; printf %015d\\\\n $k; k=$((k+1)); done > /t/f; free -m; echo GE""SCHRIEBEN\r',.03);t=time.time();ck(f'{n} MB geschrieben',q.wait('GESCHRIEBEN',250));print(f'       {time.time()-t:.0f} s')
q.send(f'clear; e=0; k=0; while [ $k -lt {n} ]; do [ "$(dd if=/t/f bs=16 skip=$((k*65536+65535)) count=1 2>/dev/null)" = $(printf %015d $k) ] || e=$((e+1)); k=$((k+1)); done; echo FAL""SCH=$e.\r',.03);t=time.time();r=q.wait(r'FALSCH=\d+\.',280);print(f'       {time.time()-t:.0f} s');ck('jedes Megabyte behält seinen Inhalt',r and 'FALSCH=0.' in q.text()) or print(q.text())
q.send('clear; reboot\r',.1);time.sleep(3);ck('Neustart der VM',q.wait('Maschine "gross"[^#]*#\\s*$',150));q.send('poweroff\r',.1);ck('Ausschalten',q.wait(r'\(aus\)',60))
q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
