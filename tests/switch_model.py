"""Rechnet den Switch aus net.c mit vielen zufälligen Paketen gegen eine einfache Beschreibung der Regeln durch.
Aufruf: switch_model.py   (braucht nur gcc)"""
import re,subprocess,ctypes,random,struct,sys
s=open('../src/net.c').read();n=open('../src/net.h').read();n=n[n.index('static inline u16 g16('):n.index('extern u8 out')];j=s.index('// ---- Switch');k=s.index('static void sw_in(');e=s.index('void vm_send(')
u=re.search(r'static void to_up\(.*?\n(?=static void sw_in)',s[j:e],re.S)[0]
C='''#include <stdint.h>
#include <string.h>
#include <stdbool.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define MAXVM 16
#define MAXNET 8
#define HOSTNET (MAXNET+1)
static u16 hvlan;void sethost(int v){hvlan=v;}
#define VM_RUN 1
struct vm{int state;u32 ip4;char host[33];struct{bool on;u8 eff[6];}n[2];};struct vm V[MAXVM],*vms[MAXVM];
struct vnet{u8 used,up;u16 vlan;};struct{struct{u8 mac[6],net;}vm[MAXVM],nic2[MAXVM];struct vnet vnet[MAXNET];}store;struct{u8 secpol[MAXVM],netdhcp[MAXNET];}storex;u8 host_mac[6]={2,9,9,9,9,9};bool up=true;
int ln[64],who[64],cnt;u8 out[64][1700];static void rec(int w,const u8*f,u32 n){who[cnt]=w;ln[cnt]=n;memcpy(out[cnt++],f,n);}
struct nic{void(*tx)(struct nic*,const u8*,u32);};static void tx(struct nic*x,const u8*f,u32 n){(void)x;rec(-1,f,n);}struct nic N={tx},*uplink=&N;
enum{SW_UP=-1,SW_HOST=-2};u32 sum(const u8*p,u32 n,u32 s){(void)p;(void)n;return s;}u16 fold(u32 s){return s;}static void to_host(const u8*f,u32 n){rec(-2,f,n);}static bool vnet_rx(struct vm*v,int k,const u8*f,u32 n){rec(v-V+k*MAXVM,f,n);return true;}
'''+s[s.index('const u8*port_mac(int p)'):s.index('int port_net(int p)')]+s[s.index('int port_net(int p)'):].split('\n')[0]+'''
'''+n+u+s[k:e]+'''void init(void){for(int i=0;i<MAXVM;i++){vms[i]=&V[i];}}
void setvm(int i,const u8*m,int net,int run){int j=i%MAXVM;if(i<MAXVM){memcpy(store.vm[j].mac,m,6);store.vm[j].net=net;V[j].state=run;V[j].n[0].on=true;}else{memcpy(store.nic2[j].mac,m,6);store.nic2[j].net=net;V[j].n[1].on=run;}}void setnet(int i,int used,int upl,int vlan){store.vnet[i].used=used;store.vnet[i].up=upl;store.vnet[i].vlan=vlan;}
void setsec(int i,int v){storex.secpol[i]=v;}
void go(int src,const u8*f,u32 n){cnt=0;sw_in(src,f,n);}'''
open('/tmp/sw.c','w').write(C);subprocess.run(['gcc','-O1','-w','-fsanitize=undefined','-fno-sanitize=alignment','-shared','-fPIC','-o','/tmp/sw.so','/tmp/sw.c'],check=True)
L=ctypes.CDLL('/tmp/sw.so');L.init();R=random.Random(7);H=b'\2\11\11\11\11\11';bad=0;seen=set();N=200000
mac=[bytes([2,0x4b,0x56,0,0,i]) for i in range(32)];alien=b'\0\1\2\3\4\5';eff=[b'\0'*6]*32;sec=[0]*16
def pad(f):return f+bytes(max(0,60-len(f)))
for t in range(N):
    if t%50==0:
        nets=[(R.random()<.7,R.random()<.6,v) for v in R.sample([1,2,10,20,99,4094,300,7],8)];vm=[(R.choice([0]+[i+1 for i in range(8) if nets[i][0]]),R.random()<.8) for _ in range(32)]
        sec=[R.choice([0,0,0,1,2,3]) for _ in range(16)];[L.setsec(i,x) for i,x in enumerate(sec)]             # 1: fremde Absender erlaubt, 2: Lauschmodus
        hv=R.choice([0,0,10,20,55,7]);L.sethost(hv);bv=lambda t:0 if not t else next((i+1 for i,n in enumerate(nets) if n[0] and n[1] and n[2]==t),9 if t==hv else None)
        for i,n in enumerate(nets):L.setnet(i,*map(int,n))
        for i,(n,r) in enumerate(vm):L.setvm(i,mac[i],n,int(r))
        vm=[(n,r and vm[i%16][1]) for i,(n,r) in enumerate(vm)]                    # Anschluss 16 bis 31: zweite Netzwerkkarte, nur aktiv, wenn die VM läuft
    src=R.choice([-1,-1,-1,-2]+[R.randrange(32)]*4);sm=mac[src] if src>=0 else H if src==-2 else alien
    if src>=0 and R.random()<.1:sm=R.choice(mac+[H,alien])
    dm=R.choice([R.choice(mac)]*4+[b'\xff'*6,b'\1\0\x5e\0\0\1',H,alien]);tag=None;ty=b'\x08\0'
    if src!=-2 and R.random()<.55:tag=R.choice([0,1,2,10,20,99,4094,300,7,55]);ty=R.choice([b'\x81\0']*6+[b'\x88\xa8',b'\x91\0'])+struct.pack('>H',tag|R.randrange(8)<<13)+b'\x08\0'
    f=dm+sm+ty+R.randbytes(R.choice([0,1,28,46,100,1496,1500,1504,1505]));L.go(src,f,len(f))
    got=sorted((ctypes.c_int.in_dll(L,'cnt').value and [( (ctypes.c_int*64).in_dll(L,'who')[k],bytes((ctypes.c_ubyte*1700*64).in_dll(L,'out')[k][:(ctypes.c_int*64).in_dll(L,'ln')[k]])) for k in range(ctypes.c_int.in_dll(L,'cnt').value)]) or [])
    want=[];g=f;net=bv(hv) if src==-2 else 0;ok=14<=len(f)<=1518
    if src>=0:net=vm[src][0];ok&=(sm==mac[src] or sec[src%16]&1) and tag is None
    elif src==-1 and tag is not None and ty[:2]==b'\x81\0':
        net=bv(tag);ok&=net is not None
        ok&=len(f)>=18;g=f[:12]+f[16:]
    if ok:
        if src>=0 and sec[src%16]&1:eff[src]=sm
        mc=dm[0]&1;alle=[i for i in range(32) if i!=src and vm[i][0]==net and vm[i][1]];to=[i for i in alle if mc or dm==mac[i] or sec[i%16]&1 and dm==eff[i]];want=[(i,g) for i in alle if i in to or sec[i%16]&2]
        if mc or not to:
            hst=net==bv(hv) and src!=-2 and (mc or dm==H)
            if hst:want.append((-2,g))
            if src!=-1 and (mc or not hst):
                if not net:want.append((-1,pad(g)))
                elif (net==9 or nets[net-1][1]) and len(g)<=1514:want.append((-1,pad(g[:12]+b'\x81\0'+struct.pack('>H',hv if net==9 else nets[net-1][2])+g[12:])))
    if got!=sorted(want):
        bad+=1
        if bad<4:print('ABWEICHUNG',src,net,tag,len(f),[(a,len(b)) for a,b in got],[(a,len(b)) for a,b in want])
    seen|={(a<0 and a,net!=0) for a,_ in want}
print(f'{N} Pakete, Abweichungen: {bad}, Wege: {len(seen)}');sys.exit(bad>0)
