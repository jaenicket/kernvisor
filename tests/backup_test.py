"""VMs sichern und wiederherstellen: Rundreise mit Vergleich jedes Sektors, Sperren, Abbrüche, beschädigte Dateien, Stromausfall.
Aufruf: backup_test.py [e1000 | e1000e | igb]"""
import sys;dev=(sys.argv+['e1000'])[1];sys.argv=['backup_test.py',dev+'-sicherung'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")];exec(src)
import zlib,mmap
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda op,i,**k:req('POST',f'/api/vm?op={op}&i={i}'+''.join(f'&{a}={b}' for a,b in k.items()),b'')
def lage(n):                                    # Anfang und Länge der Platte und der UEFI-Einstellungen im Abbild des Datenträgers
    m=open(disk,'rb');base=135168*512;best=None
    for j in(0,1):
        m.seek(base+j*4096);b=m.read(2048);c=b[:8]+bytes(4)+b[12:]
        if b[:8]==b'KVSTORE1':
            s=struct.unpack_from('<I',b,28)[0]
            if best is None or s>best[0]:best=(s,b)
    b=best[1]
    for k in range(16):
        o=32+k*64
        if b[o] and b[o+24:o+56].split(b'\0')[0].decode()==n:
            a,l=struct.unpack_from('<QQ',b,o+8);nv=struct.unpack_from('<I',b,NVO+4*k)[0];return base+a*512,l*512,base+nv*2048*512 if nv else 0
NVO=32+16*64+8*64+4+12+4+16+32+32+8+8*24
def lies(a,n):
    with open(disk,'rb') as f:f.seek(a);return f.read(n)
def neu(n,mem,d,**k):
    r=req('POST',f'/api/new?name={n}&mem={mem}&disk={d}'+''.join(f'&{a}={b}' for a,b in k.items()),b'');i=json.loads(r[1])['i'];until(lambda:vm(n)['prep']<0);return i
def sichern(i):r=req('GET',f'/api/export?i={i}',t=120);return r
def ein(n,b,t=120):return req('POST',f'/api/import?name={n}',b,t=t)
def rec(k,a,d=b''):h=struct.pack('<IIQI',k,len(d),a,zlib.crc32(d) if d else 0);return h+struct.pack('<I',zlib.crc32(h))+d
def kopf(b):h=bytearray(b[:512]);h[8:12]=bytes(4);h[8:12]=struct.pack('<I',zlib.crc32(h));return bytes(h)
def lesen(b):                                   # unabhängiger Leser des Dateiformats
    assert b[:8]==b'KVBACKUP' and kopf(b)==b[:512];n=struct.unpack_from('<Q',b,16)[0]*512;o=bytearray(n);nv=bytearray();p=512;c=0
    while True:
        k,l,a,cr,hc=struct.unpack_from('<IIQII',b,p);assert zlib.crc32(b[p:p+20])==hc;d=b[p+24:p+24+l];p+=24+l;assert not l or zlib.crc32(d)==cr
        if k==1:o[a*131072:a*131072+l]=d;c+=1
        elif k==3:nv+=d
        elif k==4:assert a==c and p==len(b);return o,nv
i=neu('quelle',128,301);m=neu('muell',128,700);a,l,_=lage('muell')
with open(disk,'r+b') as f:f.seek(a);[f.write(b'\xA5'*1048576) for _ in range(l>>20)]
do('delete',m)
do('start',i);ck('VM läuft',see(i,'Start Nr. 1[^0-9]'))
ck('laufende VM: Sichern geht, OVA erst nach dem Ausschalten',do('backup',i)[0]==200 and do('ova',i)[0]==409)
typ=lambda i,s:req('POST',f'/api/text?i={i}',s.encode())
typ(i,'head -c 20000000 /dev/urandom > zufall; md5sum zufall > summe; sync; echo gemacht-$((1+1)); poweroff\r');ck('Daten geschrieben',until(lambda:vm('quelle')['state']!=1,60))
t=time.time();s,b,_=sichern(i);ck('Sicherung geladen',s==200);print(f'       {len(b)>>20} MB in {time.time()-t:.1f} s');ck('leere Bereiche fehlen in der Datei',20e6<len(b)<60e6)
a,l,_=lage('quelle');o=lies(a,l);x,nv=lesen(b);ck('Datei enthält jeden Sektor unverändert',bytes(x)==o and not nv)
f0=st()['dsfree'];t=time.time();r=ein('zurueck',b);ck('Wiederherstellung angenommen',r[0]==200);ck('Hintergrundarbeit abgeschlossen',until(lambda:vm('zurueck')['prep']<0,60));print(f'       {time.time()-t:.1f} s')
a2,l2,_=lage('zurueck');ck('wiederhergestellte Platte stimmt in jedem Sektor überein',l2==l and a2!=a and lies(a2,l2)==o);w=vm('zurueck')
ck('eigene MAC-Adresse, gleiche Werte',w['mac']!=vm('quelle')['mac'] and w['mem']==128 and w['disk']==301 and not w['auto'])
j=w['i'];do('start',j);ck('VM startet mit ihren Daten',see(j,'Start Nr. 2[^0-9]'));typ(j,'md5sum -c summe\r');ck('Prüfsumme im Gastsystem',see(j,'zufall: OK',30));do('stop',j)
do('delete',j);ck('Platz ist wieder frei',st()['dsfree']==f0)
# beschädigte und gefälschte Dateien
def weg(n,d,wort=''):
    r=ein('kaputt',d);ok=r[0]==409 and wort in r[1].decode() and not vm('kaputt') and st()['dsfree']==f0;ck(n+' wird abgelehnt',ok)
    if not ok:print(r[:2],vm('kaputt'),st()['dsfree'],f0)
z=bytearray(b);z[len(b)//2]^=1;weg('verändertes Byte',bytes(z),'beschädigt');weg('abgeschnittene Datei',b[:-24],'unvollständig');weg('mitten im Inhalt abgeschnitten',b[:len(b)//3],'unvollständig');weg('Anhang',b+b'x'*30,'beschädigt');weg('fremde Datei',os.urandom(99999),'keine KernVisor')
p=512+24+struct.unpack_from('<I',b,516)[0];weg('fehlendes Stück',b[:512]+b[p:],'beschädigt')
h=bytearray(b[:512]);D1=os.urandom(131072);nb=(301*2048+255)//256
h2=lambda f,v,o:kopf(bytes(h[:o])+struct.pack(f,v)+bytes(h[o+struct.calcsize(f):]))
weg('Platte über 2 TB',h2('<Q',2**40,16)+rec(4,0),'2 TB');weg('riesige Plattengröße',h2('<Q',2**64-1,16)+rec(4,0),'2 TB');weg('Platte größer als der Datenspeicher',h2('<Q',2**31,16)+rec(4,0),'Platz');weg('zu wenig Arbeitsspeicher',h2('<I',2,24)+rec(4,0),'Arbeitsspeicher');weg('unbekannte Geräteart',h2('<B',7,64)+rec(4,0),'beschädigt');weg('neuere Fassung',h2('<I',3,12)+rec(4,0),'neueren')
h3=lambda d2,v=2,d1=301*2048:kopf(bytes(h[:12])+struct.pack('<IQ',v,d1)+bytes(h[24:65])+b'\1'+struct.pack('<Q',d2)+bytes(h[74:]))      # Kopf mit zweiter Festplatte
for n,k,w in(('zweite Platte über 2 TB',h3(2**40),'2 TB'),('zusammen über 2 TB',h3(2**32-2048),'2 TB'),('riesige zweite Platte',h3(2**64-1),'2 TB'),('zweite Platte ohne erste',h3(40960,2,0),'beschädigt'),('zweite Platte im alten Format',h3(40960,1),'beschädigt'),('zweite Platte größer als der Datenspeicher',h3(2**31),'Platz'),('winzige zweite Platte',h3(100),'16 MB')):weg(n,k+rec(4,0),w)
weg('Block hinter dem Ende der zweiten Platte',h3(40960)+rec(1,nb+160,os.urandom(131072))+rec(4,1),'beschädigt')
K=kopf(b);weg('Block hinter dem Ende',K+rec(1,nb,D1)+rec(4,1),'beschädigt');weg('weit entfernter Block',K+rec(1,2**63,D1)+rec(4,1),'beschädigt');weg('doppelter Block',K+rec(1,5,D1)+rec(1,5,D1)+rec(4,2),'beschädigt');weg('zu langer Block',K+rec(1,5,D1+D1)+rec(4,1),'beschädigt');weg('UEFI-Daten ohne UEFI',K+rec(3,0,D1)+rec(4,0),'beschädigt');weg('unbekannte Stückart',K+rec(9,0)+rec(4,0),'beschädigt')
ck('ungültiger Name wird abgelehnt',ein('a/b',b)[0]==409);ck('ohne Anmeldung kein Zugriff',req('GET',f'/api/export?i={i}',ck_=False)[0]==401 and req('POST','/api/import?name=x',b[:9000],ck_=False)[0]==401)
# Abbruch und Sperren. Der Empfänger liest nicht weiter, die Sicherung bleibt dadurch offen
def offen():
    k=tls(20);k.sendall(f'GET /api/export?i={i} HTTP/1.1\r\nHost: x\r\nCookie: kvsitzung={jar["k"]}\r\n\r\n'.encode());d=b''
    while len(d)<300000:d+=k.recv(65536)
    return k
k=offen();ck('während der Sicherung gesperrt',all(do(o,i)[0]==409 for o in('delete','backup','ova')) and sichern(i)[0]==409);ck('Einschalten geht trotzdem',do('start',i)[0]==200 and do('stop',i)[0]==200);k.close();ck('nach dem Abbruch wieder frei',until(lambda:do('backup',i)[0]==200,45))
def halb(n):
    k=tls(20);k.sendall(f'POST /api/import?name={n} HTTP/1.1\r\nHost: x\r\nX-KernVisor: 1\r\nContent-Length: {len(b)}\r\nCookie: kvsitzung={jar["k"]}\r\n\r\n'.encode()+b[:len(b)//2]);until(lambda:vm(n),20);return k
k=halb('halb');h_=vm('halb');ck('VM erscheint schon während der Übertragung',h_ and h_['prep']>=0);ck('Löschen und zweite Wiederherstellung warten',do('delete',h_['i'])[0]==409 and ein('noch',b)[0]==409);k.close();ck('Abbruch der Übertragung räumt auf',until(lambda:not vm('halb') and st()['dsfree']==f0,45))
# UEFI-Einstellungen und Platte in krummer Größe
u=neu('uefi',256,20,guest=1,uefi=1);do('start',u);time.sleep(12);do('stop',u);s,bu,_=sichern(u);x,nv=lesen(bu);a,l,n1=lage('uefi');ck('Sicherung enthält die UEFI-Einstellungen',len(nv)==0x84000 and lies(n1,0x84000)==nv and b'_FVH' in nv[:64])
ein('uefi2',bu);until(lambda:vm('uefi2')['prep']<0);a,l,n2=lage('uefi2');ck('UEFI-Einstellungen wiederhergestellt',n2 not in(0,n1) and lies(n2,0x84000)==nv and vm('uefi2')['uefi']==1)
kr=kopf(bytes(h[:16])+struct.pack('<Q',40001)+bytes(h[24:]));L=os.urandom((40001-156*256)*512);r=ein('krumm',kr+rec(1,3,D1)+rec(2,77)+rec(1,156,L)+rec(4,2));until(lambda:vm('krumm')['prep']<0);a,l,_=lage('krumm')
g=bytearray(40001*512);g[3*131072:4*131072]=D1;g[156*131072:]=L;ck('Platte mit ungerader Größe',r[0]==200 and l==len(g) and lies(a,l)==bytes(g))
oh=kopf(bytes(h[:16])+bytes(8)+bytes(h[24:]));ck('VM ohne Festplatte',ein('ohne',oh+rec(4,0))[0]==200 and vm('ohne')['disk']==0);s,bo,_=sichern(vm('ohne')['i']);ck('und wieder gesichert',s==200 and len(bo)==536)
# Stromausfall mitten in der Übertragung
f0=st()['dsfree'];k=halb('strom');time.sleep(1);q.kill();q=Q(v+'-s',*D,*N,mem='3072',uefi=uefi);menu(q,1);ck('Host startet nach Stromausfall',q.wait(r'10\.0\.2\.15',60));login()
ck('unvollständige VM ist entfernt, die anderen sind da',not vm('strom') and vm('quelle') and vm('uefi2') and st()['dsfree']==f0 and 'unvollständige' in req('GET','/api/log')[1].decode());ck('danach gelingt die Wiederherstellung',ein('strom',b)[0]==200)
req('POST','/api/vm?op=start&i=%d'%vm('strom')['i'],b'');ck('Start wartet auf die Hintergrundarbeit und läuft dann',see(vm('strom')['i'],'Start Nr. 2[^0-9]',60))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
