"""Installiert Ubuntu 20.04 mit dem Netzinstaller (mini.iso) unbeaufsichtigt in einer VM und startet es danach.
Aufruf: ubuntu_test.py <mini.iso> [uefi]   Pakete kommen über ein kleines Gateway von archive.ubuntu.com. Dauert im Emulator lange."""
from h import Q;import ssl,sys,time,json,random,http.client,http.server,threading,subprocess,re,struct,zlib
P=random.randint(21000,29000);G=P+2;UEFI=len(sys.argv)>2;disk='/tmp/ubuntu-uefi.img' if UEFI else '/tmp/ubuntu.img';open(disk,'wb').truncate(9<<30);cnt=[0,0]
CFG=f'''d-i debian-installer/locale string en_US.UTF-8
d-i keyboard-configuration/xkb-keymap select us
d-i console-setup/ask_detect boolean false
d-i netcfg/choose_interface select auto
d-i netcfg/get_hostname string ubuntu
d-i netcfg/get_domain string local
d-i mirror/country string manual
d-i mirror/http/hostname string 10.0.2.2:{G}
d-i mirror/http/directory string /ubuntu
d-i mirror/http/proxy string
d-i mirror/suite string focal
d-i clock-setup/utc boolean true
d-i time/zone string UTC
d-i clock-setup/ntp boolean false
d-i partman-auto/disk string /dev/vda
d-i partman-auto/method string regular
d-i partman-auto/choose_recipe select atomic
d-i partman-partitioning/confirm_write_new_label boolean true
d-i partman-efi/non_efi_system boolean true
d-i partman/choose_partition select finish
d-i partman/confirm boolean true
d-i partman/confirm_nooverwrite boolean true
d-i base-installer/kernel/image string linux-virtual
d-i passwd/user-fullname string test
d-i passwd/username string test
d-i passwd/user-password password test
d-i passwd/user-password-again password test
d-i user-setup/allow-password-weak boolean true
d-i user-setup/encrypt-home boolean false
d-i apt-setup/security_host string 10.0.2.2:{G}
d-i apt-setup/security_path string /ubuntu
tasksel tasksel/first multiselect
d-i pkgsel/upgrade select none
d-i pkgsel/update-policy select none
d-i grub-installer/only_debian boolean true
d-i grub-installer/bootdev string /dev/vda
d-i preseed/late_command string in-target sed -i 's/^GRUB_CMDLINE_LINUX_DEFAULT=.*/GRUB_CMDLINE_LINUX_DEFAULT="nomodeset"/; s/^#GRUB_TERMINAL/GRUB_TERMINAL/' /etc/default/grub; in-target update-grub
d-i finish-install/reboot_in_progress note
'''
class H(http.server.BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(s,*a):pass
    def do_GET(s):
        if s.path=='/p.cfg':b=CFG.encode();c=200
        elif s.path.startswith('/ubuntu/') and '..' not in s.path:
            r=None
            for host in('archive','security'):
                r=subprocess.run(['curl','-sf','--retry','3','-m','300',f'https://{host}.ubuntu.com{s.path}'],capture_output=True)
                if r.returncode==0:break
            c=200 if r.returncode==0 else 404;b=r.stdout if c==200 else b'';cnt[0]+=1;cnt[1]+=len(b)
        else:c,b=404,b''
        s.send_response(c);s.send_header('Content-Length',str(len(b)));s.end_headers();s.wfile.write(b)
threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1',G),H).serve_forever,daemon=True).start()
def menu(q,n):
    for _ in range(12):q.key('down');time.sleep(.3)
    q.key(*['up']*(n-1),'ret')
D=['-drive',f'file={disk},format=raw,if=none,id=d,cache=unsafe','-device','ide-hd,drive=d,bus=ide.0,bootindex=2']
q=Q('ub-i',*D,'-drive','file=../build/kernvisor.iso,format=raw,if=none,id=c,media=cdrom','-device','ide-cd,drive=c,bus=ide.2,bootindex=0',mem='3072');menu(q,2);q.wait('Willkommen',50);q.send('\r');q.wait('LOESCHEN',5);q.send('loeschen\r');q.wait('Installation abgeschlossen',60);q.kill()
q=Q('ub-r',*D,'-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{P}-:443','-device','e1000e,netdev=n',mem='3072');menu(q,1);q.wait(r'10\.0\.2\.15',60)
q.send('w');q.wait('MAC-Adresse',5);q.send('p');q.wait('Mindestens',5);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');q.wait('https://10.0.2.15',9);q.send('\x1b')
ck=''
def req(m,p,b=None):
    global ck
    c=http.client.HTTPSConnection('127.0.0.1',P,timeout=120,context=ssl._create_unverified_context());c.request(m,p,b,{'X-KernVisor':'1','Cookie':ck});r=c.getresponse();d=r.read();h=r.getheader('Set-Cookie');ck=h.split(';')[0] if h else ck;return d
req('POST','/api/login',b'geheim-123');print(req('POST','/api/iso?name=ubuntu-20.04-netboot',open(sys.argv[1],'rb').read()))
req('POST','/api/new?name=ubuntu&mem=1024&disk=5000&guest=2'+('&uefi=1' if UEFI else ''),b'');req('POST','/api/vm?op=start&i=0',b'')
def look(f='/tmp/ub.png'):                      # Bildschirm der VM: Text oder Bild
    d=req('GET','/api/screen?i=0&v=9&full=1');w=struct.unpack(f'<{len(d)//2}H',d)
    if w[0]==1:return '\n'.join(bytes(c&255 for c in w[6+y*80:86+y*80]).decode('cp437').rstrip() for y in range(25))
    from PIL import Image
    if w[0]!=2:return '<aus>'
    im=Image.new('RGB',(w[1],w[2]));p=6
    for _ in range(w[5]):
        x,y,n=w[p]*32,w[p+1]*32,w[p+2];p+=3;a=b''
        for k in range(p,p+n,2):v=w[k+1];a+=bytes([(v>>11)*255//31,(v>>5&63)*4,(v&31)*255//31])*w[k]
        p+=n;tw=min(32,w[1]-x);im.paste(Image.frombytes('RGB',(tw,len(a)//3//tw),a),(x,y))
    im.save(f);return f'<Grafik {w[1]}x{w[2]}>'
MAP={**{c:16+i for i,c in enumerate('qwertyuiop')},**{c:30+i for i,c in enumerate('asdfghjkl')},**{c:44+i for i,c in enumerate('zxcvbnm')},**{c:2+i for i,c in enumerate('1234567890')},' ':57,'.':52,'/':53,'-':12,'=':13,'\n':28,'\t':15}
def keys(s):
    for c in s:
        sh=c in':_|&*"><()$!+^{}%?#@~' or c.isupper();k={':':39,'_':12,'|':43,'&':8,'*':9,'"':40,'>':52,'<':51,';':39,',':51,"'":40,'[':26,']':27,'(':10,')':11,'$':5,'!':2,'^':7,'+':13,'{':26,'}':27,'%':6,'?':53,'#':4,'@':3,'~':41,'\\':43}.get(c) or MAP[c.lower()];b=([42,0] if sh else [])+[k,0,k|128,0]+([170,0] if sh else [])
        req('POST','/api/keys?i=0',bytes(b));time.sleep(.05)
t0=time.time()
while 'Grafik' not in look() and time.time()-t0<120:time.sleep(1)
if UEFI:                                       # GRUB statt ISOLINUX: Startbefehle von Hand eingeben
    time.sleep(25);look('/tmp/ub-grub.png');keys('c');time.sleep(2)
    for z in(f'linux /linux auto=true priority=critical nomodeset url=http://10.0.2.2:{G}/p.cfg','initrd /initrd.gz'):keys(z+'\n');time.sleep(12)
    look('/tmp/ub0.png');keys('boot\n')
else:time.sleep(4);keys('\t');time.sleep(1);keys(f' auto=true priority=critical nomodeset url=http://10.0.2.2:{G}/p.cfg');time.sleep(1);look('/tmp/ub0.png');keys('\n')
phase='';boots=0
while time.time()-t0<6600:
    time.sleep(15);s=json.loads(req('GET','/api/state'))['vms'][0];t=look();print(f'{time.time()-t0:5.0f}s cpu {s["cpu"]} rx {s["rx"]>>20} MB, {cnt[0]} Dateien',re.sub(r'\s+',' ',t)[:200],flush=True)
    if UEFI:                                   # der Textmodus fehlt mit UEFI: nach dem Neustart zählt anhaltende Ruhe, Bild in /tmp/ub.png
        boots=boots+1 if s['cpu']<8 and 'VM 1 neu gestartet' in req('GET','/api/log').decode() else 0
    if boots==5 or re.search(r'ubuntu login:',t):
        keys('test\n');time.sleep(8);keys('test\n');time.sleep(15);keys('uname -r && df -h / && ip -4 -br addr'+(' && ls /sys/firmware/efi && sudo efibootmgr\n' if UEFI else '\n'));UEFI and (time.sleep(3),keys('test\n'));time.sleep(8);print(look('/tmp/ub-fertig.png'));print('OK     Ubuntu installiert und von der VM-Festplatte gestartet');break
else:print('FEHLER nicht fertig geworden');q.shot('/tmp/ub-f.png')
q.kill()
