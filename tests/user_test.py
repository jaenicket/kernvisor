"""Benutzerkonten: Anmeldung, Rollen, Rechte jeder einzelnen Anfrage, Sitzungsende.   Aufruf: user_test.py"""
import sys;sys.argv=['user_test.py','e1000-user'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(n=None,p='geheim-123'):                   # liefert die Sitzung oder den Fehlercode
    time.sleep(.6);jar.clear();r=req('POST','/api/login',(p if n is None else n+'\n'+p).encode());return re.search('kvsitzung=(\\w+)',r[2])[1] if r[2] else r[0]
def als(k,m,p,b=None):jar['k']=k;return req(m,p,b if b is not None or m=='GET' else b'')
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b')
A=login();ck('admin ohne und mit Namen',len(A)==32 and len(login('admin'))==32 and len(login('ADMIN'))==32)
new_=lambda n,r,p=b'passwort-1',k=None:als(k or A,'POST',f'/api/usernew?name={n}&role={r}',p)[0]
ck('Konten anlegen',[new_('gast',0),new_('Bediener',1),new_('chefin',2)]==[200]*3)
ck('ungültige Konten',[new_('gast',0),new_('GAST',1),new_('admin',2),new_('',1),new_('a%20b',1),new_('x',3),new_('y',1,b'kurz')]==[409]*7)
G,O,C=login('gast','passwort-1'),login('bediener','passwort-1'),login('chefin','passwort-1');ck('Anmeldung aller Konten',all(len(str(x))==32 for x in(G,O,C)))
ck('andere Angaben scheitern',[login('gast','passwort-2'),login('niemand','passwort-1')]==[403,403] and login('admin','passwort-1')==403)
zst=lambda k:json.loads(als(k,'GET','/api/state')[1]);ck('Rolle im Zustand, Kontenliste nur für die Verwaltung',[zst(k)['me']['role'] for k in(G,O,C,A)]==[0,1,2,2] and ['users' in zst(k) for k in(G,O,C,A)]==[False,False,True,True] and zst(A)['me']['name']=='admin' and zst(O)['me']['name']=='Bediener')
i=json.loads(als(A,'POST','/api/new?name=eins&mem=128&disk=64&guest=0')[1])['i'];jar['k']=A;until(lambda:vm('eins')['prep']<0)
# Jede Anfrage mit der nötigen Rolle. Die Werte sind so gewählt, dass auch erlaubte Anfragen nichts Wichtiges verändern.
T=[(0,'GET','state'),(0,'GET',f'stats?i={i}'),(0,'GET','stats?i=16'),(1,'GET','log'),(1,'GET',f'screen?i={i}&v=3'),(2,'GET',f'export?i={i}'),(2,'GET','nas'),
 (1,'POST',f'vm?op=start&i={i}'),(1,'POST',f'keys?i={i}'),(1,'POST',f'mouse?i={i}'),(1,'POST',f'text?i={i}'),(1,'POST',f'vm?op=down&i={i}'),(1,'POST',f'vm?op=cd&i={i}&to=0'),(1,'POST',f'vm?op=stop&i={i}')]
T+=[(2,'POST',f'vm?op={o}&i={i}') for o in('backup','nas','bplan&days=200','auto&to=0','snap&name=%20','revert&s=99','snapdel&s=99','rename&name=%20','grow&to=1','grow&k=1&to=1','disk2&to=1','disk2del','net2&to=99','net2del','clone&name=%20','compat&to=0','uefi&to=0','mem&to=1','vcpu&to=99','net&to=99','prio&to=7','cap&to=1','quatsch','')]
T+=[(2,'POST',x) for x in('new?name=%20','nas?srv=x','nasop?op=list','netnew?name=%20','netdel?n=9','hostnet?vlan=9999','isodel?i=9','host?op=nichts','usernew?name=%20','uservms?u=99','userpw?u=99','userrole?u=99','userdel?u=99','gibtesnicht','iso?name=x','import?name=%20')]
bad_=[]
for need,m,p in T:
    for ro,k in((0,G),(1,O),(2,C)):
        c=als(k,m,'/api/'+p,b'x'*8 if p.startswith('user') else None)[0]
        if (c==403)!=(ro<need) or c==401:bad_.append((p,ro,c))
    if p.startswith('vm?op=start'):see(i,'~ ?#',60)
print(*bad_);ck(f'{len(T)} Anfragen mit drei Rollen',not bad_)
jar['k']=A;ck('Zustand danach unverändert',vm('eins') and len(st()['vms'])==1 and len(st()['users'])==3)
ck('VM löschen nur mit Verwaltungsrechten',[als(k,'POST',f'/api/vm?op=delete&i={i}')[0] for k in(G,O)]==[403,403] and vm('eins') is None or als(A,'GET','/api/state')[0]==200)
jar.clear();ck('ohne Anmeldung 401',all(req(m,'/api/'+p,None if m=='GET' else b'')[0]==401 for _,m,p in T))
# Änderungen wirken sofort
us={u['name']:u['u'] for u in zst(A)['users']};a=lambda p,b=b'',k=None:als(k or A,'POST','/api/'+p,b)[0]
ck('neue Rolle wirkt in der laufenden Sitzung',a(f"userrole?u={us['gast']}&role=1")==200 and als(G,'GET','/api/log')[0]==200 and a(f"userrole?u={us['gast']}&role=0")==200 and als(G,'GET','/api/log')[0]==403)
ck('eigenes Konto bleibt geschützt',[a(f"userrole?u={us['chefin']}&role=0",k=C),a(f"userdel?u={us['chefin']}",k=C)]==[409,409])
time.sleep(1.1);ck('eigenes Passwort ändern',a('password',b'passwort-1\npasswort-neu',O)==200 and als(O,'GET','/api/state')[0]==401 and als(A,'GET','/api/state')[0]==200 and login('Bediener','passwort-1')==403);O=login('Bediener','passwort-neu');ck('mit dem neuen Passwort',len(str(O))==32)
ck('Passwort durch die Verwaltung beendet die Sitzung',a(f"userpw?u={us['gast']}",b'passwort-3')==200 and als(G,'GET','/api/state')[0]==401);G=login('gast','passwort-3')
ck('Konto löschen beendet die Sitzung',a(f"userdel?u={us['gast']}")==200 and als(G,'GET','/api/state')[0]==401 and login('gast','passwort-3')==403)
ck('bis zu 8 Konten',[new_(f'k{n}',0) for n in range(7)]==[200]*6+[409]);jar['k']=A;ck('ältere Sitzung bleibt bei vielen Anmeldungen',als(A,'GET','/api/state')[0]==200)
q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:req('GET','/api/state')[0]==401,20)
O=login('bediener','passwort-neu');ck('Konten überstehen den Neustart',len(str(O))==32 and zst(O)['me']['role']==1 and len(zst(login())['users'])==8);l=als(login(),'GET','/api/log')[1].decode();ck('Protokoll nennt das Konto','Anmeldung von Bediener (10.0.2.2)' in l)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
