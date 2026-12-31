"""Bezeichnung des Hosts: setzen, Sonderzeichen, Steuerzeichen entfernen, Längengrenze, über den Neustart hinweg.
Aufruf: hostname_test.py"""
import sys;sys.argv=['hostname_test.py','e1000-hostname'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
setn=lambda s:req('POST','/api/hostname',s.encode())
name=lambda:st()['hostname']
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
ck('frischer Host hat keine Bezeichnung',name()=='')
ck('eine Bezeichnung mit Leer- und Sonderzeichen lässt sich setzen',setn('Rechenzentrum Süd-2')[0]==200 and name()=='Rechenzentrum Süd-2')
ck('Steuerzeichen werden entfernt',setn('ab\tc\r\nd')[0]==200 and name()=='abcd')
ck('die Länge ist auf 31 Zeichen begrenzt',setn('H'*50)[0]==200 and name()=='H'*31)
setn('Host am Fenster')
restart()
ck('die Bezeichnung übersteht den Neustart des Hosts',name()=='Host am Fenster')
ck('eine leere Eingabe löscht die Bezeichnung',setn('')[0]==200 and name()=='')
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
