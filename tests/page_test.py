"""Weboberfläche im echten Browser: lädt page.html mit Beispielwerten in Chrome ohne Fenster und klickt sich durch alle Knöpfe.
Findet, was die Prüfungen über die Schnittstelle nicht sehen: Fehler im Skript der Seite. Braucht google-chrome oder chromium.
Aufruf: page_test.py [andere page.html]"""
import sys,json,re,os,shutil,subprocess,tempfile,html
H=open(sys.argv[1] if len(sys.argv)>1 else '../src/page.html').read();Z=json.load(open('page_state.json'));T=tempfile.mkdtemp();bad=0
B=next(b for b in map(shutil.which,('google-chrome','chromium','chromium-browser')) if b)
def ck(n,ok):
    global bad;bad+=not ok;print(('OK     ' if ok else 'FEHLER ')+n,flush=True);return ok
STUB='''<script>const zE=[],zC=[];addEventListener("error",e=>zE.push(e.message));addEventListener("unhandledrejection",e=>zE.push(String(e.reason)));
if(window.navigation)navigation.addEventListener("navigate",e=>{if(e.cancelable){zC.push("NAV "+e.destination.url);e.preventDefault()}});
window.fetch=async(u,o)=>{u=String(u);if(o&&o.method)zC.push(u);return u.endsWith("log")?new Response("Zeile"):u.includes("/stats")?new Response(new ArrayBuffer(0)):u.endsWith("/api/nas")?new Response(JSON.stringify({srv:"10.0.0.9",path:"/v/s",uid:0,gid:0,job:0,vm:-1,pct:0,bad:0,msg:"",free:5000,total:9000,more:0,listed:1,files:[{n:"web-1@labor_2026-12-30_020000-auto.kvsicherung",z:734003200},{n:"web-1@labor_2026-12-31_091500.kvsicherung",z:1048576}]})):new Response(u.endsWith("/state")?%s:"{}",{status:200})};
setTimeout(()=>{const q=s=>[...document.querySelectorAll(s)],n=q("#app button").length;let k=0,d=0;const nm=b=>b.dataset.f||b.dataset.a||b.textContent;
for(const b of q("#vms button"))if(b.textContent=="Mehr")b.click();
const L=q("#app button").map(nm);for(const x of L){if(/^(out|iso|restore|c\\d+)$/.test(x))continue;const b=q("#app button").find(b=>nm(b)==x);if(!b||b.disabled||b.textContent=="Mehr")continue;const e0=zE.length;try{b.click();k++}catch(e){zE.push(x+": "+e)}
const D=document.querySelector("#dlg");if(D.open){d++;if(x=="poolServer")zC.push("POOL "+D.textContent);D.close()}}
setTimeout(()=>{const b=q("#app button").find(b=>b.textContent=="Überblick");if(b)b.click()},300);
setTimeout(()=>{const zZ={E:zE,k,d,n,app:!document.querySelector("#app").hidden,vms:document.querySelector("#vms").innerText,al:q("#alarms .alarm").map(a=>a.innerText),nets:document.querySelector("#nets").innerText,C:zC,dk:q("#dlg .ov").length>1?q("#dlg .ov")[1].innerText:"",nk:q("#dlg .ov").length>2?q("#dlg .ov")[2].innerText:""};document.querySelector("#dlg").close();const b=q("#app button").find(b=>b.dataset.f=="na");if(b)b.click();
setTimeout(()=>{zZ.na=document.querySelector("#dlg").innerText;const v=S.vms.find(v=>v.state==1)||S.vms[0];if(v){save(v);zZ.sv=document.querySelector("#dlg").innerText}const r=document.createElement("pre");r.id="erg";r.textContent=JSON.stringify(zZ);document.body.append(r)},900)},900)},900)</script>'''
def lade(name,**k):
    f=f'{T}/{name}.html';s=json.dumps(json.dumps(dict(Z,**k))).replace('</','<\\/');open(f,'w').write(H.replace('<body>','<body>'+STUB%s,1))
    d=subprocess.run([B,'--headless','--no-sandbox','--disable-gpu','--virtual-time-budget=4000','--dump-dom','file://'+f],capture_output=True,text=True,timeout=90).stdout
    m=re.search('<pre id="erg">(.*?)</pre>',d,re.S);r=json.loads(html.unescape(m[1])) if m else {'E':['kein Ergebnis'],'app':False,'k':0,'d':0,'vms':'','al':[],'nets':'','C':[]}
    ck(f'{name}: Seite lädt, Klicks laufen ohne Skriptfehler ({r["k"]} Knöpfe, {r["d"]} Dialoge)',r['app'] and r['k']>3 and not r['E']);[print('      ',e) for e in r['E'][:6]];return r
