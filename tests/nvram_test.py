"""Schutz der UEFI-Einstellungen vor Angreifern mit vollen Rechten im Gastsystem, mit der Test-ISO aus mktpmos.sh (nvangriff.c).
Aufruf: nvram_test.py [virtio | ide] [alt]   alt: Gegenprobe mit einer Version ohne diesen Schutz (KV_ISO), dort muss der Angriff gelingen."""
import sys,os;av=sys.argv;mode=(av+['virtio'])[1];ALT='alt' in av;sys.argv=['nvram_test.py','e1000e-nvram'+mode+('alt' if ALT else '')];src=open('tpm_test.py').read();kopf=open('web_test.py').read();kopf=kopf[kopf.index('from h import'):kopf.index("o=lambda *a,i=None")].replace("uefi='uefi' in v","uefi=False")
if ALT:kopf=kopf.replace("new='../build/kernvisor.iso'","new=os.environ['KV_ISO']").replace('KernVisor 0.67','KernVisor')
exec(kopf);import zlib
exec(src[src.index('def login'):src.index('MB=int(av[2])')]);NVO=32+16*64+8*64+4+12+4+16+32+32+8+8*24
b=open('/tmp/tpmos28.iso','rb').read();ck('ISO hochgeladen',req('POST','/api/iso?name=tpmos',b,t=300)[0]==200);del b
r=req('POST',f'/api/new?name=u&mem=1024&disk=300&guest=2&compat={int(mode=="ide")}&uefi=1&sec=1&vcpu=2',b'');i=json.loads(r[1])['i'];until(lambda:vm('u')['prep']<0,60)
exec(src[src.index('op=lambda o,**k'):src.index("an();t0=time.time()")] if 'op=lambda o,**k' in src else '')
def nv():                                                   # Variablen auf dem Datenträger des Hosts: {Name: (Attribute, Inhalt)}, dazu der Hilfsbereich
    m=open(disk,'rb');base=135168*512;best=None
    for j in(0,1):
        m.seek(base+j*4096);b=m.read(2048)
        if b[:8]==b'KVSTORE1' and (best is None or struct.unpack_from('<I',b,28)[0]>best[0]):best=(struct.unpack_from('<I',b,28)[0],b)
    m.seek(base+struct.unpack_from('<I',best[1],NVO+4*i)[0]*2048*512);p=m.read(0x84000);o=0x64;v={}
    while p[o:o+2]==b'\xaa\x55':
        at,=struct.unpack_from('<I',p,o+4);n,d=struct.unpack_from('<II',p,o+36)
        if p[o+2] in(0x3F,0x3E):v[p[o+60:o+58+n].decode('utf-16le','replace')]=(at,p[o+60+n:o+60+n+d])
        o+=(60+n+d+3)&~3
    return v,p[0x41000:]
SCH=('PK','KEK','db','dbx','SecureBootEnable')
an();a=zeig(warte('INSTALLATION FERTIG',200));taste(19);a=zeig(warte('BEREIT 1',200));ck('Start von der Festplatte',sauber(a))
time.sleep(2);n0,h0=nv();ck('Schlüssel liegen auf der Platte des Hosts',all(s in n0 for s in SCH) and n0['SecureBootEnable'][1]==b'\0')
taste(48);ck('Betriebssystem legt Variablen an, ändert und löscht sie',bool(warte('ANGELEGT zweite',40)));time.sleep(2);n1,h=nv();ck('Änderung ist sofort gesichert',n1.get('KvGut',(0,b''))[1]==b'zweite' and 'KvWeg' not in n1)
taste(30);ck('Angriff ausgeführt',bool(warte('ANGRIFF FERTIG',40)));taste(47);a=zeig(warte('FREMDE VARIABLEN',20));time.sleep(2);n1,h=nv()
gut=all(n1.get(s)==n0[s] for s in SCH) and not {'MokSBState','KvBoese'}&set(n1) and n1.get('KvGut',(0,b''))[1]==b'zweite'
ck('Angriff erreicht die Platte des Hosts'+(' (Version ohne Schutz)' if ALT else ' nicht'),gut!=ALT)
taste(34);ck('zweite Stufe des Starts gegen eine ohne Signatur getauscht',bool(warte('ZWEITE STUFE ohne',30)))
if ALT:
    taste(19);a=zeig(warte('BEREIT 2',200));time.sleep(2);v,h=nv()      # Neustart: ohne Schutz bleibt der Angriff auf der Platte
    ck('Gegenprobe: eingeschmuggelte Variablen überstehen den Neustart','MokSBState' in v and 'KvBoese' in v and v['SecureBootEnable'][1]==b'\x00')
    taste(47);a=zeig(warte('FREMDE VARIABLEN',20));ck('Gegenprobe: das Gastsystem sieht sie weiter','FREMDE VARIABLEN 2' in a)
    q.kill();print(f'[{mode} alt] Fehler: {bad}');sys.exit(bad>0)
