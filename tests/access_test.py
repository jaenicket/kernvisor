"""Rechte je VM: Was ein Konto mit ausgewählten VMs sieht und bedient, auch auf Umwegen.   Aufruf: access_test.py"""
import sys;src=open('user_test.py').read().replace("'e1000-user'","'e1000e-access'");exec(src[:src.index("A=login()")])
A=login();a=lambda p,b=b'',k=None:als(k or A,'POST','/api/'+p,b)[0]
zst=lambda k:json.loads(als(k,'GET','/api/state')[1]);names=lambda k:sorted(v['name'] for v in zst(k)['vms'])
neu=lambda n:json.loads(als(A,'POST',f'/api/new?name={n}&mem=128&disk=32&guest=0')[1])['i']
I=[neu(n) for n in('eins','zwei','drei')];jar['k']=A;until(lambda:all(v['prep']<0 for v in st()['vms']))
mac=lambda:{v['name']:v['mac'] for v in zst(A)['vms']};M=mac()
ck('Konten anlegen',[a('usernew?name=alle&role=1',b'passwort-1'),a('usernew?name=teil&role=1&only=1',b'passwort-1'),a('usernew?name=gast&role=0&only=1',b'passwort-1'),a('usernew?name=chefin&role=2&only=1',b'passwort-1')]==[200]*4)
L,T,G,C=[login(n,'passwort-1') for n in('alle','teil','gast','chefin')];U={u['name']:u['u'] for u in zst(A)['users']}
ck('Startwerte: alle, keine, keine, Verwaltung sieht immer alle',[names(k) for k in(L,T,G,C)]==[['drei','eins','zwei'],[],[],['drei','eins','zwei']] and [zst(k)['me']['only'] for k in(L,T,G,C)]==[0,1,1,0])
gib=lambda n,*v,o=1,k=None:a(f'uservms?u={U[n]}&only={o}','\n'.join(M.get(x,x) for x in v).encode(),k)
ck('Freigabe wirkt in der laufenden Sitzung',gib('teil','zwei')==200 and names(T)==['zwei'] and gib('gast','eins','drei')==200 and names(G)==['drei','eins'])
u=next(u for u in zst(A)['users'] if u['name']=='gast');ck('Verwaltung sieht die Freigaben',u['only']==1 and u['vms']==1<<I[0]|1<<I[2] and all('vms' not in x for x in(zst(T)['me'],)) and 'users' not in zst(T))
ck('Freigabe nur mit Verwaltungsrechten',[gib('teil','eins',k=k) for k in(L,T,G)]==[403]*3 and gib('teil',o=0,k=T)==403 and names(T)==['zwei'])
ck('eigenes Konto bleibt geschützt',gib('chefin','eins',k=C)==409)
vor=[u for u in zst(A)['users']]
ck('unklare Angaben ändern nichts',[gib('teil',*x) for x in(['52:54:00:00:00:00'],['eins','quatsch'],[M['eins'][:16]],[M['eins']+'0'],['eins','','zwei'],[M['eins'].upper()] if M['eins'].upper()!=M['eins'] else ['x'],['x'*400])]==[409]*7 and [u for u in zst(A)['users']]==vor and a('uservms?u=99&only=0')==409)
# Jede Anfrage auf eine nicht freigegebene, eine freigegebene und eine Stelle ohne VM. Die ersten und letzten müssen gleich aussehen.
R=[('GET','stats?i={}'),('GET','stats?i={}&r=1'),('GET','screen?i={}&v=3'),('GET','screen?i={}&v=3&full=1')]+[('POST',x) for x in('keys?i={}','mouse?i={}','text?i={}')]+[('POST',f'vm?op={o}&i={{}}') for o in('down','stop','hold','discard','cd&to=0','start')]
bad_=[]
for m,p in R:
    h=als(T,m,'/api/'+p.format(I[0]))[:2];l=als(T,m,'/api/'+p.format(9))[:2];f=als(T,m,'/api/'+p.format(I[1]))[:2]
    if h!=l or h[0]!=409 or b'Diese VM gibt es nicht mehr' not in h[1] or b'Diese VM gibt es nicht mehr' in f[1] or f[0]==403:bad_.append((p,h[0],l[0],f[0]))
