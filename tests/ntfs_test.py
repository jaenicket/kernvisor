"""Liest ISO-Dateien aus echten NTFS-Abbildern (mkntfs und ntfs-3g) mit dem Code des Hosts, prüft Sonderfälle und beschädigt die Abbilder zufällig.
Aufruf als root: ntfs_test.py [Zahl der Beschädigungen je Abbild]   benötigt ntfs-3g, /tmp/testos.iso und /tmp/apict.iso. Lässt /tmp/ntfst-a.img und -c.img für fat_test.py zurück"""
import subprocess,os,sys,random,shutil,time
P='/tmp/ntfst-';M=P+'m';os.makedirs(M,exist_ok=True);bad=0;N=int(sys.argv[1]) if len(sys.argv)>1 else 3000;random.seed(5)
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
def sh(*a,**k):
    r=subprocess.run(a,capture_output=True,text=True,**k)
    if r.returncode:raise SystemExit(f'{a}: {r.stdout}{r.stderr}')
    return r.stdout
A,B='/tmp/testos.iso','/tmp/apict.iso';F=P+'fuzz'
sh('gcc','-g','-O1','-w','-fsanitize=address,undefined','-fno-sanitize=alignment','-I../src','-o',F,'ntfs_fuzz.c','../src/fat.c','../src/ntfs.c')
run=lambda *a:subprocess.run([F,*map(str,a)],capture_output=True,text=True)
class im:                                            # Abbild anlegen, einhängen, füllen
    def __init__(s,n,mb,*o,part=False,mopt=''):
        s.f=P+n+'.img';open(s.f,'wb').truncate(mb<<20);s.dev=s.f
        if part:
            sh('sfdisk','-q',s.f,input='2048,,07\n');s.vol=s.f+'.v';open(s.vol,'wb').truncate((mb-1)<<20)
        else:s.vol=s.f
        sh('mkntfs','-F','-Q','-L','Stick',*o,s.vol);s.part=part;s.mopt=mopt
    def __enter__(s):sh('ntfs-3g',s.vol,M,*(['-o',s.mopt] if s.mopt else []));return s
    def __exit__(s,*a):
        sh('umount',M)
        for _ in range(50):
            if subprocess.run(['fuser','-s',s.vol]).returncode:break
            time.sleep(.1)
        if s.part:sh('dd',f'if={s.vol}',f'of={s.f}','bs=1M','seek=1','conv=notrunc,sparse','status=none');os.unlink(s.vol)
cp=lambda a,b:shutil.copyfile(a,M+'/'+b)
def liste(i):r=run(i.f,'liste');ck('ohne Fehler im Speicherzugriff',r.returncode==0) or print(r.stdout,r.stderr[-3000:]);return r.stdout
gleich=lambda i,n,f:run(i.f,'gleich',n,f).stdout.strip().split('\n')[-1]=='GLEICH'
# a: wie ein normaler Stick, eine Partition
with im('a',300,part=True) as i:
    os.makedirs(M+'/Betriebssysteme/Linux/Neu/zu tief');os.makedirs(M+'/System Volume Information');cp(A,'Betriebssysteme/Linux/Ein Testsystem für Übungen 24.04 LTS mit langem Namen.iso');cp(B,'KLEIN.ISO');cp(B,'Betriebssysteme/Linux/Neu/drei.iso');cp(B,'Betriebssysteme/Linux/Neu/zu tief/vier.iso')
    cp(B,'geloescht.iso');os.unlink(M+'/geloescht.iso');cp(B,'System Volume Information/versteckt.iso');open(M+'/winzig.iso','wb').write(b'x'*500);cp(B,'kein.isox');os.makedirs(M+'/ordner.iso')
    os.makedirs(M+'/voll')
    for n in range(3000):open(M+f'/voll/Eine Datei mit etwas längerem Namen {n:05}.txt','w')
    cp(B,'voll/mitten.iso')
    for n in range(0,3000,3):os.unlink(M+f'/voll/Eine Datei mit etwas längerem Namen {n:05}.txt')
