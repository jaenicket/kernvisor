"""Aktive Web-Sitzungen: die Verwaltung sieht alle angemeldeten Sitzungen und kann fremde beenden.
Die eigene Sitzung lässt sich so nicht beenden, und nur die Verwaltung darf es überhaupt.
Aufruf: session_test.py"""
import sys;sys.argv=['session_test.py','e1000-session'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
use=lambda k:jar.__setitem__('k',k)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b')
login();adminK=jar['k']
req('POST','/api/usernew?name=opi&role=1&only=0',b'opi-12345')
ck('zweites Konto zum Bedienen angelegt',any(u['name']=='opi' for u in st()['users']))
login(b'opi\nopi-12345');operK=jar['k']
ck('Anmeldung des zweiten Kontos',bool(operK))
use(adminK);ss=st().get('sessions',[])
ck('die Sitzungsliste zeigt beide Anmeldungen',len(ss)>=2 and any(x['name']=='admin' and x['me'] for x in ss) and any(x['name']=='opi' for x in ss))
ck('jede Sitzung trägt Rolle, Adresse und Alter',all(('ip' in x and 'age' in x and 'role' in x) for x in ss) and any(x['ip'] for x in ss))
opn=next(x['n'] for x in ss if x['name']=='opi')
ck('eine fremde Sitzung lässt sich beenden',req('POST',f'/api/session?op=end&n={opn}')[0]==200)
use(operK)
ck('die beendete Sitzung ist abgemeldet',req('GET','/api/state')[0]==401)
use(adminK)
ss=st()['sessions']
ck('die beendete Sitzung ist aus der Liste verschwunden',not any(x['name']=='opi' for x in ss))
mn=next(x['n'] for x in ss if x['me'])
ck('die eigene Sitzung lässt sich so nicht beenden',req('POST',f'/api/session?op=end&n={mn}')[0]==409 and req('GET','/api/state')[0]==200)
ck('eine unbekannte Sitzungsnummer wird abgelehnt',req('POST','/api/session?op=end&n=99')[0]==409)
# ein Konto zum Bedienen darf keine Sitzungen beenden
login(b'opi\nopi-12345')
ck('ein Konto zum Bedienen darf keine Sitzung beenden',req('POST','/api/session?op=end&n=0')[0]==403)
ck('ihm wird die Sitzungsliste nicht gezeigt','sessions' not in st())
use(adminK)
ck('die Verwaltungssitzung ist weiter gültig',req('GET','/api/state')[0]==200)
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
