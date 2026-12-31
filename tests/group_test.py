"""VM-Gruppen (Ordner): jeder VM lässt sich eine Gruppe geben, um sie im Überblick zu bündeln.
Geprüft werden Setzen, Sonderzeichen, Längengrenze, Leeren, Rechte und Bestand über den Neustart.
Aufruf: group_test.py"""
import sys;sys.argv=['group_test.py','e1000-group'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
grp=lambda i,s:req('POST',f'/api/vm?op=group&i={i}',s.encode())
g=lambda name:vm(name)['group']
i1=json.loads(req('POST','/api/new?name=srv1&guest=0&mem=128&disk=0')[1])['i']
i2=json.loads(req('POST','/api/new?name=srv2&guest=0&mem=128&disk=0')[1])['i']
ck('zwei Test-VMs angelegt',vm('srv1') and vm('srv2'))
ck('frische VM hat keine Gruppe',g('srv1')=='')
ck('eine Gruppe mit Leer- und Sonderzeichen lässt sich setzen',grp(i1,'Test Süd')[0]==200 and g('srv1')=='Test Süd')
ck('Steuerzeichen werden entfernt',grp(i1,'ab\tc\r\nd')[0]==200 and g('srv1')=='abcd')
ck('die Länge ist auf 23 Zeichen begrenzt',grp(i1,'G'*40)[0]==200 and g('srv1')=='G'*23)
ck('eine leere Eingabe löscht die Gruppe',grp(i1,'')[0]==200 and g('srv1')=='')
# zwei VMs in derselben Gruppe
grp(i1,'Server');grp(i2,'Server')
ck('beide VMs stehen in derselben Gruppe',g('srv1')=='Server' and g('srv2')=='Server')
# ein Konto nur zum Ansehen darf keine Gruppe setzen
req('POST','/api/usernew?name=schauer&role=0&only=0',b'schauer-123')
ck('Anmeldung als Konto nur zum Ansehen',login(b'schauer\nschauer-123'))
ck('ein Konto nur zum Ansehen darf keine Gruppe setzen',grp(i1,'Fremd')[0]==403 and g('srv1')=='Server')
login()
# über den Neustart hinweg
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
restart()
ck('die Gruppe übersteht den Neustart',g('srv1')=='Server' and g('srv2')=='Server')
# Löschen einer VM gibt die Gruppe des Platzes wieder frei
req('POST',f'/api/vm?op=delete&i={i1}')
i3=json.loads(req('POST','/api/new?name=neu&guest=0&mem=128&disk=0')[1])['i']
ck('eine neue VM auf einem alten Platz startet ohne Gruppe',g('neu')=='')
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