t=liste(i);print(t);ck('genau die erwarteten Dateien',sorted(l.rsplit(' ',2)[0] for l in t.strip().split('\n'))==sorted(['Ein Testsystem für Übungen 24.....iso','KLEIN.ISO','drei.iso','mitten.iso']))
ck('Inhalt gleich',gleich(i,'KLEIN.ISO',B) and gleich(i,'mitten.iso',B) and gleich(i,'Ein Testsystem für Übungen 24.....iso',A));a=i
# b: große Cluster, ohne Partitionstabelle, komprimierte, lückenhafte und verschlüsselte Dateien
with im('b',200,'-c','65536') as i:cp(A,'gross.iso')
ck('Cluster mit 64 KiB','gross.iso' in liste(i) and gleich(i,'gross.iso',A));b=i
with im('c',200,mopt='compression') as i:
    os.makedirs(M+'/k');os.setxattr(M+'/k','system.ntfs_attrib_be',b'\0\0\x08\0');open(M+'/k/komprimiert.iso','wb').write(b'\0'*200000+open(B,'rb').read())
t=liste(i);ck('komprimierte Datei wird erklärt','HINWEIS komprimiert.iso übersprungen: komprimiert' in t and '\nkompr' not in t) or print(t);c=i
with im('d',200) as i:
    with open(M+'/luecke.iso','wb') as f:f.write(open(B,'rb').read());f.seek(8<<20,1);f.write(b'ende')
t=liste(i);ck('Datei mit Lücken wird erklärt','HINWEIS luecke.iso übersprungen: ' in t and '\nluecke' not in t) or print(t)
# e: kleinste Cluster, nur noch kleine Lücken frei: Die Listen der Dateien verteilen sich auf viele Einträge der MFT
with im('e',220,'-c','512','-z','1') as i:
    n=0
    try:
        while True:
            with open(M+f'/x{n}','wb',0) as f:f.write(b'x'*2048)
            n+=1
    except OSError:pass
    for k in range(0,n-50,2):
        if os.path.exists(M+f'/x{k}'):os.unlink(M+f'/x{k}')
    d=open(A,'rb').read();open(P+'mittel','wb').write(d[:12<<20]);cp(B,'warm');shutil.copyfile(P+'mittel',M+'/zerstückelt.iso');cp(A,'splitter.iso')
t=liste(i);m=[l.split() for l in t.split('\n') if l.startswith('zerst')];ck(f'Datei in {m and m[0][2]} Bruchstücken',gleich(i,'zerstückelt.iso',P+'mittel') and int(m[0][2])>400) or print(t);ck('zu viele Bruchstücke werden erklärt','HINWEIS splitter.iso übersprungen: zu stark zerstückelt' in t) or print(t);e=i;os.unlink(P+'mittel')
# g: die MFT selbst ist zerstückelt
with im('g',220,'-c','1024','-z','1') as i:
    fill=0
    try:
        while True:
            with open(M+f'/block{fill}','wb',0) as f:
                if f.write(b'y'*(256<<10))<256<<10:break
            fill+=1
    except OSError:pass
    os.unlink(M+f'/block{fill}');[os.unlink(M+f'/block{n}') for n in range(0,fill,2)]
    try:
        for n in range(60000):
            
            with open(M+f'/d{n}','wb',0) as f:f.write(b'z'*(3000 if n%3 else 700))
    except OSError:pass
    for n in range(1,fill,2):os.unlink(M+f'/block{n}')
    os.makedirs(M+'/spät');cp(B,'spät/hinten.iso')
t=liste(i);ck('zerstückelte MFT',gleich(i,'hinten.iso',B)) or print(t);print('       ',subprocess.run(['ntfsinfo','-v','-i','0',i.f],capture_output=True,text=True).stdout.count('VCN:'),'Teile laut ntfsinfo');g=i
# h: Sektoren und MFT-Einträge mit 4096 Bytes
with im('h',200,'-s','4096') as i:cp(B,'vierk.iso')
ck('MFT-Einträge mit 4 KiB',gleich(i,'vierk.iso',B)) or print(liste(i));h=i
d=bytearray(512);d[3:11]=b'-FVE-FS-';d[510:]=b'\x55\xaa';open(P+'bl.img','wb').write(d+bytes(1<<20));ck('BitLocker wird erklärt','BitLocker' in run(P+'bl.img','liste').stdout)
# Beschädigungen, vier Abläufe gleichzeitig
ps=[(n,s,subprocess.Popen([F,x.f,'kaputt',str(s),str(N)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)) for s,(n,x) in enumerate((('a',a),('e',e),('g',g),('h',h)))]
for n,s,p in ps:o,r=p.communicate();ck(f'Abbild {n}: {o.strip()}',p.returncode==0) or print(r[-3000:])
for x in 'bdegh':os.unlink(P+x+'.img')
os.unlink(P+'bl.img');print('Fehler:',bad);sys.exit(bad>0)