r=lade('verwaltung')
ck('Alarme erscheinen als Band',len(r['al'])==2 and 'fast voll' in r['al'][0])
ck('Pool-Zeile nennt Reservierung und Grenze',re.search('512 MB reserviert, 1 GB von höchstens 2 GB vergeben, 240 MB belegt',r['vms']) is not None)
ck('ein Pool ohne VMs bleibt sichtbar','Leer' in r['vms'])
ck('der Pool-Dialog öffnet sich',any(c.startswith('POOL ') and 'Höchstens vergeben' in c for c in r['C']))
ck('der Überblick zeigt die Gesundheit der Datenträger',all(x in r.get('dk','') for x in('41 °C','3 %','Ausfall droht','12 Lesefehler','45 Sektoren ersetzt','keine Auskunft','in Ordnung')))
ck('und die Netzwerkkarten',all(x in r.get('nk','') for x in('trägt das Netzwerk','springt bei einem Ausfall ein','keine Verbindung')))
ck('der Spiegel zeigt seinen Fortschritt',all(x in r.get('dk','') for x in('Datenspeicher','wird gefüllt, 43 %','Spiegel entfernen')) and 'Als Spiegel nutzen' not in r['dk'])
ck('Sicherungen auf dem Netzlaufwerk stehen in der Liste',all(x in r.get('na','') for x in('web-1','30.12.2026, 02:00 Uhr','700 MB','nach Zeitplan','31.12.2026, 09:15 Uhr','Wiederherstellen')) and r['na'].index('31.12.2026')<r['na'].index('30.12.2026'))
ck('eine laufende VM lässt sich sichern, mit Zeitplan',all(x in r.get('sv','') for x in('läuft dabei weiter','täglich um 02:00 Uhr','die letzten 7')) and 'Netzlaufwerk' in r['sv'])
r=lade('wartung',maint=1,mir=dict(st=0,pct=0,lost=1),disks=[dict(d,mir=d['mir']%3) for d in Z['disks']]);ck('ohne Spiegel lässt sich einer einrichten',r['dk'].count('Als Spiegel nutzen')==2 and 'Ohne Spiegel weiterarbeiten' in r['dk']);ck('Wartungsmodus bietet das Anhalten der laufenden VMs an','Laufende VMs anhalten' in r['nets'])
r=lade('leer',vms=[],pools=[],alarms=[],isos=[],nets=[]);ck('ohne VMs steht der Hinweis zum Anlegen','Noch keine VM' in r['vms'])
r=lade('betrachter',me=dict(name='gast',role=0,only=1));ck('wer nur ansieht, bekommt keine Knöpfe zum Spiegel','Spiegel entfernen' not in r.get('dk',''))
# ---- Dateien von VMware: Der Browser liest die Angaben und baut aus einzelnen Dateien ein tar-Archiv
import base64,io,tarfile,http.server,threading
class E(http.server.BaseHTTPRequestHandler):                     # das Ergebnis schickt die Seite hierher, denn Dateien liest der Browser in echter Zeit
    def do_POST(s):erg.append(s.rfile.read(int(s.headers['Content-Length'])).decode());s.send_response(200);s.end_headers()
    def log_message(*a):pass
