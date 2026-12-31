"""Zeitgeber unter Last: Auch wenn eine VM nur wenig Rechenzeit bekommt, gehen keine Takte verloren. Das Testsystem in takt.asm zählt sie.
Aufruf: takt_test.py [Kerne]   (Vorgabe 1, braucht nasm und xorriso)"""
import sys;K=int((sys.argv+['1'])[1]);src=open('reclaim_test.py').read();src=src[src.index("sys.argv=['recl"):src.index("def go(")].replace('reclaim','takt');exec(src)
import tempfile
T=tempfile.mkdtemp();subprocess.run(['nasm','-f','bin','-o',T+'/takt.bin','takt.asm'],check=True)
subprocess.run(['xorriso','-as','mkisofs','-V','TAKT','-o',T+'/t.iso','-b','takt.bin','-no-emul-boot','-boot-load-size','4',T],check=True,stderr=subprocess.DEVNULL)
ck('ISO hochgeladen',req('POST','/api/iso',open(T+'/t.iso','rb').read()+bytes(400000),t=60)[0]==200)
def zeilen(i):return {(int(a),b):(int(c),int(d)) for a,b,c,d in re.findall(r'(?m)^(\d+) ([AB])(\d+) (\d+) *$',text(i))}
def warte(i,r,b,t=80):
    until(lambda:(r,b) in zeilen(i),t);z=zeilen(i).get((r,b),(0,0));print('      ',r,b,z);return z
for art,dev in(('virtio',0),('IDE',1),('SATA',2)) if K==1 else (('virtio',0),):
    r=json.loads(req('POST',f'/api/new?name=t{dev}&mem=64&disk=0&guest=2',b'')[1]);i=r['i']
    if dev:do(i,f'compat&to={dev}')
    do(i,'start');ck(f'{art}: Testsystem läuft',see(i,'BEREIT',60))
    a,_=warte(i,1,'A');ck(f'{art}: mit voller Rechenzeit 2000 Takte in 10 s',abs(a-2000)<=30)
    b,h=warte(i,1,'B');ck(f'{art}: zu langsame Bearbeitung lässt dem Programm Zeit',h>1000 and b>100)
    do(i,'cap&to=15')
    warte(i,2,'A');a,_=warte(i,3,'A');ck(f'{art}: mit 15 Prozent Rechenzeit gehen keine Takte verloren',abs(a-2000)<=60)
    do(i,'stop')
# Linux zählt beim Start Takte über den I/O-APIC und weicht auf eine Ersatzlösung aus, wenn welche fehlen
if os.path.exists('/tmp/testos.iso'):
    ck('Linux-ISO hochgeladen',req('POST','/api/iso',open('/tmp/testos.iso','rb').read(),t=120)[0]==200)
    n=0;aus='Installation|CD FEHLT|SYSTEM VON'
    for k in range(2):
        i=json.loads(req('POST',f'/api/new?name=linux{k}&mem=192&disk=128&guest=3',b'')[1])['i'];until(lambda:vm(f'linux{k}')['prep']<0,60);do(i,'cap&to=8')
        do(i,'start');t=time.time();x=''
        while time.time()<t+280 and not re.search(aus+'|MP-BIOS',x):time.sleep(.5);x=text(i)
        g=re.search(aus,x) is not None and 'MP-BIOS' not in x;n+=g;print(f'       {time.time()-t:.0f} s','Zeitgeber erkannt' if g else x.strip()[-300:],flush=True);do(i,'stop')
    ck('Linux erkennt den Zeitgeber auch bei 8 Prozent Rechenzeit',n==2)
q.kill();print('Fehler:',bad);sys.exit(bad>0)
