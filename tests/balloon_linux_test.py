"""Ballon-Gerät mit einem fertig installierten Ubuntu: Der Treiber lädt von selbst, freigegebener Speicher kommt zurück, eine Obergrenze gilt, auch nach Anhalten und Fortsetzen.
Aufruf: balloon_linux_test.py <Datenträgerabbild> virtio [uefi]   Das Abbild wird verändert, also eine Kopie verwenden. Mit KV_SMP und KV_VCPU mehrere Prozessoren."""
src=open('suspend_linux_test.py').read();exec(src[:src.index("CS='cat")]);Vm=lambda:json.loads(req('GET','/api/state').decode())['vms'][0]
ck('Treiber geladen',Vm()['bal']>=0);print('       RAM',Vm()['mem'],'MB, belegt',Vm()['used'],'MB');mb=min(500,Vm()['mem']*3//8)
ck('Interruptleitung in Ordnung',sh('grep -c . /proc/interrupts; grep virtio /proc/interrupts; dmesg | grep -ci "nobody cared"','virtio'));print(last)
R=Vm()['rep'];print('       Kernel',back('uname -r',30).strip(),'meldet freie Seiten' if R else 'kennt nur den Ballon')
a=Vm()['used'];ck('Speicher gefüllt',sh(f'head -c {mb}M /dev/urandom > /dev/shm/v; md5sum /dev/shm/v','v',200));b=Vm()['used'];sh('rm /dev/shm/v; echo weg','weg');t=time.time()
if R:
    while time.time()-t<60 and Vm()['used']>b-mb//2:time.sleep(2)
    c=Vm()['used'];print(f'       belegt {a} MB, gefüllt {b} MB, nach dem Löschen {c} MB');ck('gelöschte Daten geben den Speicher zurück',c<=b-mb//2)
ck('angehalten und fortgesetzt',hold() and cont());ck('nach Anhalten und Fortsetzen aktiv',good() and Vm()['bal']>=0)
req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());g=Vm()['mem']*3//4//2*2;req('POST',f'/api/vm?op=limit&i=0&to={g}',b'');start();ck('Start mit Obergrenze',user());keys('sudo -s\n');time.sleep(5);keys('test\n');time.sleep(3);setx();t=time.time()
while time.time()-t<90 and Vm()['bal']<Vm()['mem']-g:time.sleep(1)
v=Vm();print('       Grenze',g,'MB, belegt',v['used'],'MB, Ballon',v['bal'],'MB');ck('Obergrenze gilt, Ubuntu läuft',v['bal']>=v['mem']-g and v['used']<=g and v['state']==1)
ck('Bedarf über der Grenze trifft nur Programme',sh(f'python3 -c "b=bytearray({v["mem"]}<<20)"; echo lebt','lebt',150) and Vm()['state']==1 and Vm()['used']<=g)
ck('keine Fehler im Kernelprotokoll',sh('dmesg | grep -i -e "nobody cared" -e "call trace" -e "soft lockup" -e "virtio_balloon.*fail"; echo sauber$((1+1))','(?m)^sauber2'));print(last[-300:])
q.kill();print('Fehler:',bad);sys.exit(bad>0)
