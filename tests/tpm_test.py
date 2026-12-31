"""TPM und Secure Boot in VMs mit der Test-ISO aus mktpmos.sh: signierte Startkette, nachgerechnete Messwerte, versiegeltes Geheimnis, Neustart, Klon, Ausbau.
Aufruf: tpm_test.py virtio | ide [RAM in MB] [Prozessoren]"""
import sys;av=sys.argv;mode=av[1];sys.argv=['tpm_test.py','e1000e-tpmgast'+mode];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")].replace("uefi='uefi' in v","uefi=False");exec(src)
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
from PIL import Image

MB=int(av[2]) if len(av)>2 else 1024;NV=int(av[3]) if len(av)>3 else 2
b=open('/tmp/tpmos.iso','rb').read();ck('ISO hochgeladen',req('POST','/api/iso?name=tpmos',b,t=300)[0]==200);del b
r=req('POST',f'/api/new?name=u&mem={MB}&disk=300&guest=2&compat={int(mode=="ide")}&uefi=1&sec=1&vcpu={NV}',b'');i=json.loads(r[1])['i'];ck('VM mit TPM angelegt',vm('u')['tpm']==1 and vm('u')['sb']==0)
until(lambda:vm('u')['prep']<0,60);op=lambda o,**k:req('POST',f'/api/vm?op={o}&i={k.pop("j",i)}'+''.join(f'&{a}={b}' for a,b in k.items()),b'')
G={};src=open('../build/linux-source-6.8.0/lib/fonts/font_8x16.c').read();z=bytes(int(x,16) for x in re.findall(r'^\s*0x([0-9a-f]{2}),',src,re.M))
for n in range(32,127):G[z[n*16:n*16+16]]=chr(n)
def bild():
    d=req('GET',f'/api/screen?i={i}&v=9&full=1')[1];w=struct.unpack(f'<{len(d)//2}H',d)
    if w[0]!=2:return None
    im=Image.new('L',(w[1],w[2]));p=6
    for _ in range(w[5]):
        x,y,n=w[p]*32,w[p+1]*32,w[p+2];p+=3;a=b''
        for k in range(p,p+n,2):a+=bytes([255 if w[k+1]&0x8410 else 0])*w[k]
        p+=n;tw=min(32,w[1]-x);im.paste(Image.frombytes('L',(tw,len(a)//tw),a),(x,y))
    return im
def lies():                                                 # Text der Linux-Konsole im Grafikbild erkennen
    im=bild()
    if not im:return ''
    W,H=im.size;by=im.convert('1').tobytes();st=(W+7)//8
    return '\n'.join(''.join(G.get(bytes(by[(r*16+k)*st+c] for k in range(16)),'?') for c in range(W//8)).rstrip() for r in range(H//16)).strip()
def warte(s,t):
    warte.n=getattr(warte,'n',0)+1
    e=time.time()+t;a=''
    while time.time()<e:
        a=lies()
        if s in a:return a
        if vm('u')['state']!=1:break
        time.sleep(1)
    print(re.sub(r'[? \n]{9,}',' ',a),vm('u')['err']);im=bild();im and im.save(f'/tmp/uefi-fehler-{mode}-{warte.n}.png');print(req('GET','/api/log')[1].decode()[-500:]);return ''
def taste(k):req('POST',f'/api/keys?i={i}',bytes([k,0,k|128,0,28,0,156,0]))
def an():op('start')
def aus():op('stop');until(lambda:vm('u')['state']!=1,10)
def zeig(a):print('\n'.join('      '+z for z in a.splitlines() if z.strip()));return a
def sauber(a):return 'NICHT GELUNGEN' not in a and 'WEICHT AB' not in a and not re.search('(?i)error|bug|trace|lockup',a)
import atexit;atexit.register(lambda:print(q.text()) if bad or sys.exc_info()[0] else 0)
an();t0=time.time();a=zeig(warte('INSTALLATION FERTIG',200));print(f'      {time.time()-t0:.0f} s');ck('Start von CD, Linux erkennt das TPM','TPM 2 ' in a and 'SECURE BOOT 0' in a and sauber(a))
taste(19);a=zeig(warte('BEREIT 1',200));ck('Messwerte der Firmware stimmen mit dem Protokoll überein',bool(m:=re.search(r'PCR GEPRUEFT (\d+) ABWEICHUNG 0',a)) and int(m[1])>=8);ck('Geheimnis versiegelt und geöffnet','VERSIEGELT' in a and 'SIEGEL OFFEN: geheim wort' in a)
ck('Identität und Beglaubigung','IDENTITAET GLEICH' in a and 'BEGLAUBIGUNG GUT' in a and sauber(a))
taste(37);ck('neuer RSA-Schlüssel',bool(a:=warte('SCHLUESSEL FERTIG',90)));print('      ',re.findall('real.*',a))
taste(19);a=zeig(warte('BEREIT 2',200));ck('Neustart: Siegel, Zähler und Identität bleiben','SIEGEL OFFEN: geheim wort' in a and 'ZAEHLER 000002' in a and 'IDENTITAET GLEICH' in a and sauber(a))
aus();an();a=zeig(warte('BEREIT 3',200));ck('Ausschalten: Siegel, Zähler und Identität bleiben','SIEGEL OFFEN: geheim wort' in a and 'ZAEHLER 000003' in a and 'IDENTITAET GLEICH' in a and sauber(a))
aus();ck('Secure Boot eingeschaltet',op('sec',to=3)[0]==200 and vm('u')['sb']==1);an();a=zeig(warte('BEREIT 4',200))
ck('signierte Startkette läuft mit Secure Boot','SECURE BOOT 1' in a and sauber(a));ck('Siegel bleibt zu, weil sich der Startzustand geändert hat','SIEGEL BLEIBT ZU' in a and 'IDENTITAET GLEICH' in a and 'ABWEICHUNG 0' in a)
aus();op('sec',to=1);an();a=zeig(warte('BEREIT 5',200));ck('ohne Secure Boot öffnet sich das Siegel wieder','SECURE BOOT 0' in a and 'SIEGEL OFFEN: geheim wort' in a and sauber(a))
taste(22);ck('Startdatei ausgetauscht',bool(warte('ohne SIGNATUR',30)));aus();op('sec',to=3);an();time.sleep(45);im=bild();im and im.save(f'/tmp/tpm-abgelehnt-{mode}.png');a=lies();ck('Startdatei ohne Signatur wird abgelehnt','BEREIT' not in a and 'START 6' not in a and vm('u')['state']==1)
aus();op('sec',to=1);an();a=zeig(warte('BEREIT 6',200));ck('ohne Secure Boot startet sie, das Siegel bleibt wegen der anderen Startdatei zu','SIEGEL BLEIBT ZU' in a and 'ABWEICHUNG 0' in a);taste(50);ck('Startdatei zurückgetauscht',bool(warte('mit SIGNATUR',30)))
taste(24);ck('Ausschalten durch das Gastsystem',until(lambda:vm('u')['state']!=1,30) and not vm('u')['err'])
op('clone',name='k');until(lambda:vm('k')['prep']<0,90);al,i=i,vm('k')['i'];u_=vm;vm=lambda n:u_('k' if n=='u' else n);ck('Klon behält das TPM',vm('u')['tpm']==1);an();a=zeig(warte('BEREIT 7',200));ck('Klon öffnet das Siegel','SIEGEL OFFEN: geheim wort' in a and 'ZAEHLER 000007' in a and 'IDENTITAET GLEICH' in a)
aus();op('sec',to=0);an();a=zeig(warte('BEREIT 8',200));ck('ohne TPM','KEIN TPM' in a);aus();op('sec',to=1);an();a=zeig(warte('BEREIT 9',200));ck('neu eingebautes TPM ist fabrikneu','IDENTITAET ANDERS' in a and 'SIEGEL OFFEN' not in a and 'ABWEICHUNG 0' in a)
aus();ck('mit TPM kein Wechsel auf BIOS',op('uefi',to=0)[0]==409 and vm('u')['uefi']==1);vm=u_;i=al
q.kill();print(f"[{mode}] Fehler: {bad}");sys.exit(bad>0)
