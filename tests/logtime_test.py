"""Zeitstempel im Protokoll: jede Protokollzeile beginnt mit Datum und Uhrzeit.
Aufruf: logtime_test.py"""
import sys;sys.argv=['logtime_test.py','e1000-logtime'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
prot=lambda:req('GET','/api/log')[1].decode()
# Die Anmeldung schreibt eine Zeile ins Protokoll – sie trägt jetzt einen Zeitstempel.
L=prot()
ck('das Protokoll ist über die Weboberfläche erreichbar',len(L)>0)
stamp=r'\[(\d\d)\.(\d\d)\.(\d{4}) (\d\d):(\d\d):(\d\d)\] '
anm=re.search(stamp+r'.*Anmeldung',L)
ck('die Anmelde-Zeile trägt einen Zeitstempel',anm is not None)
if anm:
    tag,mon,jahr,std,mi,sek=map(int,anm.groups())
    ck('der Zeitstempel ist ein plausibles Datum',2026<=jahr<=2100 and 1<=mon<=12 and 1<=tag<=31)
    ck('der Zeitstempel ist eine plausible Uhrzeit',std<24 and mi<60 and sek<60)
# Auch ein VM-Ereignis bekommt seinen Zeitstempel.
new_('merker',0);req('POST',f"/api/vm?op=start&i={vm('merker')['i']}",b'')
ck('ein VM-Start erscheint im Protokoll mit Zeitstempel',until(lambda:re.search(stamp+r'VM \d+ .*gestartet',prot()) is not None,20))
# Jede Zeile des Protokolls beginnt mit einem Zeitstempel.
zeilen=[z for z in prot().split('\n') if z.strip()]
ck('jede Protokollzeile beginnt mit einem Zeitstempel',len(zeilen)>0 and all(re.match(stamp,z) for z in zeilen))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