taste(46);ck('Variablen und Hilfsbereich der Firmware gestört',bool(warte('FIRMWARE GESTOERT',40)));time.sleep(2);h=nv()[1];ck('Hilfsbereich auf der Platte bleibt leer',h==h0)
taste(45);ck('db gelöscht',bool(warte('DB GELOESCHT',30)));time.sleep(2);ck('auf der Platte bleibt db',nv()[0].get('db')==n0['db'])
taste(35);warte('ZWEITE STUFE grub',30);taste(19);a=zeig(warte('BEREIT 2',200));ck('Neustart durch das Gastsystem',sauber(a));taste(47);a=zeig(warte('FREMDE VARIABLEN',20))
ck('eingeschmuggelte Variablen sind weg, erlaubte geblieben','FREMDE VARIABLEN 0' in a and 'GUT zweite' in a and 'WEG 0' in a);ck('Host meldet den Versuch','geschützte UEFI-Einstellungen verändert' in req('GET','/api/log')[1].decode())
taste(30);warte('ANGRIFF FERTIG',40);taste(34);warte('ZWEITE STUFE ohne',30);aus();op('sec',to=3);an();time.sleep(45);im=bild();im and im.save(f'/tmp/nvram-abgelehnt-{mode}.png');a=lies();ck('Secure Boot weist die Startdatei ohne Signatur ab','BEREIT' not in a);print('      ',re.sub(r'[? \n]{9,}',' ',a)[:200])
aus();op('sec',to=1);an();a=warte('BEREIT 3',200);ck('ohne Secure Boot startet sie',bool(a));taste(35);warte('ZWEITE STUFE grub',30);aus();op('sec',to=3);an();a=zeig(warte('BEREIT 4',200));ck('signierte Startkette läuft weiter','SECURE BOOT 1' in a and sauber(a))
aus();op('sec',to=1);an();warte('BEREIT 5',200);x=len(nv()[0]['dbx'][1]);taste(32);ck('Sperrliste ergänzt',bool(warte('SPERRLISTE ERGAENZT',30)));time.sleep(2);y=len(nv()[0]['dbx'][1]);taste(19);warte('BEREIT 6',200);time.sleep(2);z=nv()[0]['dbx'][1];ck('gilt ab dem Neustart',y==x and len(z)==x+76 and z[-32:]==b'\x77'*32)
taste(18);ck('Baustein gelöscht',bool(warte('ALLES GELOESCHT',30)));time.sleep(2);n1,h=nv();ck('die Platte behält alles',n1['KvGut'][1]==b'zweite' and 'PK' in n1);taste(19);a=zeig(warte('BEREIT 7',200));n1,h=nv();ck('Neustart nach dem Löschen',bool(a) and all(n1.get(s)==(n0[s] if s!='dbx' else (n0[s][0],z)) for s in SCH))
aus();op('clone',name='k');until(lambda:vm('k')['prep']<0,90);i=vm('k')['i'];n2,h=nv();ck('Klon übernimmt die Einstellungen',n2==nv()[0] and n2['dbx'][1]==z)
q.kill();print(f'[{mode}] Fehler: {bad}');sys.exit(bad>0)
