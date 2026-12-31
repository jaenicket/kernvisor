"""Geräte einer VM mit fertig installiertem Ubuntu (aus ubuntu_test.py): APIC, Festplatte, Netzwerkkarte und Maus.
Aufruf: devices_test.py <Datenträgerabbild> <virtio|ide|ahci>   Das Abbild wird verändert, also eine Kopie verwenden."""
import sys;mode=sys.argv[2];sys.argv=['devices_test.py',sys.argv[1]]
src=open('acpi_test.py').read();exec(src[src.index('from h import'):src.index("if not PART:\n    start();")])
if mode=='ide':req('POST','/api/vm?op=compat&i=0&to=1',b'')
if mode=='ahci':req('POST','/api/vm?op=compat&i=0&to=2',b'')
D='vda' if mode=='virtio' else 'sda'
start();ck('Ubuntu startet',user())
def sh(c,w=8,p=None):                              # p: Muster, auf das bis zu 60 s gewartet wird
    keys('clear\n');keys(c+'\n');time.sleep(w);r=look('/tmp/ac.png').rstrip()
    for _ in range(30):
        if not p or re.search(p,r):break
        time.sleep(2);r=look('/tmp/ac.png').rstrip()
    print(r,flush=True);return r
keys('sudo -s\n');see('password for',9);keys('test\n');time.sleep(2)
r=sh("cat /proc/bus/input/devices | grep Name; ip -br -4 addr; cat /proc/interrupts | grep -e timer -e acpi -e enp -e virtio -e piix | cut -c1-79")
ck('APIC, Netzwerk und Maus erkannt','IO-APIC' in r and '10.0.2.16/24' in r and 'Mouse' in r)
r=sh(f"dd if=/dev/{D} of=/dev/null bs=1M count=200 iflag=direct; dd if=/dev/urandom of=/root/a bs=1M count=60 conv=fsync; md5sum /root/a; echo 3 > /proc/sys/vm/drop_caches; md5sum /root/a",12,r'(?s)[0-9a-f]{32}.*[0-9a-f]{32}');m=re.findall('[0-9a-f]{32}',r);ck('Festplatte liest, was sie geschrieben hat',len(m)==2 and m[0]==m[1])
if NV>1:
    r=sh('nproc; sudo dmesg | grep -c -i -e "soft lockup" -e "rcu.*stall" -e "Call Trace"',5);ck(f'{NV} Prozessoren in der VM',re.search(rf'(?m)^{NV}\n0$',r))
    N=NV*2;r=sh(f'for k in $(seq {N}); do (dd if=/dev/urandom of=/root/p$k bs=1M count=12 conv=fsync 2>/dev/null; md5sum /root/p$k > /root/m$k)& done; wait; echo 3 > /proc/sys/vm/drop_caches; for k in $(seq {N}); do md5sum -c /root/m$k & done; wait; echo ER; dmesg | grep -c -i -e "soft lockup" -e "rcu.*stall" -e "Call Trace"; echo ENDE',10,r'(?m)^ENDE')
    ck('gleichzeitig schreiben und lesen, Prüfsummen stimmen',r.count(': OK')==N and re.search(r'ER\n0\nENDE',r))
import http.server,threading,hashlib,os
blob=os.urandom(1<<20)*40;G=P+3
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(s):s.send_response(200);s.send_header('Content-Length',str(len(blob)));s.end_headers();s.wfile.write(blob)
    def do_POST(s):
        n=int(s.headers['Content-Length']);h=hashlib.md5()
        while n:b=s.rfile.read(min(n,65536));h.update(b);n-=len(b)
        s.send_response(200);s.end_headers();s.wfile.write(h.hexdigest().encode())
    def log_message(*a):pass
threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1',G),H).serve_forever,daemon=True).start()
M=hashlib.md5(blob).hexdigest()
r=sh(f"ethtool -k enp0s5 | grep -e tx-ch -e tcp-seg -e scat; time wget -q -O /root/b http://10.0.2.2:{G}/; md5sum /root/b; time wget -q -O- --post-file=/root/b http://10.0.2.2:{G}/",15,r"(?s)sys.*sys.*[$#] *$")
ck('40 MB empfangen und gesendet, Prüfsumme gleich',r.count(M)==2)
keys('clear\n');keys('timeout 8 od -An -tx1 -w3 -v /dev/input/mice\n');time.sleep(2.5)
for d in((10,0,0,0),(0,10,0,0),(-5,-7,0,0),(300,0,0,0),(0,0,1,0),(0,0,0,0),(0,0,2,0),(0,0,0,0)):req('POST','/api/mouse?i=0',struct.pack('<hhBb',*d));time.sleep(.3)
time.sleep(6);r=look('/tmp/ac.png').rstrip();print(r);ck('Maus: Bewegung und Tasten',all(x in r for x in('08 0a 00','28 00 f6','18 fb 07','09 00 00','0a 00 00')))
keys('exit\n');time.sleep(1);keys('clear\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());q.kill();print('Fehler:',bad);sys.exit(bad>0)
