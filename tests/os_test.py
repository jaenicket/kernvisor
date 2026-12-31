"""Version 0.2: fremdes Betriebssystem von ISO in einer VM installieren und von Festplatte starten.
Aufruf: os_test.py cd-bios | usb-uefi | update-bios   (benötigt /tmp/testos.iso aus mktestos.sh, update zusätzlich /tmp/kv01.iso)"""
from h import Q;import sys,time,re,os
SMP=int(os.environ.get("KV_SMP","1"))>1            # mit mehreren Kernen bekommt die VM zwei Prozessoren
v=sys.argv[1];uefi='uefi' in v;disk=f'/tmp/os-{v}.img';open(disk,'wb').truncate(4<<30)
D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','nvme,drive=d,serial=kv1,bootindex=2' if uefi else 'ide-hd,drive=d,bus=ide.0,bootindex=2']
if uefi:D+=['-device','qemu-xhci,id=x']
src=['-drive','file=/tmp/testos.iso,format=raw,if=none,id=o,readonly=on']+(['-device','usb-storage,bus=x.0,drive=o'] if 'usb' in v else ['-device','ide-cd,drive=o,bus=ide.1'])
def inst(i):return ['-drive',f'file={i},format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0']
bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True)
    if not ok:
        print(q.text());q.shot(f"/tmp/os-{v}.png");q.send("\x1d");time.sleep(1);print(q.text());q.send("l");time.sleep(1);print(q.text());q.kill();sys.exit(1)
    return ok
def menu(q,n):                                   # n=1: Festplattenmenü (2 Einträge), n=2: ISO-Menü (4 Einträge)
    for _ in range(24 if uefi else 12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
def install(iso):
    q=Q(v+'-i',*D,*inst(iso),mem='3072',uefi=uefi);menu(q,2);q.wait('Willkommen bei KernVisor',50);return q
def fresh(q):
    q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');ck('Installation',q.wait('Installation abgeschlossen',60));q.kill()
new='../build/kernvisor.iso'
if 'update' in v:
    fresh(install('/tmp/kv01.iso'))
    q=Q(v+'-a',*D,uefi=uefi);menu(q,1);q.wait('N Neu',40);q.send('n');q.wait('abbrechen',5);q.send('alt\r');time.sleep(.3);q.send('\r');time.sleep(.3);q.send('\r');q.wait('altangelegt|ist angelegt',20);q.send('s');q.send('c');q.wait('Start Nr. 1[^0-9]',30);q.send('echo aus-01 > beleg; sync; poweroff\r');ck('VM mit Version 0.1 angelegt',q.wait(r'\(aus\)',20));q.kill()
    q=install(new);ck('Installer erkennt vorhandenes KernVisor',q.wait('KernVisor *$|GB KernVisor',5));q.send('\r');q.wait('aktualisieren',5);q.send('a');ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen',60));q.kill()
else:fresh(install(new))
q=Q(v+'-r',*D,*src,mem='3072',uefi=uefi);menu(q,1)
if not ck('Version 0.67 startet',q.wait('N Neu',50) and 'KernVisor 0.67' in q.text()):q.kill();sys.exit(1)
if 'update' in v:
    ck('VM aus Version 0.1 vorhanden',q.wait('vm1alt|alt',5));q.send('s');time.sleep(.5);q.send('c');ck('alte VM startet mit ihren Daten',q.wait('Start Nr. 2[^0-9]',30));q.send('cat beleg\r');ck('Datei aus 0.1 erhalten',q.wait('\naus-01',9));q.send('poweroff\r');q.wait(r'\(aus\)',20);q.send('\x1d');time.sleep(.6)
q.send('i');ck('ISO gefunden',q.wait('KVTESTOS +(CD|USB)',15))
q.send('\r');ck('ISO übernommen',q.wait('Fertig',60));q.send('\r');time.sleep(.4);q.send('\x1b');time.sleep(.5)
q.send('n');q.wait('Gastsystem',5);q.send([b'\x1b[B']);time.sleep(.3);q.send('\r');time.sleep(.3);q.send([b'\x08']*8);q.send('test\r');time.sleep(.2);q.send([b'\x08']*5);q.send('512\r');time.sleep(.3);SMP and (q.send('\x082\r'),time.sleep(.3));q.send([b'\x08']*5);q.send('400\r');time.sleep(.3);q.send("\r");q.wait('Start mit',5);q.send("\r")
ck('VM angelegt',q.wait('test ist angelegt',30));q.send('s');q.wait('test +läuft',15);q.send('c')
ck('Installation in der VM läuft',q.wait('Installation von CD',100));ck('System in der VM installiert',q.wait('INSTALLATION FERTIG',80))
ck('System startet von der VM-Festplatte',q.wait('FESTPLATTE, START 1',80) and q.wait('UNVERSEHRT',90));q.wait('job control turned off[^#]*#',30);time.sleep(1);print(q.text().strip()[-400:])
q.send('echo DMI=$(cat /sys/class/dmi/id/sys_vendor) P=$(cat /sys/class/dmi/id/product_name)\r');ck('SMBIOS: Gast liest KernVisor-Kennung',q.wait('DMI=KernVisor P=KernVisor Virtual Machine',12))
q.send('busybox reboot -f\r');ck('zweiter Start',q.wait('FESTPLATTE, START 2',80));q.send('busybox poweroff -f\r');ck('fremdes System schaltet seine VM aus',q.wait('hat sich ausgeschaltet',20))
q.send('\x1d');q.wait('Prozessor',5);q.send('e');ck('CD ausgeworfen',q.wait('test: leer',5));q.send('i');q.wait('Gefunden auf',15);q.send('d');q.wait('Fortfahren',5);q.send('j');ck('ISO gelöscht',q.wait('noch keine',5));q.send('\x1b')
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
