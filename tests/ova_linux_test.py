"""Fertig installiertes Ubuntu als OVA ausgeben, die Platte in einem fremden System (QEMU mit SATA und Intel-Karte, wie VMware sie bietet) starten
und die OVA wieder in KernVisor einlesen. Aufruf: ova_linux_test.py <Datenträgerabbild> virtio [uefi]   Das Abbild wird verändert, also eine Kopie verwenden. Braucht qemu-img."""
src=open('suspend_linux_test.py').read();exec(src[:src.index("ck('Arbeit im Hintergrund'")])
import tarfile,shutil,tempfile,subprocess;T=tempfile.mkdtemp(dir='/tmp');kv=keys
Z=lambda:json.loads(req('GET','/api/state').decode());pr='md5sum /bin/bash /boot/vmlinuz /usr/bin/python3; echo beleg-4711 > /root/beleg; sync; cat /etc/machine-id'
keys('sudo -s\n');time.sleep(5);keys('test\n');time.sleep(3);setx()
ck('Prüfsummen im Original',sh(pr,'python3'));orig=last.split();req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off())
t=time.time();req('POST','/api/vm?op=ova&i=0',b'')
while time.time()-t<1200 and Z().get('ova',{}).get('pct',0)<100:time.sleep(2)
z=Z().get('ova',{});print(f'       vorbereitet in {time.time()-t:.0f} s, {z.get("size",0)>>20} MB');t=time.time()
c=http.client.HTTPSConnection('127.0.0.1',P,timeout=300,context=ssl._create_unverified_context());c.request('GET','/api/export?i=0&ova=1',headers={'Cookie':ses});r=c.getresponse();f=open(T+'/u.ova','wb');shutil.copyfileobj(r,f,1<<20);f.close();c.close()
ck(f'OVA geholt in {time.time()-t:.0f} s',os.path.getsize(T+'/u.ova')==z['size']);a=tarfile.open(T+'/u.ova');d=next(n for n in a.getnames() if n.endswith('.vmdk'));a.extract(d,T,filter='data')
ck('qemu-img wandelt die Platte um',subprocess.run(['qemu-img','convert','-f','vmdk','-O','qcow2',f'{T}/{d}',T+'/u.qcow2']).returncode==0);os.unlink(f'{T}/{d}')
# ---- fremdes System
SK={' ':'spc','\n':'ret','-':'minus','/':'slash','.':'dot',':':'shift-semicolon','~':'shift-grave_accent','$':'shift-4','(':'shift-9',')':'shift-0','{':'shift-bracket_left','}':'shift-bracket_right','>':'shift-dot','<':'shift-comma','&':'shift-7',';':'semicolon','=':'equal','|':'shift-backslash','"':'shift-apostrophe',"'":'apostrophe','_':'shift-minus','*':'shift-8'}
def NETZ(q_):                                   # die Karte heißt im neuen System anders, darum Adresse von Hand holen
    global keys
    def keys(s):
        for c in s:q_(c)
def anmelden(n=12):
    for _ in range(n):
        time.sleep(20);keys('test\n');time.sleep(3);keys('test\n');time.sleep(6);keys('sudo -s\n');time.sleep(3);keys('test\n');time.sleep(3);keys('dhclient $(ls /sys/class/net | grep ^e | head -n 1)\n');time.sleep(8);setx()
        if 'Linux' in back('uname',12):return True
    return False
def gleich(n):ck(n+': alle Dateien stimmen, der Beleg ist da',sh('md5sum /bin/bash /boot/vmlinuz /usr/bin/python3; cat /etc/machine-id /root/beleg','beleg-4711') and last.split()[:7]==orig[:7]);ck(n+': keine Fehler auf der Festplatte',sh('dmesg | grep -i -e "i/o error" -e "ext4-fs error" -e "ata.*exception"; echo sauber$((1+1))','(?m)^sauber2') and 'rror' not in last)
q.kill();os.environ['KV_MEM']='1024';F=Q('fremd','-drive',f'file={T}/u.qcow2,format=qcow2,if=none,id=d,cache=unsafe,snapshot=on','-device','ide-hd,drive=d,bus=ide.0,bootindex=1','-netdev','user,id=n','-device','e1000,netdev=n',uefi=U);del os.environ['KV_MEM']
def fk(c):F.key(SK.get(c,'shift-'+c.lower() if c.isupper() else c));time.sleep(.03)
NETZ(fk);ok=anmelden();ck('Ubuntu startet im fremden System',ok);F.shot('/tmp/ova-fremd.png')
if ok:gleich('fremdes System');print('      ',back('lspci | grep -i -e sata -e ethernet; uname -r',20).strip())
F.kill()
# ---- zurück nach KernVisor, in eine neue VM anstelle der alten
q=Q('ac-z',*D,'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443','-device','e1000e,netdev=n',mem='3072');menu(q,1);q.wait(r'10\.0\.2\.15',60);login();req('POST','/api/vm?op=delete&i=0',b'');t=time.time()
c=http.client.HTTPSConnection('127.0.0.1',P,timeout=900,context=ssl._create_unverified_context());c.request('POST','/api/import?name=zurueck',open(T+'/u.ova','rb'),{'Cookie':ses,'X-KernVisor':'1','Content-Length':str(os.path.getsize(T+'/u.ova'))});r=c.getresponse();b=r.read();ck(f'OVA eingelesen in {time.time()-t:.0f} s',r.status==200) or print(b.decode())
while Z()['vms'][0]['prep']>=0:time.sleep(1)
v=Z()['vms'][0];ck('VM hat SATA-Geräte, RAM und Startart wie vorher',v['fw']==3 and v['mem']==1024 and v['uefi']==U and v['name']=='zurueck');req('POST','/api/vm?op=start&i=0',b'');keys=kv;ok=anmelden();ck('Ubuntu startet in KernVisor',ok)
if ok:gleich('KernVisor')
q.kill();shutil.rmtree(T);print('Fehler:',bad);sys.exit(bad>0)
