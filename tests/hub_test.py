"""Tastaturen und USB-Sticks hinter USB-Hubs. Braucht ein QEMU mit tests/qemu-hub.patch: Es kennt schnelle Hubs und lehnt Geräte ab, deren Angaben
ein echter Controller nicht annehmen würde.   Aufruf: hub_test.py langsam | schnell | super | wechsel   benötigt /tmp/fatt-16.img und /tmp/fatt-32.img (fat_test.py)"""
from h import Q;import sys,os,time,mmap,re,subprocess
os.environ['QEMU']=os.environ.get('QEMU_HUB','/tmp/qemu-hub');v=sys.argv[1];bad=0;disk=f'/tmp/hub-{v}.img';A=open('/tmp/apict.iso','rb').read()
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True);return ok
open(disk,'wb').truncate(2<<30);D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
q=Q('hub-i'+v,*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0')
for _ in range(12):q.key('down');time.sleep(.3)
q.key('up','ret');q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
# Beim Start gibt es noch keine Tastatur: Der Eintrag mit serieller Konsole wird zum Standard
im=f'{disk}@@{4096*512}';E={**os.environ,'MTOOLS_SKIP_CHECK':'1'};o=[l.split('::')[1] for l in subprocess.run(['mdir','-/','-b','-i',im,'::'],capture_output=True,text=True,env=E).stdout.split('\n') if l.lower().endswith('grub.cfg')]
for x in o:
    t=subprocess.run(['mtype','-i',im,'::'+x],capture_output=True,text=True,env=E).stdout;open(disk+'.cfg','w').write(re.sub('set default=\\S+','set default=1',t));subprocess.run(['mcopy','-o','-i',im,disk+'.cfg','::'+x],env=E,check=True)
hub=lambda p,s=1,i=None:['-device',f'usb-hub,bus=x.0,port={p},speed={s},ports=6'+(f',id={i}' if i else '')]
kbd=lambda p,u=1,i=None:['-device',f'usb-kbd,bus=x.0,port={p},usb_version={u}'+(f',id={i}' if i else '')]
def stick(p,f='16',i='s'):return ['-drive',f'file=/tmp/fatt-{f}.img,format=raw,if=none,id={i},readonly=on','-device',f'usb-storage,bus=x.0,port={p},drive={i},id=g{i}']
def start(*a):
    q=Q('hub-'+v,*D,'-device','qemu-xhci,id=x',*[y for x in a for y in x],'-machine','i8042=off');ck('Host startet',q.wait('N Neu',60));return q
def log(q):q.send('l');time.sleep(.7);t=q.text();q.send('\x1b');time.sleep(.5);return t
err=lambda q:open(q.d+'/err').read()
def usb(q,*w):t=log(q);m=[x for x in w if not re.search(x,t)];ck('erkannt: '+', '.join(w),not m) or print(t);return t
def tasten(q,n=''):                                 # Neue VM öffnen und einen Namen tippen, nur über USB
    q.key('n');ok=q.wait('Gastsystem',5);q.key('ret');time.sleep(.3);q.key(*['backspace']*8);q.key(*'hubtaste');ok=ok and q.wait('hubtaste',5);q.key('esc');time.sleep(.5);q.send('\x1b');time.sleep(.3);return ck('Tippen über den Hub'+n,ok)
def iso(q,n=''):
    q.send('i');ok=q.wait('KLEIN.ISO',30);q.send([b'\x1b[B']*9,.05);i=[l for l in q.text().split('\n') if 'Datei' in l or 'KLEIN' in l];q.send('\r');ok=ok and q.wait('Fertig',90);q.send('\r');time.sleep(1);q.send('\x1b');time.sleep(.5)
    with open(disk,'rb') as f:
        m=mmap.mmap(f.fileno(),0,prot=mmap.PROT_READ);o=m.find(A[32768:32768+2048]);ok=ok and o>=32768 and m[o-32768:o-32768+len(A)]==A
    return ck('ISO vom Stick hinter dem Hub ist Byte für Byte angekommen'+n,ok) or print(q.text())
sauber=lambda q:ck('Angaben für den Controller',not[l for l in err(q).split('\n') if l.startswith('HUBTEST:')]) or print(err(q))
if v=='langsam':
    q=start(hub(1),kbd('1.1'),hub('1.2'),hub('1.2.6'),stick('1.2.6.4'));usb(q,'Hub mit 6 Anschlüssen an Anschluss 5\\b','Tastatur an Anschluss 5.1\\b','Hub .*5\\.2\\b','Hub .*5\\.2\\.6\\b');tasten(q);iso(q);sauber(q);q.kill()
    q=start(hub(3),hub('3.1'),hub('3.1.1'),hub('3.1.1.1'),hub('3.1.1.1.1'),kbd('3.1.1.1.1.6'));usb(q,'Tastatur an Anschluss 7\\.1\\.1\\.1\\.1\\.6');tasten(q,', fünf Hubs hintereinander');sauber(q);q.kill()
if v=='schnell':
    q=start(hub(1,3),kbd('1.3'),stick('1.2'));t=usb(q,'Tastatur an Anschluss 5\\.3');tasten(q);iso(q);sauber(q);e=err(q);ck('Übersetzer für langsame Geräte',re.search(r'ok 1\.3 Tempo 1 TT \d+\.3',e) and re.search(r'ok 1\.2 Tempo 3 TT 0\.0',e));q.kill()
    q=start(hub(1,3),hub('1.4',3),hub('1.4.2',1),kbd('1.4.2.5'));usb(q,'Tastatur an Anschluss 5\\.4\\.2\\.5');tasten(q,', schnelle und langsame Hubs gemischt');sauber(q);e=err(q);ck('Übersetzer des nächsten schnellen Hubs',re.search(r'ok 1\.4\.2\.5 Tempo 1 TT \d+\.2',e));q.kill()
    q=start(hub(2,3),kbd('2.6',2));usb(q,'Tastatur an Anschluss 6\\.6');tasten(q,', schnelle Tastatur');sauber(q);q.kill()
if v=='super':
    q=start(hub(1,4),stick('1.1'),hub(2,3),kbd('2.1'));usb(q,'Hub .*an Anschluss 1\\b','Tastatur an Anschluss 6\\.1');iso(q);tasten(q);sauber(q);q.kill()
    q=start(hub(1,4),hub('1.6',4),stick('1.6.3'));usb(q,'Hub .*an Anschluss 1\\.6\\b');iso(q,', zwei Hubs');sauber(q);q.kill()
if v=='wechsel':
    q=start(hub(1,3,'h'),kbd(2,1,'reserve'));add=lambda *a:[q.cmd('device_add '+x[1]) for x in a]
    q.cmd('drive_add 0 file=/tmp/fatt-16.img,format=raw,if=none,id=s,readonly=on');S='usb-storage,bus=x.0,port=1.2,drive=s,id=gs';weg=lambda i:q.cmd('device_del '+i)
    def dazu():
        q.cmd('drive_add 0 file=/tmp/fatt-16.img,format=raw,if=none,id=s,readonly=on');q.cmd('device_add '+S)
    weg('reserve');add(kbd('1.1',1,'k'));time.sleep(2);dazu();time.sleep(2.5);usb(q,'Tastatur an Anschluss 5\\.1');tasten(q,', im Betrieb eingesteckt');iso(q,', im Betrieb eingesteckt')
    def da():q.send('i');time.sleep(3);t=[l for l in q.text().split('\n') if 'Datei ' in l];q.send('\x1b');time.sleep(.5);return t
    vor=da();weg('gs');time.sleep(1.5);nach=da();ck('abgezogener Stick verschwindet',len(vor)==1 and not nach) or print(vor,nach)
    dazu();time.sleep(2.5);usb(q,'wieder verbunden')
    for n in range(12):weg('k');time.sleep(1.2);add(kbd(f'1.{1+n%2*4}',1+n%2,'k'));time.sleep(1.6)
    tasten(q,', nach zwölfmal Umstecken');sauber(q)
    weg('h');time.sleep(2);add(hub(1,3,'h'));time.sleep(2);add(kbd('1.6',1,'k'));time.sleep(2.5);tasten(q,', nach Umstecken des ganzen Hubs');dazu();time.sleep(2.5);q.send('i');ck('Stick nach Umstecken des Hubs',q.wait('Datei',10));q.send('\x1b');sauber(q)
    for n in range(4):weg('h');time.sleep(.15*n);add(hub(1,3,'h'),kbd('1.3',1,'k'));time.sleep(1.5)
    time.sleep(3);tasten(q,', nach sehr schnellem Umstecken');sauber(q);ck('Host läuft',q.p.poll() is None and 'KernVisor' in q.text());q.kill()
os.unlink(disk);os.unlink(disk+'.cfg');print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
