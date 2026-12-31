"""Ältere USB-Controller im Emulator Bochs, dessen Nachbildung unabhängig von QEMU ist.   Aufruf: usb_bochs_test.py uhci | ohci | ehci | xhci /tmp/bochs.iso
Die ISO ist mit KV_DEFAULT=3 gebaut (siehe intel_test.py). Stick: /tmp/fatt-16.img"""
from h import Q;import subprocess,socket,time,pyte,threading,sys,random,struct,shutil,re,os
v=sys.argv[1];iso=(sys.argv+['/tmp/bochs.iso'])[2];d=f'/tmp/bx-usb-{v}';os.makedirs(d,exist_ok=True);PORT=random.randint(20000,30000);bad=0;shutil.copy('/tmp/fatt-16.img',f'{d}/stick.img');[os.unlink(f'{d}/{x}') for x in os.listdir(d) if x.endswith('.lock')]
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True);return ok
stick='path:%s/stick.img, speed:'%d;pci=lambda x:'pci: enabled=1, chipset=i440fx, slot1=usb_'+x      # uhci: beides gibt EHCI an seine Begleiter ab. Vom eigenen UHCI startet das BIOS dort nicht
A={'uhci':[pci('ehci'),f'usb_ehci: enabled=1, port1=keyboard, options1="speed:low", port3=disk, options3="{stick}full"'],
 'ohci':[pci('ohci'),f'usb_ohci: enabled=1, port1=keyboard, port2=disk, options2="{stick}full"'],
 'xhci':[pci('xhci'),f'usb_xhci: enabled=1, port1=disk, options1="{stick}super", port3=keyboard'],
 'ehci':[pci('ehci'),f'usb_ehci: enabled=1, port1=keyboard, options1="speed:low", port2=disk, options2="{stick}high"']}[v]
cfg=[l for l in open(os.environ.get('KV_BOCHSRC','bochsrc')).read().split('\n') if not l.startswith(('log','ata0','panic'))]+[f'ata0-master: type=cdrom, path={iso}, status=inserted',f'log: {d}/log','panic: action=fatal','info: action=report',f'com1: enabled=1, mode=socket-server, dev=localhost:{PORT}']+A
open(f'{d}/rc','w').write('\n'.join(cfg)+'\n')
q=Q.__new__(Q);q.n='bochs-'+v;q.p=subprocess.Popen(['bochs','-q','-f',f'{d}/rc'],stdout=open(f'{d}/out','w'),stderr=subprocess.STDOUT,stdin=subprocess.PIPE);sock=[]
def vnc():
    for _ in range(200):
        try:c=socket.create_connection(('localhost',5900));break
        except OSError:time.sleep(.1)
    c.recv(12);c.sendall(b'RFB 003.003\n');c.recv(4);c.sendall(b'\x01');sock.append(c)
    while c.recv(65536):pass
threading.Thread(target=vnc,daemon=True).start()
def cont():
    try:
        for _ in range(8):q.p.stdin.write(b'c\n');q.p.stdin.flush();time.sleep(1)
    except OSError:pass
threading.Thread(target=cont,daemon=True).start()
for i in range(200):
    try:q.ser=socket.create_connection(('localhost',PORT));break
    except OSError:time.sleep(.1)
else:print(open(f'{d}/out').read()[-1500:]);sys.exit(1)
q.scr=pyte.Screen(80,25);q.st=pyte.ByteStream(q.scr);q.raw=b'';q.lock=threading.Lock();threading.Thread(target=q.rd,daemon=True).start()
def key(s):                                       # Die Uhr in Bochs läuft teils viel schneller als die echte, eine Taste kann sich deshalb wiederholen
    for k in s:
        for dn in(1,0):sock[0].sendall(struct.pack('>BBHI',4,dn,0,ord(k)));time.sleep(.02 if dn else .3)
ck('Start',q.wait('N Neu',100));q.send('l');time.sleep(2);t=q.text();os.environ.get('KV_LOG') and print(t);q.send('\x1b');time.sleep(1)
ck('Controller',v.upper()+'-Controller' in t.replace('xHCI','XHCI'));ck('Stick erkannt',re.search('Datenträger .*USB',t));ck('Tastatur erkannt',re.search('USB: Tastatur an Anschluss \\d',t)) or print(t)
key('n');ok=q.wait('Gastsystem',10);q.send('\r');time.sleep(1);q.send([b'\x08']*6,.1);key('usb');ck('Tippen über USB',ok and q.wait('u+s+b',10)) or print(q.text())
q.send('\x1b');time.sleep(1);q.send('\x1b');time.sleep(1);q.send('i');ck('ISO-Dateien auf dem Stick',q.wait('KLEIN.ISO',30)) or print(q.text())
q.p.kill();time.sleep(1);print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
