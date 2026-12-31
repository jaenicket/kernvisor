"""Installiert von der ISO, startet vom Datenträger und prüft VMs samt Festplatte.
Aufruf: install_test.py sata-bios | nvme-uefi | sata-uefi | nvme-bios | nvme4k-uefi | sata4k-uefi (4k: Blöcke zu 4096 Byte)"""
from h import Q;import hashlib,sys,time,os,subprocess
v=sys.argv[1];uefi='uefi' in v;nv='nvme' in v;b4='4k' in v;disk=f'/tmp/{v}.img';iso='../build/kernvisor.iso'
open(disk,'wb').truncate(3<<30)
dv=['-drive',f'file={disk},format=raw,if=none,id=d']+(['-device','nvme,drive=d,serial=kv1'+',logical_block_size=4096,physical_block_size=4096'*b4] if nv else ['-device','ide-hd,drive=d,bus=ide.0'])
if v=='nvme-uefi':dv+=['-smp','4']
if b4 and not nv:os.environ.update(KV_IDE4K='1',QEMU=os.environ.get('QEMU4K',os.environ.get('QEMU','qemu-system-x86_64')))                # braucht ein QEMU, dessen SATA-Festplatte sich mit 4096-Byte-Sektoren meldet (ide4k.patch)
if uefi:dv+=['-device','qemu-xhci','-device','usb-kbd']
bad=0
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+f'[{v}] {n}',flush=True)
def menu(q,n):
    for _ in range(24 if uefi else 12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
q=Q(v+'-i',*dv,'-cdrom',iso,'-boot','d',uefi=uefi,mem='6144' if v=='nvme-uefi' else '2048');menu(q,2)
ck('Installer startet',q.wait('Willkommen bei KernVisor',50));ck('Datenträger erkannt',q.wait('NVMe QEMU|SATA QEMU',5))
q.shot(f'/tmp/{v}-1.png')
q.key('ret') if uefi else q.send('\r')           # UEFI-Lauf prüft zugleich die USB-Tastatur
ck('Warnung vor dem Löschen',q.wait('LOESCHEN',5))
q.send('nein\r');time.sleep(.3);ck('Falsche Eingabe verändert nichts',open(disk,'rb').read(1<<20)==bytes(1<<20))
if uefi:q.key(*'loeschen','ret')
else:q.send('loeschen\r')
ck('Installation abgeschlossen',q.wait('Installation abgeschlossen|nicht abgeschlossen',50) and 'nicht abge' not in q.text());q.shot(f'/tmp/{v}-2.png');q.kill()
r=subprocess.run(['fdisk','-b','4096','-l',disk] if b4 else ['sfdisk','--verify',disk],capture_output=True,text=True);r0=r.stdout;ck('GPT gültig: '+(r.stdout+r.stderr).strip().split('\n')[0],r.returncode==0 and (not b4 or 'gpt' in r.stdout and not r.stderr))
if b4:                                          # Systempartition: gültiges FAT16 mit 4096-Byte-Sektoren und denselben Dateien wie im Abbild
    def baum(f,at):
        import tempfile;d=tempfile.mkdtemp();subprocess.run(['mcopy','-s','-n','-i',f'{f}@@{at}','::*',d],check=True);o={os.path.relpath(p+'/'+x,d):hashlib.sha256(open(p+'/'+x,'rb').read()).hexdigest() for p,_,l in os.walk(d) for x in l};subprocess.run(['rm','-r',d]);return o
    import tempfile;t=tempfile.mkdtemp();subprocess.run(['xorriso','-osirrox','on','-indev',iso,'-extract','/kernvisor/system.img',t+'/s'],check=True,stderr=subprocess.DEVNULL)
    a,b=baum(disk,4096*512),baum(t+'/s',4096*512);print('      ',len(a),'Dateien');ck('Systempartition enthält dieselben Dateien',len(a)>8 and a==b)
    f=open(disk,'rb');f.seek(4096*512);open(t+'/e','wb').write(f.read((135168-4096)*512));r=subprocess.run(['fsck.fat','-n','-v',t+'/e'],capture_output=True,text=True);ck('Dateisystem fehlerfrei',r.returncode==0 and '4096 bytes per logical sector' in r.stdout) or print(r.stdout,r.stderr);subprocess.run(['rm','-r',t])
q=Q(v+'-r',*dv,uefi=uefi,mem='6144' if v=='nvme-uefi' else '2048');menu(q,1)
ck('Start vom Datenträger',q.wait('N Neu',50) and 'keiner' not in q.text() );print(q.text().split('\n')[5])
def new(n,ram='128',dsk='64'):
    q.send('n');q.wait('Gastsystem',5);q.send('\r');time.sleep(.3);q.send([b'\x08']*6);q.send(n+'\r');time.sleep(.2);q.send([b'\x08']*4);q.send(ram+'\r');time.sleep(.2);q.send([b'\x08']*4);q.send(dsk+'\r');return q.wait(n+' ist angelegt',20)
def con():q.send('c');return q.wait('Konsole: ',5)
def back():q.send('\x1d');return q.wait('Prozessor',5)
ck('VM alpha angelegt',new('alpha'));q.send('s');con();ck('alpha: Linux läuft mit Festplatte',q.wait('Start Nr. 1[^0-9]',50))
q.send('echo merke-$((6*7)) > notiz; sync; cat notiz\r');ck('alpha: Datei geschrieben',q.wait('^merke-42|\nmerke-42',10));q.shot(f'/tmp/{v}-3.png');q.send('strings /dev/vda | grep -c merke-42\r');ck('Gegenprobe: alpha findet eigene Daten',q.wait('\n1\n',30));back()
ck('VM beta angelegt',new('beta'));q.send('s');con();ck('beta läuft parallel',q.wait('Maschine "beta"',50));q.send('ls -a; cat /proc/uptime; strings /dev/vda | grep -c merke\r');ck('beta sieht keine Daten von alpha',q.wait('\n0\n',30));back()
time.sleep(1);q.shot(f'/tmp/{v}-4.png');ck('beide VMs laufen',q.text().count('läuft')==2);print(q.text())
q.send([b'\x1b[A']);time.sleep(.3);con();q.send('dd if=/dev/zero of=gross bs=1M count=20 2>&1 | tail -1; md5sum gross\r');ck('alpha: 20 MB schreiben',q.wait('8f4e33f3dc3e414ff94e5fb6905cba8c',30))
q.send('reboot\r');ck('alpha: Neustart, Daten erhalten',q.wait('Start Nr. 2[^0-9]',50));q.send('cat notiz\r');ck('alpha: Notiz erhalten',q.wait('\nmerke-42',10))
q.send('poweroff\r');ck('alpha: poweroff',q.wait(r'\(aus\)',20));back();q.send('a');time.sleep(.5)
q.send('r');q.wait('H = laufende',5);q.send('h');time.sleep(1);menu(q,1)
ck('Autostart nach Host-Neustart',q.wait('alpha +läuft',50));q.send([b'\x1b[A']);time.sleep(.3);con();ck('alpha: dritter Start',q.wait('Start Nr. 3[^0-9]',40));back()
q.send([b'\x1b[B']);time.sleep(.3);q.send('s');con();q.wait('Maschine "beta"',50);back();q.send([b'\x1b[A']);time.sleep(.3);q.send('x');q.wait('H = herunterfahren',5);q.send('h');ck('alpha fährt über die Taste X herunter',q.wait('alpha +fährt runter',5) and q.wait('alpha +aus',30))
q.send('p');q.wait('H = laufende',5);q.send('h')
try:q.p.wait(30);ck('Host fährt beta herunter und schaltet sich aus',True)
except subprocess.TimeoutExpired:ck('Host schaltet sich aus',False);q.kill()
r=subprocess.run(f"dd if={disk} bs=512 skip=4096 count=131072 of=/tmp/{v}.esp status=none && fsck.fat -n /tmp/{v}.esp",shell=True,capture_output=True);ck('Dateisystem der Systempartition',r.returncode==0)
if b4:                                          # Aktualisierung über die vorhandene Installation: Datenspeicher bleibt, Systempartition ist danach wieder gültig
    q=Q(v+'-a',*dv,'-cdrom',iso,'-boot','d',uefi=uefi,mem='2048');menu(q,2);q.wait('Willkommen bei KernVisor',50);q.key('ret');q.wait('aktualisieren',5);q.key('a')
    ck('Aktualisierung',q.wait('Aktualisierung abgeschlossen|nicht abgeschlossen',60) and 'nicht abge' not in q.text());q.kill()
    ck('Partitionen unverändert',subprocess.run(['fdisk','-b','4096','-l',disk],capture_output=True,text=True).stdout==r0)
    q=Q(v+'-b',*dv,uefi=uefi,mem='2048');menu(q,1);ck('nach der Aktualisierung läuft alpha mit seinen Daten',q.wait('alpha +läuft',60));q.send([b'\x1b[A']);time.sleep(.3);con();ck('alpha: vierter Start',q.wait('Start Nr. 4[^0-9]',50));q.send('cat notiz\r');ck('alpha: Notiz erhalten',q.wait('\nmerke-42',10));q.kill()
print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
