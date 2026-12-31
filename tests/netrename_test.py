"""Netzwerk umbenennen: Name ändern, ungültige und doppelte Namen, VM-Zuordnung bleibt, über den Neustart hinweg.
Aufruf: netrename_test.py"""
import sys;sys.argv=['netrename_test.py','e1000-netrename'];src=open('web_test.py').read();exec(src[src.index('from h import'):src.index("o=lambda *a,i=None")])
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');m=re.search('kvsitzung=(\\w+)',r[2] or '');jar['k']=m[1] if m else '';return bool(m)
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
new_=lambda n,d,m=128:json.loads(req('POST',f'/api/new?name={n}&mem={m}&disk={d}&guest=0',b'')[1])['i']
nets=lambda:{x['name']:x['i'] for x in st()['nets']}
ren=lambda nr,nm:req('POST',f'/api/netname?n={nr}&name={nm}',b'')
def restart():
    global q;q.kill();q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi);menu(q,1);q.wait(r'10\.0\.2\.15',60);until(login,15)
req('POST','/api/netnew?name=alt&up=0',b'');req('POST','/api/netnew?name=zwei&up=0',b'')
N0=nets();nr=N0['alt']
ck('zwei Netzwerke sind angelegt','alt' in N0 and 'zwei' in N0)
# Eine VM in das Netzwerk „alt" hängen.
new_('gast',0);req('POST',f"/api/vm?op=net&i={vm('gast')['i']}&to={nr}",b'')
ck('die VM hängt im Netzwerk',vm('gast')['net']==nr)
# Umbenennen.
ck('umbenennen gelingt',ren(nr,'neu')[0]==200 and 'neu' in nets() and 'alt' not in nets())
ck('die VM behält ihre Zuordnung (gleiche Nummer, neuer Name)',vm('gast')['net']==nr)
ck('ein ungültiger Name wird abgelehnt',ren(nr,'mit%20leer')[0]>=400 and 'neu' in nets())
ck('ein schon vergebener Name wird abgelehnt',ren(nr,'zwei')[0]>=400 and 'neu' in nets())
ck('derselbe Name für dasselbe Netzwerk ist in Ordnung',ren(nr,'neu')[0]==200)
restart()
ck('der neue Name übersteht den Neustart','neu' in nets() and 'alt' not in nets())
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
