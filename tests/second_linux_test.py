"""Zweite Festplatte und zweite Netzwerkkarte in fertig installiertem Ubuntu (aus ubuntu_test.py).
Aufruf: second_linux_test.py <Datenträgerabbild> <virtio|ide> [uefi]   Das Abbild wird verändert, also eine Kopie verwenden."""
import sys,threading,http.server;mode=sys.argv[2];U=sys.argv[3:]==['uefi'];sys.argv=['second_linux_test.py',sys.argv[1]]
src=open('acpi_test.py').read();exec(src[src.index('from h import'):src.index("if not PART:\n    start();")])
if mode=='ide':req('POST','/api/vm?op=compat&i=0&to=1',b'')
A,B=('sda','sdb') if mode=='ide' else ('vda','vdb')
print(req('POST','/api/vm?op=disk2&i=0&to=1500',b'').decode(),req('POST','/api/vm?op=net2&i=0&to=0',b'').decode())
for _ in range(120):
    if S()['prep']<0:break
    time.sleep(1)
# Mit UEFI ist die Konsole ein Grafikbild. Dann schickt Ubuntu die Ausgaben über das Netzwerk hierher.
G=P+3;got=[]
class H(http.server.BaseHTTPRequestHandler):
    def do_POST(s):b=s.rfile.read(int(s.headers['Content-Length']));got.append(b.decode(errors='replace'));s.send_response(200);s.end_headers()
    def log_message(*a):pass
threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1',G),H).serve_forever,daemon=True).start()
def back(c,t):
    n=len(got);keys(f'({c}) > ~/r 2>&1; wget -q -O- --post-file=$HOME/r http://10.0.2.2:{G}/\n');e=time.time()+t
    while len(got)==n and time.time()<e:time.sleep(.5)
    return got[-1] if len(got)>n else ''
if U:
    def user():
        for _ in range(15):
            time.sleep(20);keys('test\n');time.sleep(3);keys('test\n');time.sleep(5)
            if 'Linux' in back('uname',6):return True
        return False
ck('Zweitgeräte angelegt',S()['disk2']==1500 and S()['net2']==0);start();ck('Ubuntu startet',user())
last=''
def root():time.sleep(4) if U else see('password for',9)
def sh(c,p,w=2,n=60):
    global last
    if U:
        last=back(c+'; echo',n*2);ok=re.search(p,last) is not None
        if not ok:print(last)
        return ok
    keys('clear\n');keys(c+'\n');time.sleep(w);r=look('/tmp/ac.png').rstrip()
    for _ in range(n):
        if re.search(p,r):break
        time.sleep(2);r=look('/tmp/ac.png').rstrip()
    ok=re.search(p,r) is not None
    if not ok:print(r)
    return ok
keys('sudo -s\n');root();keys('test\n');time.sleep(2)
ck('beide Festplatten erkannt',sh('lsblk -bdno NAME,SIZE,ROTA; ls /dev/disk/by-id | cut -c1-70',f'{B} +{1500<<20}'));print(last if U else look())
ck('Dateisystem anlegen',sh(f'echo ",,L" | sfdisk -q /dev/{B}; mkfs.ext4 -q /dev/{B}1 && mount /dev/{B}1 /mnt && df -m /mnt',rf'/dev/{B}1 +1[34]\d\d '))
ck('gleichzeitig schreiben und lesen, Prüfsummen stimmen',sh('(dd if=/dev/urandom of=/root/a bs=1M count=150 conv=fsync 2>/dev/null; md5sum /root/a > /root/s1)& (dd if=/dev/urandom of=/mnt/b bs=1M count=400 conv=fsync 2>/dev/null; md5sum /mnt/b > /root/s2)& wait; echo 3 > /proc/sys/vm/drop_caches; (md5sum -c /root/s1)& (md5sum -c /root/s2)& wait; echo ENDE',r'(?s)(a: OK.*b: OK|b: OK.*a: OK).*\nENDE',10,150))
ck('Netzwerkkarten',sh('ip -br link; ip -br -4 addr','enp0s6'));print(last if U else look())
ck('zweite Karte überträgt Daten',sh('ip addr add 10.0.2.77/24 dev enp0s6; ip link set enp0s6 up; sleep 5; ping -c 3 -I enp0s6 10.0.2.2; ping -c 3 -I enp0s5 10.0.2.2',r'(?s)enp0s6.* 3 received.*enp0s5.* 3 received',12))
ck('keine Gerätefehler im Kernelprotokoll',sh('dmesg | grep -i -c -e "i/o error" -e "ata.*exception" -e "nobody cared" -e "tx unit hang" -e "call trace"',r'(?m)^0$'))
keys('exit\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());start();ck('nächster Start',user());keys('sudo -s\n');root();keys('test\n');time.sleep(2)
ck('Daten sind noch da',sh(f'mount /dev/{B}1 /mnt; md5sum -c /root/s1 /root/s2',r'a: OK\n.*b: OK'));keys('exit\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());q.kill();print('Fehler:',bad);sys.exit(bad>0)