erg=[];W=http.server.ThreadingHTTPServer(('127.0.0.1',0),E);threading.Thread(target=W.serve_forever,daemon=True).start()
g={};x=open('ova_test.py').read();exec('import random,struct,zlib,hashlib,tarfile,io\n'+x[x.index("def vmw("):x.index("R=random.Random(5)")],g)
plat=g['vmw'](b'Inhalt '*20000+bytes(1<<20));o=g['ovf']([('p.vmdk',2<<20,'')],mem=4,un='GigaBytes',efi=True);js=lambda n,b:f'new File([Uint8Array.from(atob("{base64.b64encode(b).decode()}"),c=>c.charCodeAt())],"{n}")'
def browser(name,l,feld=''):
    f=f'{T}/f.html';st=json.dumps(json.dumps(Z)).replace('</','<\\/');p='<script>const zF=window.fetch.bind(window);</script><script>'+STUB.split('<script>',1)[1].split('setTimeout(()=>{const q=',1)[0]%st
    p+='window.XMLHttpRequest=function(){const x=this;x.upload={};x.open=(m,u)=>x.u=u;x.setRequestHeader=()=>{};x.send=async b=>{zU=[x.u,b.name,b.size,await new Promise(r=>{const f=new FileReader;f.onload=()=>r(f.result.split(",")[1]);f.readAsDataURL(b)})]}};let zU=null;'
    p+='setTimeout(async()=>{const d=new DataTransfer;for(const f of['+','.join(js(*z) for z in l)+'])d.items.add(f);const i=document.querySelector("#bfile");i.files=d.files;i.dispatchEvent(new Event("change"));const wa=async f=>{for(let k=0;k<60&&!f();k++)await new Promise(r=>setTimeout(r,100))};const D=document.querySelector("#dlg");await wa(()=>D.open);const t=D.open?D.innerText:"",nm=D.open?D.querySelector("input").value:"";'+feld+'if(D.open)D.querySelector("form").requestSubmit();await wa(()=>zU);zF("http://127.0.0.1:%d/",{method:"POST",mode:"no-cors",body:JSON.stringify({E:zE,t,nm,U:zU})})},600)</script>'
    p=p.replace('127.0.0.1:%d/','127.0.0.1:%d/'%W.server_port);erg.clear();import time
    open(f,'w').write(H.replace('<body>','<body>'+p,1));x=subprocess.Popen([B,'--headless','--no-sandbox','--disable-gpu','--remote-debugging-port=0','--user-data-dir='+T+'/chrome','file://'+f],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);e=time.time()+40
    while not erg and time.time()<e:time.sleep(.1)
    x.kill();x.wait();r=json.loads(erg[0]) if erg else {'E':['kein Ergebnis'],'t':'','nm':'','U':None}
    if r['E']:print('      ',r['E'][:4])
    return r
def inhalt(r):
    if not r['U']:return None
    t=tarfile.open(fileobj=io.BytesIO(base64.b64decode(r['U'][3])));return {n:t.extractfile(n).read() for n in t.getnames()}
r=browser('ovf',[('p.vmdk',plat),('Meine VM ä.ovf',o),('m.mf',b'x')]);i=inhalt(r);ck('OVF und VMDK zusammen: Archiv mit der Beschreibung vorn',not r['E'] and i is not None and list(i)==['Meine VM ä.ovf','m.mf','p.vmdk'] and i['p.vmdk']==plat and i['Meine VM ä.ovf']==o);ck('der Dialog nennt RAM, Prozessoren und Festplatte','4 GB RAM' in r['t'] and '2 Prozessoren' in r['t'] and 'einer Festplatte' in r['t'] and r['nm']=='n')
a=g['ar']([('x.ovf',o),('p.vmdk',plat)]);r=browser('ova',[('x.ova',a)]);ck('OVA geht unverändert zum Host',not r['E'] and r['U'] and base64.b64decode(r['U'][3])==a and 'import?name=n&dev=0' in r['U'][0] and '4 GB RAM' in r['t'])
r=browser('vmdk',[('Server 1-disk1.vmdk',plat)]);i=inhalt(r);ck('einzelne VMDK: Beschreibung entsteht aus den Angaben',not r['E'] and i is not None and list(i)==['vm.ovf','Server 1-disk1.vmdk'] and b'<VirtualQuantity>2048<' in i['vm.ovf'] and f'capacity="{(len(b"Inhalt "*20000)+(1<<20)+511)//512*512}"'.encode()[:12] in i['vm.ovf'] and r['nm']=='Server-1');open('/tmp/einzeln.tar','wb').write(base64.b64decode(r['U'][3]) if r['U'] else b'')
r=browser('nur ovf',[('x.ovf',o)]);ck('OVF ohne Festplatte: Hinweis statt Übertragung',not r['E'] and not r['U'] and not r['t'])
shutil.rmtree(T,ignore_errors=True);print('Fehler:',bad);sys.exit(bad>0)
