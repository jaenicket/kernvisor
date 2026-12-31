"""Freie Notiz je VM: speichern, Sonderzeichen, Steuerzeichen entfernen, Längengrenze, über den Neustart hinweg.
Aufruf: note_test.py"""
import sys;sys.argv=['note_test.py','e1000-note'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
setnote=lambda i,s:req('POST',f'/api/vm?op=note&i={i}',s.encode())
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
i=new_('db',0)
ck('neue VM hat keine Notiz',vm('db')['note']=='')
note='Datenbank – Produktion (ä ö ü ß) "wichtig" & Co.'
setnote(i,note);ck('Notiz mit Sonderzeichen bleibt erhalten',vm('db')['note']==note)
setnote(i,'Zeile1\n\tTab\x07Glocke');ck('Steuerzeichen werden entfernt',vm('db')['note']=='Zeile1TabGlocke')
setnote(i,'x'*200);ck('Notiz wird auf 95 Zeichen begrenzt',len(vm('db')['note'])==95)
setnote(i,note)
restart()
ck('Notiz übersteht den Neustart des Hosts',vm('db')['note']==note)
setnote(i,'');ck('leere Notiz löscht die Notiz',vm('db')['note']=='')
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
