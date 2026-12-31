"""Alarme: der Host meldet knappen Datenspeicher und den Wartungsmodus in der Weboberfläche und im Protokoll
und nimmt die Meldung selbsttätig zurück, sobald der Grund wegfällt. Auch über einen Neustart hinweg.
Aufruf: alarm_test.py"""
import sys;sys.argv=['alarm_test.py','e1000-alarm'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login(body=b'geheim-123'):
    global jar;jar={};r=req('POST','/api/login',body);m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()

def alarms():return st().get('alarms',[])
def by(word):return next((a for a in alarms() if word in a['text']),None)          # den Alarm zu einem Stichwort holen
def getlog():return req('GET','/api/log')[1].decode('utf-8','replace')

# --- Die Weboberfläche liefert eine Alarmliste, zu Beginn ohne Wartungs-Alarm ---
ck('die Weboberfläche liefert eine Alarmliste',isinstance(st().get('alarms'),list))
ck('ohne Grund kein Wartungs-Alarm',by('Wartungsmodus') is None)

# --- Wartungsmodus: Alarm kommt und geht ---
req('POST','/api/maint?on=1')
ck('der Wartungsmodus löst einen Alarm aus',until(lambda:by('Wartungsmodus') is not None,8))
a=by('Wartungsmodus')
ck('der Wartungs-Alarm ist ein Hinweis (Stufe 1) für den ganzen Host',bool(a) and a['sev']==1 and a['vm']==-1)
ck('der Wartungsmodus steht auch im Zustand',st()['maint']==1)
req('POST','/api/maint?on=0')
ck('das Beenden des Wartungsmodus nimmt den Alarm zurück',until(lambda:by('Wartungsmodus') is None,8))

# --- Datenspeicher wird knapp: Warnung, dann kritisch, dann Entwarnung ---
s=st();tot,fr=s['dstotal'],s['dsfree']
warn=max(16,fr-tot*10//100)                                                        # danach etwa 10 % frei -> Warnung (<15 %)
i1=json.loads(req('POST',f'/api/new?name=fueller&guest=0&mem=64&disk={warn}')[1])['i']
ck('ein fast voller Datenspeicher warnt',until(lambda:(lambda x:bool(x) and x['sev']==2)(by('Datenspeicher')),10))
more=max(16,st()['dsfree']-tot*4//100)                                             # auf etwa 4 % frei -> kritisch (<5 %)
i2=json.loads(req('POST',f'/api/new?name=fueller2&guest=0&mem=64&disk={more}')[1])['i']
ck('ein sehr voller Datenspeicher meldet kritisch',until(lambda:(lambda x:bool(x) and x['sev']==3)(by('Datenspeicher')),10))
d=by('Datenspeicher');ck('der Datenspeicher-Alarm betrifft den ganzen Host',bool(d) and d['vm']==-1)
req('POST',f'/api/vm?op=delete&i={i1}');req('POST',f'/api/vm?op=delete&i={i2}')
ck('wieder freier Datenspeicher nimmt den Alarm zurück',until(lambda:by('Datenspeicher') is None,12))

# --- Protokoll: Auslösen und Entwarnung stehen im Protokoll ---
L=getlog()
ck('das Auslösen eines Alarms steht im Protokoll','Alarm:' in L)
ck('die Entwarnung steht im Protokoll','Entwarnung:' in L)

# --- über den Neustart hinweg: ein eingeschalteter Wartungsmodus meldet sich wieder ---
req('POST','/api/maint?on=1');until(lambda:by('Wartungsmodus') is not None,8)
q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
ck('nach dem Neustart meldet der Wartungsmodus erneut',until(lambda:by('Wartungsmodus') is not None,12))
req('POST','/api/maint?on=0')

q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
