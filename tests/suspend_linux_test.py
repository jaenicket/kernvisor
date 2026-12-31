"""Fertig installiertes Ubuntu anhalten und fortsetzen, auch auf einem neu gestarteten Host (aus acpi_test.py).
Aufruf: suspend_linux_test.py <Datenträgerabbild> <virtio|ide|ahci> [uefi]   Das Abbild wird verändert, also eine Kopie verwenden."""
import sys,threading,http.server;mode=sys.argv[2];U=sys.argv[3:]==['uefi'];sys.argv=['suspend_linux_test.py',sys.argv[1]]
src=open('acpi_test.py').read();exec(src[src.index('from h import'):src.index("if not PART:\n    start();")])
if mode!='virtio':req('POST',f'/api/vm?op=compat&i=0&to={1 if mode=="ide" else 2}',b'')
# Mit UEFI ist die Konsole ein Grafikbild. Dann schickt Ubuntu die Ausgaben über das Netzwerk hierher.
G=P+3;got=[]
class H(http.server.BaseHTTPRequestHandler):                      # Befehle holt sich Ubuntu ebenfalls hier ab, das geht schneller als Tippen
    def do_GET(s):s.send_response(200);s.end_headers();s.wfile.write(todo.encode())
    def do_POST(s):b=s.rfile.read(int(s.headers['Content-Length']));got.append(b.decode(errors='replace'));s.send_response(200);s.end_headers()
    def log_message(*a):pass
threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1',G),H).serve_forever,daemon=True).start()
last=todo=''
def setx():keys(f'x(){{ wget -qO ~/c 10.0.2.2:{G}/c; . ~/c >~/r 2>&1; wget -T 9 -qO- --post-file=$HOME/r 10.0.2.2:{G}; }}\n')
def back(c,t):
    global todo
    todo=c+'\n';n=len(got);keys('x\n');e=time.time()+t
    while len(got)==n and time.time()<e:time.sleep(.5)
    return got[-1] if len(got)>n else ''
def sh(c,p,n=90):
    global last;last=back(c+'; echo',n);ok=re.search(p,last) is not None
    if not ok:print(last or look())
    return ok
if U:
    def user():
        for _ in range(15):
            time.sleep(20);keys('test\n');time.sleep(3);keys('test\n');time.sleep(5)
            setx()
            if 'Linux' in back('uname',9):return True
        return False
def wt(f,t=120):
    e=time.time()+t
    while time.time()<e:
        if f(S()):return True
        time.sleep(.5)
    print(S());return False
def hold():
    t=time.time();r=json.loads(req('POST','/api/vm?op=hold&i=0',b''));ok=wt(lambda v:v['sus']==1 and v['state']==0);print(f'       {r["text"]} {time.time()-t:.1f} s');return ok
def cont():
    t=time.time();r=json.loads(req('POST','/api/vm?op=start&i=0',b''));ok=wt(lambda v:v['sus']==0 and v['state']==1);print(f'       {r["text"]} {time.time()-t:.1f} s');return ok
start();ck('Ubuntu startet',user());v=S();print('      ',v['vcpu'],'Prozessoren,',v['mem'],'MB, UEFI' if v['uefi'] else 'MB, BIOS',mode)
keys('sudo -s\n');time.sleep(5);keys('test\n');time.sleep(3);setx()
ck('Arbeit im Hintergrund',sh('dd if=/dev/urandom of=/dev/shm/z bs=1M count=60 2>/dev/null; md5sum /dev/shm/z > /dev/shm/s; nproc',rf'(?m)^{NV}$'))
sh('for c in $(seq 0 $(($(nproc)-1))); do (n=0; while sleep 0.05; do n=$((n+1)); echo $n >> /dev/shm/c$c; done) & taskset -cp $c $! >/dev/null; done; (while :; do dd if=/dev/urandom of=/root/w bs=256k count=80 conv=fsync; md5sum /root/w > /root/w.md5; echo 3 > /proc/sys/vm/drop_caches; md5sum -c /root/w.md5 || echo x >> /dev/shm/kaputt; echo r >> /dev/shm/r; done) >/dev/null 2>&1 & GEHEIM=x$((6*7)); sleep 5','');ALL=r'tail -qn1 /dev/shm/c* > /dev/shm/a1; r1=$(wc -l < /dev/shm/r); sleep 6; paste /dev/shm/a1 <(tail -qn1 /dev/shm/c*) | awk "{print \"TAKT\", \$2-\$1}"; for k in $(seq 40); do [ $(wc -l < /dev/shm/r) -gt $r1 ] && break; sleep 1; done; md5sum -c /dev/shm/s; echo G $GEHEIM; echo RUNDEN $(($(wc -l < /dev/shm/r)-r1)); cat /dev/shm/kaputt'
def good():
    ok=sh(ALL,r'z: OK\s+G x42\s+RUNDEN [1-9]\d*\s+cat: ');t=[int(x) for x in re.findall(r'TAKT (\d+)',last)];ok=ok and len(t)==NV and min(t)>9;print('       Takte je Prozessor in 6 s:',t);ok or print(last);return ok
CS='cat /sys/devices/system/clocksource/clocksource0/current_clocksource';UHR=back(CS,60).strip();print('       Uhr des Gastkernels:',UHR);ck('läuft vor dem Anhalten',good());ck('angehalten',hold());time.sleep(5);ck('fortgesetzt',cont());ck('alles läuft weiter',good())
bad1=0
for _ in range(4):time.sleep(random.random()*2);bad1+=not hold() or not cont()
ck('viermal hintereinander',not bad1 and good())
ck('angehalten vor dem Stromausfall des Hosts',hold());q.kill();q=Q('sus2',*D,'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443','-device','e1000e,netdev=n',mem='3072');menu(q,1);q.wait(r'10\.0\.2\.15',60);login()
ck('auf dem neu gestarteten Host fortgesetzt',S()['sus']==1 and cont());ck('alles läuft weiter',good())
ck('keine Fehler im Kernelprotokoll, gleiche Uhr',sh('dmesg | grep -i -e "i/o error" -e "ata.*exception" -e "nobody cared" -e "tx unit hang" -e "call trace" -e "soft lockup" -e "rcu.*stall" -e "clocksource.*unstable" -e "time went backwards" | tail -n 5; echo ENDE; '+CS,rf'^ENDE\s+{UHR}\s') and UHR!='');print(last)
keys('exit\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());start();ck('danach normaler Start',user());req('POST','/api/vm?op=stop&i=0',b'')
q.kill();print('Fehler:',bad);sys.exit(bad>0)
