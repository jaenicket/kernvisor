"""Gefälschter Inhalt eines TPM, wie er in einer veränderten Sicherungsdatei stehen könnte: Der Host und die übrigen VMs laufen weiter, nur das TPM dieser VM meldet einen Fehler.
Aufruf: tpm_forge_test.py [Anzahl der Fälschungen]."""
import sys;ANZ=int((sys.argv+['12'])[1]);sys.argv=['tpm_forge_test.py','e1000e-tpmfalsch'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")];exec(src)
import zlib,random
def login():global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('MAC-Adresse',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda op,i,**k:req('POST',f'/api/vm?op={op}&i={i}'+''.join(f'&{a}={b}' for a,b in k.items()),b'')
def neu(n,**k):r=req('POST',f'/api/new?name={n}&mem=512&disk=64'+''.join(f'&{a}={b}' for a,b in k.items()),b'');i=json.loads(r[1])['i'];until(lambda:vm(n)['prep']<0);return i
L=512+16384;protokoll=lambda:req('GET','/api/log')[1].decode()
def plaetze():                                  # Anfang der gültigen Kopien des TPM-Speichers im Abbild des Datenträgers
    a=[]
    with open(disk,'rb') as f:
        f.seek(0,2);n=f.tell()
        for o in range(0,n,4096):
            f.seek(o)
            if f.read(8)==b'KVTPM001':a.append(o)
    return a
def lies(o):
    with open(disk,'rb') as f:f.seek(o);return f.read(L)
def schreib(nv):                                # beide Kopien mit richtiger Prüfsumme, also vom Host nicht als beschädigt erkennbar
    with open(disk,'r+b') as f:
        for k,o in enumerate(orte):h=bytearray(512);h[:8]=b'KVTPM001';struct.pack_into('<II',h,12,1000+k,len(nv));struct.pack_into('<I',h,8,zlib.crc32(h+nv));f.seek(o);f.write(h+nv)
z=neu('zeuge',guest=0);do('start',z);ck('Zeuge läuft',until(lambda:vm('zeuge')['state']==1,10))
i=neu('u',guest=1,uefi=1,sec=1);do('start',i);until(lambda:len(plaetze())>0,40);time.sleep(6);do('stop',i);until(lambda:vm('u')['state']!=1,10)
a=protokoll();orte=plaetze()
if len(orte)==1:orte.append(orte[0]+65536 if struct.unpack_from('<I',lies(orte[0]),12)[0]%2==0 else orte[0]-65536)
gut=max((lies(o) for o in orte[:2]),key=lambda b:struct.unpack_from('<I',b,12)[0] if b[:8]==b'KVTPM001' else 0)[512:];ck('fabrikneues TPM ohne Fehler',len(orte)==2 and 'TPM' not in a)
p=gut.find(struct.pack('<IHBBBB',4,4,3,0,0,0)[:7]);ck('Verzeichnis der PCR-Bänke gefunden',p>0);random.seed(7);erg={}
def lauf(n,nv,soll=None):
    vor=protokoll().count('Ihr TPM');schreib(nv);do('start',i);t=time.time();ok=until(lambda:vm('u')['state']==1,10);time.sleep(5)
    neu_=[x for x in protokoll().splitlines() if 'Ihr TPM' in x][vor:];r=neu_[-1].split('Ihr TPM ')[1] if neu_ else 'kein Fehler';erg[r.split('(')[0]]=erg.get(r.split('(')[0],0)+1
    lebt=ok and vm('zeuge')['state']==1 and not vm('zeuge')['err'];do('stop',i);lebt&=until(lambda:vm('u')['state']!=1,10);ck(f'{n}: Host und Zeuge laufen weiter, TPM: {r}',lebt and (soll is None or soll in r))
b=bytearray(gut);struct.pack_into('<I',b,p,0xFFFFFFFF);lauf('4 Milliarden PCR-Bänke',bytes(b),'einen inneren Fehler')
lauf('nur Nullen',bytes(16384));lauf('Zufall',random.randbytes(16384),'angehalten')
for n in range(ANZ):
    b=bytearray(gut)
    for _ in range(60):o=random.randrange(1500)*4;struct.pack_into('<I',b,o,random.choice([0xFFFFFFFF,0x7FFFFFFF,0xFFFF,0x10000,0x4000,random.getrandbits(32)]))
    lauf(f'Fälschung {n+1}',bytes(b))
lauf('wieder der echte Inhalt',gut,'kein Fehler');print('      ',erg)
q.kill();print(f'Fehler: {bad}');sys.exit(bad>0)
