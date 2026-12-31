"""Arbeitsspeicher einer laufenden VM Runde für Runde kopieren, anhalten, vergleichen: Danach muss jedes Byte übereinstimmen (Grundlage für den Umzug im Betrieb).
Aufruf: trk_test.py <amd|intel> <ISO>   Die ISO entsteht mit KV_DEFAULT=3 und KV_ARGS=" cores=2 trktest"."""
import sys,re,time
w,iso=sys.argv[1:3]
if w=='intel':
    sys.argv=['x',iso];s=open('intel_test.py').read();exec(s[:s.index("def new(")].replace('count=3','count=2'))
else:
    from h import Q
    q=Q('trk','-drive',f'file={iso},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',smp=2);bad=0;q.wait('N Neu',90)
    def ck(n,ok):
        global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True)
q.send('n',.1);q.wait('Gastsystem',9);q.send('\r');time.sleep(.5);q.send([b'\x08']*6+[c.encode() for c in 'eins'],.1);q.send('\r',.3);q.send([b'\x08']*4,.1);q.send('80\r',.1);ck('VM angelegt',q.wait('eins ist angelegt',10))
q.send('s',.5);q.send('c');ck('Linux läuft',q.wait('Maschine "eins"',120));time.sleep(1)
Z='abcdefghijklmnopqrstuvwxyz0123456789 (while :; do; md5sum -c /tmp/y || echo x >> /tmp/s'      # auch während die VM kurz stillsteht, kommt jedes getippte Zeichen an
if w=='amd':
    q.send('stty -echo; cat > /tmp/a\r',.1);time.sleep(1);e=time.time()+40;k=0
    while time.time()<e:q.send(Z+'\r',.01);k+=1
    time.sleep(1);q.send('\x04');time.sleep(1);q.send(f'stty echo; clear; echo $((40+2))-zeilen $(grep -cxF "{Z}" /tmp/a) $(wc -l < /tmp/a)\r',.1);ck(f'{k*(len(Z)+1)} getippte Zeichen vollständig angekommen',q.wait(rf'42-zeilen {k} {k}\b',20))
q.send('(while :; do dd if=/dev/urandom of=/tmp/x bs=1k count='+('500' if w=='intel' else '3000')+'; md5sum /tmp/x > /tmp/y; md5sum -c /tmp/y || echo x >> /tmp/schlecht; echo >> /tmp/n; done) >/dev/null 2>&1 &\r',.05);time.sleep(1 if w=='amd' else 20);q.send('\x1d');q.wait('Prozessor',90);z=[]
for _ in range(110):                               # das Protokoll zeigt den Stand beim Öffnen
    q.send('l');time.sleep(1.5);z=re.findall(r'Speicherprüfung (\d+): (\d+) Runden, (\d+) Stücke, (\d+) Abw',q.text());q.send('\x1b');time.sleep(3)
    if z and int(z[-1][0])>=8:break
print('      ',z);q.wait('Prozessor',9)
ck('acht Prüfungen ohne Abweichung',len(z)>1 and int(z[-1][0])>=8 and all(x[3]=='0' for x in z));ck('es hat sich dabei etwas geändert',bool(z) and len({x[2] for x in z})>1)
q.send('c');q.wait('Konsole: eins',9);q.send('clear; ls /tmp; echo $((40+2))-ok $(wc -l < /tmp/n)\r',.1);ck('VM rechnet weiter und fehlerfrei',q.wait(r'42-ok \d+',30 if w=='amd' else 240) and any('schlecht' not in q.text() or time.sleep(1) for _ in range(60)));print(q.text().strip()[-200:])   # der Bildschirm wird von oben neu gezeichnet, die alte Befehlszeile steht noch einen Moment da
q.p.kill();print('Fehler:',bad);sys.exit(bad>0)
