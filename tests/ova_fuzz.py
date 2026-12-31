"""Zufällig beschädigte OVA-Dateien gegen den Leser des Hosts, mit Prüfung aller Speichergrenzen. Vier Läufe nebeneinander.
Aufruf: ova_fuzz.py [Runden je Datei]   (braucht nur gcc)"""
import sys,subprocess,os;os.environ["ASAN_OPTIONS"]="detect_leaks=0";N=(sys.argv+['3000'])[1]
s=open('ova_test.py').read();g={'__name__':'x'};exec('import random,struct,zlib,hashlib,tarfile,io\n'+s[s.index("def vmw("):s.index("R=random.Random(5)")],g)
import random;R=random.Random(4);d=bytearray(3<<20);d[:200000]=b'Text und Zahlen 123 '*10000;d[900000:1100000]=R.randbytes(200000);d=bytes(d);o=g['ovf']([('a.vmdk',3<<20,''),('b.vmdk',1<<20,'')],efi=True,nic=2);a=g['vmw'](d);b=g['vmw'](d[:1<<20],g=16,mix=True);l=[('x.ovf',o),('a.vmdk',a),('b.vmdk',b)];F=[]
for n,z in(('1',g['ar'](l+[('x.mf',g['mf'](l))])),('2',g['ar']([l[0],('x.mf',g['mf'](l,'SHA256'))]+l[1:],g['tarfile'].GNU_FORMAT)),('3',g['ar']([('ein-langer-name/'*8+'x.ovf',o)]+l[1:],g['tarfile'].PAX_FORMAT))):open(f'/tmp/ofz{n}.ova','wb').write(z);F.append(f'/tmp/ofz{n}.ova')
B='../build/bearssl';subprocess.run(['gcc','-std=gnu11','-O1','-g','-w','-I../src',f'-I{B}/inc','-U_FORTIFY_SOURCE','-fno-strict-aliasing','-no-pie','-fno-pie','-fsanitize=address,undefined','-fno-sanitize=alignment','-o','/tmp/ofz','ova_fuzz.c','../src/ova.c','../src/zip.c',f'{B}/libbearssl.a'],check=True)
P=[subprocess.Popen(['/tmp/ofz',N,str(k),*F],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True) for k in range(4)];bad=0
for p in P:t=p.communicate()[0];bad+=p.returncode!=0 or 'runtime error' in t;print('      ',t[:1800].strip())
print('OK     keine Grenze verletzt' if not bad else 'FEHLER beim Lesen beschädigter Dateien');sys.exit(bad>0)
