"""Wartungsmodus: im eingeschalteten Zustand startet der Host keine VMs (weder über die Weboberfläche
noch per Autostart beim Hochfahren); laufende VMs bleiben an. Geprüft werden Sperre, Autostart-Pause,
Rechte und der Bestand über den Neustart.
Aufruf: maint_test.py"""
import sys;sys.argv=['maint_test.py','e1000-maint'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
maint=lambda on:req('POST',f'/api/maint?on={on}')
start=lambda i:req('POST',f'/api/vm?op=start&i={i}')
# eine kleine VM aus dem mitgelieferten Linux anlegen
r=req('POST','/api/new?name=probe&guest=0&mem=256&disk=0');i=json.loads(r[1]).get('i')
ck('Test-VM angelegt',r[0]==200 and i is not None)
req('POST',f'/api/vm?op=auto&i={i}&to=1')                     # soll beim Hochfahren mitstarten
ck('Wartungsmodus lässt sich einschalten',maint(1)[0]==200 and st()['maint']==1)
ck('im Wartungsmodus wird das Starten abgelehnt',start(i)[0]==409)
time.sleep(1.5)
ck('die VM bleibt dabei ausgeschaltet',vm('probe')['state']==0)
ck('Wartungsmodus lässt sich beenden',maint(0)[0]==200 and st()['maint']==0)
ck('danach startet die VM wieder',start(i)[0]==200 and until(lambda:vm('probe')['state']==1,20))
# ein Konto nur zum Ansehen darf den Wartungsmodus nicht umstellen
req('POST','/api/usernew?name=schauer&role=0&only=0',b'schauer-123')
ck('Anmeldung als Konto nur zum Ansehen',login(b'schauer\nschauer-123'))
ck('ein Konto nur zum Ansehen darf den Wartungsmodus nicht ändern',maint(1)[0]==403)
login()
# Wartungsmodus einschalten, dann Neustart: Autostart muss pausiert bleiben
ck('Wartungsmodus vor dem Neustart ein',maint(1)[0]==200)
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
restart()
ck('der Wartungsmodus übersteht den Neustart',st()['maint']==1)
time.sleep(3)
ck('der Autostart bleibt im Wartungsmodus pausiert',vm('probe')['state']==0)
ck('nach dem Beenden holt der Autostart die VM nach',maint(0)[0]==200 and until(lambda:vm('probe')['state']==1,25))
# Wartungsmodus kann die laufende VM gleich anhalten
ck('Wartungsmodus mit Anhalten schaltet ein',req('POST','/api/maint?on=1&hold=1')[0]==200)
ck('die laufende VM wird dabei angehalten',until(lambda:vm('probe')['sus']==1,45))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
