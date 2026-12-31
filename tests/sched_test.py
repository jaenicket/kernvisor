"""Priorität und Obergrenze der Rechenzeit.   Aufruf: sched_test.py [Kerne]"""
import sys;K=int((sys.argv+['1'])[1]);sys.argv=['sched_test.py',f'e1000-sched{K}'];src=open('web_test.py').read();src=src[src.index('from h import'):src.index("o=lambda *a,i=None")]
exec(src.replace("q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi)","q=Q(v+'-r',*D,*N,mem='3072',uefi=uefi,smp=K)"))
def login():
    global jar;jar={};r=req('POST','/api/login',b'geheim-123');jar['k']=re.search('kvsitzung=(\\w+)',r[2])[1]
q.send('w');q.wait('Netzwerk',5);q.send('p');time.sleep(.3);q.send('geheim-123\r');time.sleep(.3);q.send('geheim-123\r');time.sleep(1.5);q.send('\x1b');login()
do=lambda i,o:req('POST',f'/api/vm?op={o}&i={i}',b'')[0]
# K Kerne: bei K>1 führt Kern 1 nur VMs aus, wenn die anderen nicht reichen. Deshalb laufen doppelt so viele VMs wie Kerne.
I=[json.loads(req('POST',f'/api/new?name=v{n}&mem=128&disk=0&guest=0',b'')[1])['i'] for n in range(max(3,2*K))]
for i in I:do(i,'start')
ck('VMs gestartet',all(see(i,r'Start Nr|Netzwerk: ',90) for i in I));time.sleep(2)
for i in I:typ(i,'while :; do :; done\r')
def last(s=22):                                    # Rechenzeit je VM in Prozent, Mittel der letzten vollen Werte
    time.sleep(s);r=[]
    for i in I:b=req('GET',f'/api/stats?i={i}&r=0')[1];n=struct.unpack_from('<4I',b)[1];w=[struct.unpack_from('<I',b,16+24*k)[0]/10 for k in range(n-3,n)];r.append(sum(w)/3)
    print('       '+' '.join(f'{x:.0f}' for x in r)+' %');return r
r=last();ck('ohne Vorgabe rechnen alle gleich viel',max(r)<min(r)*1.25)
do(I[0],'prio&to=2');do(I[1],'prio&to=1');r=last();m=sum(r[2:])/len(r[2:]);ck('hoch, normal und niedrig verhalten sich wie 4 zu 2 zu 1',(1.7<r[0]/m<2.35 or r[0]>93) and .4<r[1]/m<.62)
for i in I[:2]:do(i,'prio&to=0')
do(I[2],'cap&to=10');r=last();ck('Obergrenze 10 %',8<r[2]<12.5 and max(r[:2])<min(r[:2])*1.25)
for i in I[:2]+I[3:]:typ(i,'\x03')
r=last();ck('Obergrenze gilt auch bei freiem Host',8<r[2]<12.5);do(I[2],'cap&to=50');r=last();ck('Obergrenze 50 %',46<r[2]<55)
do(I[2],'prio&to=1');do(I[2],'cap&to=100');r=last();ck('niedrige Priorität bremst einen freien Host nicht',r[2]>90)
x=[do(I[0],o) for o in('cap&to=4','cap&to=101','cap&to=0','prio&to=3','prio')];ck('ungültige Werte',x==[409]*5)
t=time.time();typ(I[0],'clear; echo A$((40+2))B\r');see(I[0],'A42B',20);d=time.time()-t;ck(f'andere VM antwortet unter Last zügig ({d:.1f} s)',d<3)
do(I[2],'clone&name=kopie');do(I[1],'cap&to=20');do(I[1],'prio&to=2');do(I[1],'stop');do(I[1],'clone&name=kopie');c=vm('kopie');ck('Klon übernimmt die Einstellungen',c and (c['prio'],c['cap'])==(2,20))
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
