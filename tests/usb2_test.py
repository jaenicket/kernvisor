"""Tastaturen, Sticks und Hubs an älteren USB-Controllern (EHCI, UHCI, OHCI).   Aufruf: usb2_test.py uhci | ohci | ehci | ich9
Braucht wie hub_test.py ein QEMU mit tests/qemu-hub.patch sowie /tmp/fatt-16.img und /tmp/apict.iso. ich9: EHCI mit drei Begleitern wie auf Mainboards um 2010"""
from h import Q;import sys,os,time,mmap,re,subprocess
os.environ['QEMU']=os.environ.get('QEMU_HUB','/tmp/qemu-hub');v=sys.argv[1];bad=0;disk=f'/tmp/usb2-{v}.img';A=open('/tmp/apict.iso','rb').read()
C={'uhci':['piix3-usb-uhci,id=x'],'ohci':['pci-ohci,id=x,num-ports=4'],'ehci':['usb-ehci,id=x'],
 'ich9':['ich9-usb-ehci1,id=x,addr=1d.7,multifunction=on']+[f'ich9-usb-uhci{i+1},masterbus=x.0,firstport={2*i},addr=1d.{i}'+(',multifunction=on' if not i else '') for i in range(3)]}[v]
C=[y for c in C for y in('-device',c)];hs=v in('ehci','ich9');fs=v!='ehci'
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True);return ok
open(disk,'wb').truncate(2<<30);D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
q=Q('u2-i'+v,*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0')
for _ in range(12):q.key('down');time.sleep(.3)
q.key('up','ret');q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
im=f'{disk}@@{4096*512}';E={**os.environ,'MTOOLS_SKIP_CHECK':'1'};o=[l.split('::')[1] for l in subprocess.run(['mdir','-/','-b','-i',im,'::'],capture_output=True,text=True,env=E).stdout.split('\n') if l.lower().endswith('grub.cfg')]
for x in o:
    t=subprocess.run(['mtype','-i',im,'::'+x],capture_output=True,text=True,env=E).stdout;open(disk+'.cfg','w').write(re.sub('set default=\\S+','set default=1',t));subprocess.run(['mcopy','-o','-i',im,disk+'.cfg','::'+x],env=E,check=True)
hub=lambda p,s=1,i=None:['-device',f'usb-hub,bus=x.0,port={p},speed={s},ports=6'+(f',id={i}' if i else '')]
kbd=lambda p,u=1,i=None:['-device',f'usb-kbd,bus=x.0,port={p},usb_version={u}'+(f',id={i}' if i else '')]
stick=lambda p:['-drive','file=/tmp/fatt-16.img,format=raw,if=none,id=s,readonly=on','-device',f'usb-storage,bus=x.0,port={p},drive=s,id=gs']
def start(*a):
    q=Q('u2-'+v,*D,*C,*[y for x in a for y in x],'-machine','i8042=off');ck('Host startet',q.wait('N Neu',60));return q
def log(q):q.send('l');time.sleep(.7);t=q.text();q.send('\x1b');time.sleep(.5);return t
def usb(q,*w):t=log(q);m=[x for x in w if not re.search(x,t)];ck('erkannt: '+', '.join(w),not m) or print(t);return t
def tasten(q,n=''):
    q.key('n');ok=q.wait('Gastsystem',5);q.key('ret');time.sleep(.3);q.key(*['backspace']*8);q.key(*'hubtaste');ok=ok and q.wait('hubtaste',5);q.key('esc');time.sleep(.5);q.send('\x1b');time.sleep(.3);return ck('Tippen'+n,ok)
def iso(q,n=''):
    q.send('i');ok=q.wait('KLEIN.ISO',30);q.send([b'\x1b[B']*9,.05);t0=time.time();q.send('\r');ok=ok and q.wait('Fertig',200);dt=time.time()-t0;q.send('\r');time.sleep(1);q.send('\x1b');time.sleep(.5)
    with open(disk,'rb') as f:
        m=mmap.mmap(f.fileno(),0,prot=mmap.PROT_READ);o=m.find(A[32768:32768+2048]);ok=ok and o>=32768 and m[o-32768:o-32768+len(A)]==A
    return ck(f'ISO vom Stick ist Byte für Byte angekommen{n} ({dt:.0f} s)',ok) or print(q.text())
q=start(stick(1),kbd(2,2 if v=='ehci' else 1));usb(q,{'uhci':'UHCI','ohci':'OHCI','ehci':'EHCI','ich9':'EHCI'}[v]+'-Controller','USB-Speicher|QEMU','Tastatur an Anschluss 2\\b');tasten(q);iso(q);q.kill()
s=3 if hs else 1
q=start(hub(1,s),hub('1.2',s),kbd('1.1'),kbd('1.2.6',2 if hs else 1),stick('1.2.4'));usb(q,'Hub mit 6 Anschlüssen an Anschluss 1\\b','Hub .*1\\.2\\b','Tastatur an Anschluss 1\\.1\\b','Tastatur an Anschluss 1\\.2\\.6');tasten(q,' über zwei Hubs');iso(q,', zwei Hubs');q.kill()
if v=='ich9':                                      # langsamer Hub und Tastatur beim Begleiter, Stick gleichzeitig am schnellen Controller
    q=start(hub(1),kbd('1.3'),stick(4));usb(q,'UHCI-Controller','Hub .*an Anschluss 1\\b','Tastatur an Anschluss 1\\.3');tasten(q,' am Hub des Begleiters');iso(q,', schneller Anschluss daneben');q.kill()
# Umstecken im Betrieb
q=start(hub(1,s,'h'),kbd(2,2 if v=='ehci' else 1,'r'));add=lambda *a:[q.cmd('device_add '+x[1]) for x in a];weg=lambda i:q.cmd('device_del '+i);U=2 if hs else 1
def dazu(p):q.cmd('drive_add 0 file=/tmp/fatt-16.img,format=raw,if=none,id=s,readonly=on');q.cmd(f'device_add usb-storage,bus=x.0,port={p},drive=s,id=gs')
weg('r');time.sleep(1);add(kbd('1.1',1,'k'));time.sleep(2);dazu('1.2');time.sleep(2.5);tasten(q,', im Betrieb eingesteckt');iso(q,', im Betrieb eingesteckt')
def da():q.send('i');time.sleep(3);t=[l for l in q.text().split('\n') if 'Datei ' in l];q.send('\x1b');time.sleep(.5);return t
vor=da();weg('gs');time.sleep(1.5);nach=da();ck('abgezogener Stick verschwindet',len(vor)==1 and not nach) or print(vor,nach)
dazu(2);time.sleep(3);usb(q,'wieder verbunden')
for n in range(8):weg('k');time.sleep(1.2);add(kbd(f'1.{1+n%2*4}',1+(n%2 and hs),'k'));time.sleep(1.6)
tasten(q,', nach achtmal Umstecken');weg('h');time.sleep(2);add(hub(1,s,'h'));time.sleep(2);add(kbd('1.6',1,'k'));time.sleep(2.5);tasten(q,', nach Umstecken des ganzen Hubs')
for n in range(4):weg('h');time.sleep(.15*n);add(hub(1,s,'h'),kbd('1.3',1,'k'));time.sleep(1.5)
time.sleep(3);tasten(q,', nach sehr schnellem Umstecken')
if v=='ich9':
    for n in range(3):weg('h');weg('k');time.sleep(1.2);add(kbd(1,2,'k'));time.sleep(2);tasten(q,', schnell am selben Anschluss');weg('k');time.sleep(1.2);add(kbd(1,1,'k'));time.sleep(2);tasten(q,', langsam am selben Anschluss')
ck('Host läuft',q.p.poll() is None and 'KernVisor' in q.text());q.kill()
os.unlink(disk);os.unlink(disk+'.cfg');print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
