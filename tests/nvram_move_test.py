"""Geschützte UEFI-Einstellungen beim Anhalten, beim Umzug im Betrieb und in Snapshots mit Arbeitsspeicher: Die Sperre und der Stand dahinter wandern mit.
Aufruf: nvram_move_test.py virtio | ide   Braucht /tmp/tpmos28.iso aus mktpmos.sh"""
import sys;src=open('tpm_move_test.py').read().replace('/tmp/tpmos.iso','/tmp/tpmos28.iso').replace("'t'+mode","'n'+mode");a=src.index("ck('VM mit TPM'");u0=src.index('def umzug');u1=src.index('for k in range(int(os.environ.get(');UMZUG=src[u0:u1].replace('>r1[0]','>=r1[0]');exec(src[:a])
ck('VM angelegt',A.req('POST',f'/api/new?name=u&mem=512&disk=300&guest=2&compat={int(mode=="ide")}&uefi=1&sec=1&vcpu=2',b'')[0]==200 and until(lambda:A.vm('u')['prep']<0,60));A.op('u','start');ck('Installation in der VM',warte(A,'u','INSTALLATION FERTIG'));taste(A,'u',19);ck('Start von der Festplatte',warte(A,'u','BEREIT 1'))
time.sleep(2);taste(A,'u',48);ck('Variablen angelegt',warte(A,'u','ANGELEGT zweite',40));meld=lambda h:h.log().count('geschützte UEFI-Einstellungen verändert')
def halt(h):h.op('u','hold');x=until(lambda:h.vm('u')['sus']==1,60);h.op('u','start');return x and until(lambda:h.vm('u')['state']==1,60)
def pruefe(h,n,m):taste(h,'u',19);a=warte(h,'u',f'BEREIT {n}');time.sleep(2);taste(h,'u',47);z=warte(h,'u','FREMDE VARIABLEN',30);return bool(a) and 'FREMDE VARIABLEN 0' in z and 'GUT zweite' in z and meld(h)==m
taste(A,'u',30);ck('Angriff ausgeführt',warte(A,'u','ANGRIFF FERTIG',40));ck('nach dem Angriff angehalten und fortgesetzt',halt(A) and meld(A)==0);ck('Neustart danach: Einstellungen wiederhergestellt',pruefe(A,2,1))
ck('Snapshot mit Arbeitsspeicher',A.op('u','snap&name=s&mem=1')==200 and until(lambda:'sn' not in A.vm('u'),120));taste(A,'u',30);warte(A,'u','ANGRIFF FERTIG',40);A.op('u','stop');until(lambda:A.vm('u')['state']!=1);s=A.vm('u')['snaps'][0]
A.op('u',f"revert&s={s['s']}&mem=1");until(lambda:A.vm('u')['prep']<0 and A.vm('u')['sus']==1,120);A.op('u','start');until(lambda:A.vm('u')['state']==1,60);n=meld(A);ck('Snapshot zurückgesetzt, Neustart ohne Fremdes',pruefe(A,3,n))
taste(A,'u',30);ck('noch ein Angriff',warte(A,'u','ANGRIFF FERTIG',40));A.op('u',f"snapdel&s={s['s']}");B=Host('b',P+1,'10.0.2.16',9);B.up();B.pw();ck('Host B läuft',until(B.login,20));runde=lambda q,n:(0,0);weiter=lambda *a,**k:True;exec(UMZUG)
if umzug(A,B,'10.0.2.15','u'):ck('nach dem Umzug: Neustart auf Host B ohne Fremdes',pruefe(B,4,1))
fertig=True;[h.q.kill() for h in(A,B)];print(f'[{mode}] Fehler: {bad}');sys.exit(bad>0)