print(*bad_);ck(f'{len(R)} Anfragen auf fremde, eigene und fehlende VMs',not bad_)
z={v['name']:v['state'] for v in zst(A)['vms']};ck('nur die eigene VM wurde gestartet',z=={'eins':0,'zwei':1,'drei':0});print(z)
for x in(f'i={I[1]}&i={I[0]}',f'i=0{I[0]}',f'i=%3{I[0]}',f'i=-{16-I[0]}',f'i={2**32+I[0]}',f'I={I[0]}',f'xi={I[0]}',''):
    als(T,'POST','/api/vm?op=start&'+x);als(T,'POST','/api/vm?'+x+'&op=start')
time.sleep(1);ck('ungewöhnliche Schreibweisen erreichen keine fremde VM',{v['name']:v['state'] for v in zst(A)['vms']}==z)
ck('Protokoll nur für Konten mit allen VMs',[als(k,'GET','/api/log')[0] for k in(T,G,L,A)]==[403,403,200,200])
ck('Auslastung des Hosts bleibt sichtbar',als(T,'GET','/api/stats?i=16')[0]==200)
ck('Rolle gilt weiterhin',als(G,'POST',f'/api/vm?op=start&i={I[0]}')[0]==403 and als(T,'POST',f'/api/vm?op=delete&i={I[1]}')[0]==403)
ck('Umbenennen behält die Freigabe',a(f'vm?op=rename&i={I[1]}&name=zwo')==200 and names(T)==['zwo'])
a(f'vm?op=stop&i={I[1]}');r=als(A,'POST',f'/api/vm?op=clone&i={I[1]}&name=klon');ck('ein Klon ist nicht freigegeben',r[0]==200 and names(T)==['zwo'] and 'klon' in names(L));jar['k']=A;until(lambda:vm('klon')['prep']<0,60)
# Eine neue VM an derselben Stelle
ck('gelöschte VM verschwindet',a(f'vm?op=delete&i={I[1]}')==200 and names(T)==[] and next(u for u in zst(A)['users'] if u['name']=='teil')['vms']==0)
j=neu('neu');ck('eine neue VM an derselben Stelle bleibt verborgen',j==I[1] and names(T)==[] and als(T,'POST',f'/api/vm?op=start&i={j}')[0]==409 and names(L)==['drei','eins','klon','neu'])
ck('Auswahl von vorhin trifft nicht die neue VM',gib('teil','zwei')==409 and names(T)==[])
# Rolle und Zugriff zusammen
ck('Verwaltungsrolle hebt die Auswahl auf, danach gilt sie wieder',a(f"userrole?u={U['gast']}&role=2")==200 and len(names(G))==4 and a(f"userrole?u={U['gast']}&role=0")==200 and names(G)==['drei','eins'])
ck('wieder alle VMs',gib('teil',o=0)==200 and len(names(T))==4 and zst(T)['me']['only']==0 and als(T,'GET','/api/log')[0]==200);M=mac()
ck('leere Auswahl und alle ausgewählt',gib('teil')==200 and names(T)==[] and gib('teil',*M)==200 and len(names(T))==4 and zst(T)['me']['only']==1);gib('teil','drei')
ck('gelöschtes Konto hinterlässt keine Freigabe',a(f"userdel?u={U['alle']}")==200 and a('usernew?name=frisch&role=1&only=1',b'passwort-1')==200 and names(login('frisch','passwort-1'))==[])
time.sleep(1);q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',50);until(lambda:req('GET','/api/state')[0]==401,20)
A=login();T,G=login('teil','passwort-1'),login('gast','passwort-1');ck('Freigaben überstehen den Neustart',names(T)==['drei'] and names(G)==['drei','eins']);l=als(A,'GET','/api/log')[1].decode()
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
