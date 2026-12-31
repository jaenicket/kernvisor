"""Testhilfe: startet QEMU, liest die serielle Konsole als 80x25-Bildschirm."""
import ctypes,subprocess,socket,time,os,pyte,threading,re
if os.path.exists('/home/user/dl/qemu/build/qemu-system-x86_64'):os.environ.setdefault('QEMU','/home/user/dl/qemu/build/qemu-system-x86_64')   # QEMU ab 9: ältere Versionen setzen Nested Paging ohne Gast-Paging falsch um
class Q:
    def __init__(s,name,*args,mem='2048',cpu='max',uefi=False,smp=None):
        s.d=f'/tmp/t-{name}-{os.getpid()}';os.makedirs(s.d,exist_ok=True);s.n=name
        for f in('ser','mon'):
            try:os.unlink(f'{s.d}/{f}')
            except FileNotFoundError:pass
        a=[os.environ.get('QEMU','qemu-system-x86_64')]+(['-L','/home/user/dl/qemu/pc-bios'] if 'QEMU' in os.environ else [])+['-machine','q35','-accel','tcg','-cpu',cpu,'-m',os.environ.get('KV_MEM',mem),'-smp',str(smp or os.environ.get('KV_SMP','1')),'-display','none','-serial',f'unix:{s.d}/ser,server=on,wait=off','-monitor',f'unix:{s.d}/mon,server=on,wait=off']
        if uefi:
            subprocess.run(['cp','/usr/share/OVMF/OVMF_VARS_4M.fd',f'{s.d}/vars.fd'],check=True)
            a+=['-drive','if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd','-drive',f'if=pflash,format=raw,file={s.d}/vars.fd']
        s.p=subprocess.Popen(a+list(args)+os.environ.get('KV_QEMU','').split()+(os.environ.get('KV_QEMU_NET','').split() if any(str(x).startswith('user,id=n') for x in args) else []),stderr=open(f'{s.d}/err','w'),preexec_fn=lambda:ctypes.CDLL(None).prctl(1,9))
        s.ser=s.con('ser');s.mon=s.con('mon');s.scr=pyte.Screen(80,25);s.st=pyte.ByteStream(s.scr);s.raw=b'';s.lock=threading.Lock()
        threading.Thread(target=s.rd,daemon=True).start();threading.Thread(target=s.drain,daemon=True).start()
    def con(s,f):
        for _ in range(100):
            try:c=socket.socket(socket.AF_UNIX);c.connect(f'{s.d}/{f}');return c
            except OSError:time.sleep(.1)
        raise SystemExit(open(f'{s.d}/err').read())
    def rd(s):
        while True:
            try:b=s.ser.recv(65536)
            except OSError:return
            if not b:return
            with s.lock:
                s.raw+=b
                try:s.st.feed(b)
                except Exception:pass
    def drain(s):
        while True:
            try:
                b=s.mon.recv(65536);s.mlog=(getattr(s,'mlog',b'')+b)[-20000:]
                if not b:return
            except OSError:return
    def text(s):
        with s.lock:return '\n'.join(l.rstrip() for l in s.scr.display)
    def wait(s,pat,t=60):
        e=time.time()+t
        while time.time()<e:
            if re.search(pat,s.text()):return True
            if s.p.poll() is not None:break
            time.sleep(.1)
        print(f'[{s.n}] NICHT GEFUNDEN: {pat}\n'+s.text());return False
    def send(s,b,gap=.03):
        for c in(b if isinstance(b,(list,tuple)) else [bytes([x]) for x in b.encode()]):s.ser.sendall(c);time.sleep(gap)
    def cmd(s,c):s.mon.sendall((c+'\n').encode());time.sleep(.1)
    def key(s,*k):
        for x in k:s.cmd('sendkey '+x)
    def shot(s,f):s.cmd(f'screendump {s.d}/x.ppm');time.sleep(.6);from PIL import Image;Image.open(f'{s.d}/x.ppm').save(f)
    def kill(s):s.p.kill();s.p.wait()
