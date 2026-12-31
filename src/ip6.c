// IPv6 des Hosts: Adressen (RFC 4862), Nachbarn (RFC 4861), Gruppen (MLD, RFC 3810), DHCPv6 (RFC 8415) und der Weg zu TCP
#include "net.h"
enum{A_FREE,A_TEST,A_OK,A_DUP};                    // A_TEST: wird noch geprüft, ob jemand anderes die Adresse hat
#define NR6 4                                      // 0: Adresse im lokalen Netz (fe80), dann vom Router angekündigte Bereiche
enum{FIX=NR6,DH,NA6};                              // von Hand eingetragene Adresse und die Adresse von DHCPv6
static struct{u8 a[16],st;u64 t,end,pref;}ad[NA6];static int on6;static u32 mtu=1500;static int nrs;static u64 trs;
static const u8 ALL[16]={0xFF,2,0,0,0,0,0,0,0,0,0,0,0,0,0,1},RTR[16]={0xFF,2,0,0,0,0,0,0,0,0,0,0,0,0,0,2},MLD[16]={0xFF,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0x16},NUL[16];
static void snof(const u8*a,u8*g){memset(g,0,16);g[0]=0xFF;g[1]=2;g[11]=1;g[12]=0xFF;memcpy(g+13,a+13,3);}       // Gruppe, in der andere nach der MAC zu dieser Adresse fragen
static int gof(const u8*g){for(int i=0;i<NA6;i++){u8 x[16];snof(ad[i].a,x);if(ad[i].st&&ad[i].st!=A_DUP&&!memcmp(g,x,16))return i;}return -1;}   // erster Eintrag mit dieser Gruppe
#define P6 (out+54)
u32 ip6_mss(void){return mtu-60;}
static u32 psum(const u8*src,const u8*dst,u8 nh,u32 n){return sum(dst,16,sum(src,16,0))+__builtin_bswap16(n)+__builtin_bswap16(nh);}
// Nutzdaten liegen schon in P6. ck: Stelle der Prüfsumme darin, hb: Länge eines Zusatzkopfs davor
static void send(const u8*mac,const u8*src,const u8*dst,u8 nh,u8 hop,u32 n,u32 ck,u32 hb){
  u8*f=out,*h=f+14,m[6]={0x33,0x33,dst[12],dst[13],dst[14],dst[15]};memcpy(f,mac?mac:m,6);memcpy(f+6,host_mac,6);p16(f+12,0x86DD);
  memset(h,0,8);h[0]=0x60;p16(h+4,n);h[6]=hb?0:nh;h[7]=hop;memmove(h+8,src,16);memmove(h+24,dst,16);
  *(u16*)(P6+hb+ck)=0;u16 s=fold(sum(P6+hb,n-hb,psum(h+8,h+24,nh,n-hb)));*(u16*)(P6+hb+ck)=s||nh!=17?s:0xFFFF;host_tx(f,54+n);}
void ip6_tcp(const u8*mac,const u8*src,const u8*dst,u32 n){send(mac,src,dst,6,64,n,16,0);}
static void icmp(const u8*mac,const u8*src,const u8*dst,u32 n){send(mac,src,dst,58,255,n,2,0);}
static void ask(const u8*a){u8*p=P6,sn[16];snof(a,sn);memset(p,0,24);p[0]=135;memcpy(p+8,a,16);icmp(0,NUL,sn,24);}                    // „Hat jemand diese Adresse?“
static void tell(const u8*mac,const u8*a,const u8*dst,u8 fl){u8 t[16];memcpy(t,a,16);u8*p=P6;memset(p,0,32);p[0]=136;p[4]=fl;memcpy(p+8,t,16);p[24]=2;p[25]=1;memcpy(p+26,host_mac,6);icmp(mac,t,dst,32);}
// ---- Wege nach außen: Router aus Ankündigungen oder von Hand, direkt erreichbare Bereiche und DNS-Server
#define NRT 3
#define NOL 4
#define NDS 4
static struct{u8 a[16];int pri;u64 end,deaf;}rt[NRT];                       // deaf: antwortet nicht, bis dahin zuerst die anderen versuchen
static struct{u8 a[16],len;u64 end;}ol[NOL];static struct{u8 a[16];u64 end;bool dh;}ds[NDS];
bool ip6_local(const u8*a){return a[0]==0xFE&&(a[1]&0xC0)==0x80;}
static u32 common(const u8*a,const u8*b){u32 n=0;while(n<128&&!((a[n/8]^b[n/8])>>(7-n%8)&1))n++;return n;}
bool ip6_mine(const u8*a){for(int i=0;i<NA6;i++)if(ad[i].st==A_OK&&!memcmp(ad[i].a,a,16))return true;return false;}
const u8*ip6_src(const u8*to){                     // eigene Adresse für dieses Ziel, vereinfacht nach RFC 6724: nicht auslaufend, gleiche Art, längster gemeinsamer Anfang
  if(!on6)return 0;if(ip6_local(to))return ad[0].st==A_OK?ad[0].a:0;int b=-1,w=0;u64 t=now_us();
  for(int i=1;i<NA6;i++)if(ad[i].st==A_OK){int s=1+common(ad[i].a,to)+(((ad[i].a[0]&0xFE)==0xFC)==((to[0]&0xFE)==0xFC)?200:0)+(ad[i].pref>t?1000:0);if(s>w){w=s;b=i;}}
  return b<0?0:ad[b].a;}
int ip6_hop(const u8*to,u8*hop){u64 t=now_us();memcpy(hop,to,16);if(ip6_local(to))return 1;
  if(on6==H6_FIXED&&common(to,hnet.ip6)>=hnet.plen)return 1;for(int i=0;i<NOL;i++)if(ol[i].end>t&&common(to,ol[i].a)>=ol[i].len)return 1;
  if(on6==H6_FIXED&&memcmp(hnet.gw6,NUL,16)){memcpy(hop,hnet.gw6,16);return 1;}
  int b=-1,w=0;for(int i=0;i<NRT;i++)if(rt[i].end>t){int s=rt[i].pri+(rt[i].deaf>t?0:10);if(s>w){w=s;b=i;}}
  if(b>=0){memcpy(hop,rt[b].a,16);return 1;}const u8*s=ip6_src(to);return s&&common(s,to)>=64;}          // ganz ohne Router liegt nur derselbe Bereich nahe
void ip6_deaf(const u8*hop){for(int i=0;i<NRT;i++)if(!memcmp(rt[i].a,hop,16))rt[i].deaf=now_us()+60000000;}
void ip6_ask(const u8*a){const u8*s=ip6_src(a);u8 g[16],*p=P6;if(!s)return;snof(a,g);memset(p,0,32);p[0]=135;memcpy(p+8,a,16);p[24]=p[25]=1;memcpy(p+26,host_mac,6);icmp(0,s,g,32);}
void ip6_udp(const u8*mac,const u8*to,u32 n){const u8*s=ip6_src(to);if(s)send(mac,s,to,17,64,n,6,0);}
bool ip6_dns(int k,u8*a){u64 t=now_us();for(int i=0;i<NDS;i++)if(ds[i].end>t&&!k--){memcpy(a,ds[i].a,16);return true;}
  if(on6==H6_FIXED&&memcmp(hnet.gw6,NUL,16)&&!k){memcpy(a,hnet.gw6,16);return true;}return false;}       // wie bei IPv4 löst der eingetragene Router auch Namen auf
static void add_dns(const u8*a,u64 end,bool dhcp){u64 t=now_us();int f=-1;if(!ip6_usable(a)&&!ip6_local(a))return;
  for(int i=0;i<NDS;i++){if(ds[i].end>t&&!memcmp(ds[i].a,a,16)){if(ds[i].dh==dhcp)ds[i].end=end;return;}if(ds[i].end<=t&&f<0)f=i;}
  if(f>=0&&end>t){memcpy(ds[f].a,a,16);ds[f].end=end;ds[f].dh=dhcp;}}
static void router(const u8*a,int pri,u32 life,u64 t){int f=-1;
  for(int i=0;i<NRT;i++){if(rt[i].end>t&&!memcmp(rt[i].a,a,16)){rt[i].end=t+life*1000000ul;rt[i].pri=pri;return;}if(rt[i].end<=t&&f<0)f=i;}
  if(f>=0&&life){memcpy(rt[f].a,a,16);rt[f].end=t+life*1000000ul;rt[f].pri=pri;rt[f].deaf=0;}}
static void onlink(const u8*o,u64 end,u64 t){int f=-1;u32 l=o[2];if(l<8||l>128||!(o[3]&0x80)||!ip6_usable(o+16))return;
  for(int i=0;i<NOL;i++){if(ol[i].end>t&&ol[i].len==l&&common(ol[i].a,o+16)>=l){ol[i].end=end;return;}if(ol[i].end<=t&&f<0)f=i;}
  if(f>=0&&end>t){memcpy(ol[f].a,o+16,16);ol[f].len=l;ol[f].end=end;}}
static void group(u8 rec,bool v1){                 // Switches mit MLD-Snooping leiten sonst keine Nachbaranfragen weiter
  u8*p=P6,g[16];const u8*s=ad[0].st==A_OK?ad[0].a:NUL;int k=0;memset(p,0,16+20*NA6);
  for(int i=0;i<NA6;i++){snof(ad[i].a,g);if(gof(g)!=i)continue;
    if(v1){memset(p,0,32);p[0]=58;p[2]=5;p[3]=2;p[6]=1;p[8]=131;memcpy(p+16,g,16);send(0,s,g,58,1,32,2,8);}else{u8*e=p+16+20*k++;e[0]=rec;memcpy(e+4,g,16);}}
  if(k){p[0]=58;p[2]=5;p[3]=2;p[6]=1;p[8]=143;p[15]=k;send(0,s,MLD,58,1,16+20*k,2,8);}}
static u64 until(u64 t,u32 s){return s==~0u?~0ul:t+s*1000000ul;}
static void begin(int i,u64 t){u8 g[16];snof(ad[i].a,g);bool neu=gof(g)<0;ad[i].st=A_TEST;if(neu)group(4,false);ad[i].t=t+1000000;ask(ad[i].a);}
// ---- DHCPv6: eine Adresse von einem Server im Netz
enum{DH_OFF,DH_SOL,DH_REQ,DH_BOUND,DH_REN,DH_REB,DH_DECL};
static struct{u8 st;u32 xid;u64 t0,at,t1,t2;u32 rt,irt,mrt,solmax;int n;u8 sid[130];u32 sl;int pri;u8 a[16];}dh;     // t0: Beginn, at: nächstes Senden, rt: Wartezeit in ms, sid: Kennung des Servers, pri: bestes Angebot
struct lease{const u8*sid;u32 sl,t1,t2,pref,valid,solmax;int pri,status;const u8*a,*ns;u32 nn;};
static void dh_reset(void){memset(&dh,0,sizeof dh);dh.solmax=3600000;}
static u32 wob(u32 ms){return ms-ms/10+rnd64()%(ms/5+1);}                      // etwas Zufall, damit nicht alle Geräte gleichzeitig fragen
static void dh_begin(int st,u64 t,u32 delay){                                 // Fristen nach RFC 8415, Abschnitt 7.6
  dh.st=st;dh.n=0;dh.t0=0;dh.xid=rnd64()&0xFFFFFF;dh.irt=st==DH_REN||st==DH_REB?10000:1000;dh.mrt=st==DH_SOL?dh.solmax:st==DH_REQ?30000:st==DH_DECL?0:600000;
  if(st==DH_SOL){dh.pri=-1;dh.sl=0;}dh.at=t+(delay?rnd64()%delay*1000:0);}
static u8*opt(u8*o,u32 c,const void*d,u32 n){p16(o,c);p16(o+2,n);memcpy(o+4,d,n);return o+4+n;}
static void duid(u8 o[10]){static const u8 k[4]={0,3,0,1};memcpy(o,k,4);memcpy(o+4,host_mac,6);}
static void dh_send(u64 t){
  static const u8 G[16]={0xFF,2,0,0,0,0,0,0,0,0,0,0,0,1,0,2},T[7]={0,1,3,0,5,6,9};u8*p=P6,*o=p+12,d[40];if(!dh.n)dh.t0=t;
  p16(p,546);p16(p+2,547);p32(p+8,dh.xid);p[8]=T[dh.st];duid(d);o=opt(o,1,d,10);u64 e=(t-dh.t0)/10000;p16(d,MIN(e,0xFFFFul));o=opt(o,8,d,2);
  memset(d,0,40);memcpy(d,host_mac+2,4);u32 n=12;if(dh.st!=DH_SOL){p16(d+12,5);p16(d+14,24);memcpy(d+16,dh.a,16);n=40;}o=opt(o,3,d,n);
  if(dh.st==DH_REQ||dh.st==DH_REN||dh.st==DH_DECL)o=opt(o,2,dh.sid,dh.sl);
  if(dh.st!=DH_DECL){p16(d,23);p16(d+2,82);o=opt(o,6,d,4);}
  n=o-p;p16(p+4,n);send(0,ad[0].a,G,17,64,n,6,0);
  dh.rt=!dh.n?dh.st==DH_SOL?dh.irt+rnd64()%(dh.irt/10)+1:wob(dh.irt):wob(MIN(dh.rt*2,0x7FFFFFFFu/2));if(dh.mrt&&dh.rt>dh.mrt)dh.rt=wob(dh.mrt);
  dh.n++;dh.at=t+dh.rt*1000ul;}
static const u8*sub6(const u8*p,u32 n,u32 c,u32*l){for(u32 i=0;i+4<=n;){u32 k=g16(p+i+2);if(g16(p+i)==c){*l=k;return p+i+4;}i+=4+k;}return 0;}
static bool tidy(const u8*p,u32 n){u32 i=0;while(i+4<=n)i+=4+g16(p+i+2);return i==n;}                  // Optionen füllen den Platz genau
static int code(const u8*p,u32 n){u32 l;const u8*s=sub6(p,n,13,&l);return !s?0:l<2?1:g16(s);}
static bool lease(const u8*p,u32 n,struct lease*r){
  u8 id[10];u32 l;const u8*o;memset(r,0,sizeof*r);duid(id);if(!tidy(p,n)||!(o=sub6(p,n,1,&l))||l!=10||memcmp(o,id,10)||!(r->sid=sub6(p,n,2,&r->sl))||r->sl<3||r->sl>130)return false;
  if((o=sub6(p,n,7,&l))&&l==1)r->pri=*o;if((o=sub6(p,n,23,&l))&&l&&!(l%16)){r->ns=o;r->nn=MIN(l/16,2u);}if((o=sub6(p,n,82,&l))&&l==4&&g32(o)>=60&&g32(o)<=86400)r->solmax=g32(o)*1000;
  if((r->status=code(p,n)))return true;
  for(u32 i=0;i+4<=n;i+=4+g16(p+i+2)){const u8*q=p+i+4;l=g16(p+i+2);if(g16(p+i)!=3)continue;if(l<12||!tidy(q+12,l-12))return false;if(memcmp(q,host_mac+2,4))continue;
    r->t1=g32(q+4);r->t2=g32(q+8);if(r->t1&&r->t2&&r->t1>r->t2)return false;if((r->status=code(q+12,l-12)))return true;
    for(u32 j=12;j+4<=l;j+=4+g16(q+j+2)){const u8*a=q+j+4;u32 k=g16(q+j+2);if(g16(q+j)!=5)continue;if(k<24||!tidy(a+24,k-24))return false;
      u32 pr=g32(a+16),v=g32(a+20);if(pr>v||!ip6_usable(a)||code(a+24,k-24))continue;
      if(!r->a||(v&&!r->valid)||(v&&!memcmp(a,dh.a,16))){r->a=a;r->pref=pr;r->valid=v;}}                       // bisherige Adresse bevorzugen
    return true;}
  return true;}
static void dh_in(const u8*p,u32 n,u64 t){
  struct lease r;if(dh.st==DH_OFF||dh.st==DH_BOUND||!dh.n||n<4||(g32(p)&0xFFFFFF)!=dh.xid||p[0]!=(dh.st==DH_SOL?2:7)||!lease(p+4,n-4,&r))return;
  bool same=r.sl==dh.sl&&!memcmp(r.sid,dh.sid,r.sl);
  if(dh.st==DH_SOL){if(r.solmax){dh.solmax=r.solmax;dh.mrt=r.solmax;}if(r.status||!r.a||!r.valid||r.pri<=dh.pri)return;
    dh.pri=r.pri;dh.sl=r.sl;memcpy(dh.sid,r.sid,r.sl);memcpy(dh.a,r.a,16);if(dh.pri==255||dh.n>1)dh_begin(DH_REQ,t,0);return;}
  if(dh.st!=DH_REB&&!same)return;
  if(dh.st==DH_DECL){dh_begin(DH_SOL,t,1000);dh.at+=10000000;return;}
  if(r.status==1||r.status==5||(!r.status&&!r.a))return;                                   // gerade nicht möglich: später erneut fragen
  if(!same){dh.sl=r.sl;memcpy(dh.sid,r.sid,r.sl);}
  if(r.status==3&&dh.st!=DH_REQ){dh_begin(DH_REQ,t,0);return;}                               // der Server kennt die Vergabe nicht mehr
  if(r.status||!r.valid){ad[DH].st=A_FREE;dh_begin(DH_SOL,t,1000);dh.at+=1000000;return;}
  u32 b=r.pref?r.pref:r.valid;if(!r.t1)r.t1=b==~0u?b:b/2;if(!r.t2)r.t2=b==~0u?b:b/5*4;r.t2=MAX(r.t2,r.t1);
  for(int i=0;i<NDS;i++)if(ds[i].dh)ds[i].end=0;for(u32 i=0;i<r.nn;i++)add_dns(r.ns+16*i,until(t,r.valid),true);
  dh.t1=until(t,MAX(r.t1,1u));dh.t2=until(t,MAX(r.t2,1u));dh.st=DH_BOUND;ad[DH].end=until(t,r.valid);ad[DH].pref=until(t,r.pref);
  if(ad[DH].st==A_OK&&!memcmp(ad[DH].a,r.a,16))return;
  if(ad[DH].st==A_TEST&&!memcmp(ad[DH].a,r.a,16))return;
  ad[DH].st=A_FREE;memcpy(dh.a,r.a,16);memcpy(ad[DH].a,r.a,16);begin(DH,t);}
static void dh_tick(u64 t){
  if(dh.st==DH_OFF||ad[0].st!=A_OK)return;
  if(dh.st==DH_BOUND||dh.st==DH_REN||dh.st==DH_REB){
    if(ad[DH].st==A_FREE){dh_begin(DH_SOL,t,1000);return;}                                 // abgelaufen, von vorn
    if(dh.st!=DH_REB&&t>=dh.t2){dh_begin(DH_REB,t,0);}else if(dh.st==DH_BOUND&&t>=dh.t1)dh_begin(DH_REN,t,0);
    if(dh.st==DH_BOUND)return;}
  if(t<dh.at)return;
  if(dh.st==DH_SOL&&dh.n&&dh.pri>=0){dh_begin(DH_REQ,t,0);}
  if(dh.st==DH_REQ&&dh.n>=10){dh_begin(DH_SOL,t,1000);return;}
  if(dh.st==DH_DECL&&dh.n>=4){dh_begin(DH_SOL,t,1000);dh.at+=10000000;return;}
  dh_send(t);}
void ip6_restart(int on){
  memset(ad,0,sizeof ad);memset(rt,0,sizeof rt);memset(ol,0,sizeof ol);memset(ds,0,sizeof ds);dh_reset();on6=on;mtu=1500;nrs=0;trs=0;if(!on)return;
  u8*a=ad[0].a,*m=host_mac;a[0]=0xFE;a[1]=0x80;a[8]=m[0]^2;a[9]=m[1];a[10]=m[2];a[11]=0xFF;a[12]=0xFE;a[13]=m[3];a[14]=m[4];a[15]=m[5];
  ad[0].end=ad[0].pref=~0ul;begin(0,now_us());
  if(on==H6_FIXED){memcpy(ad[FIX].a,hnet.ip6,16);ad[FIX].end=ad[FIX].pref=~0ul;begin(FIX,now_us());}}
static int mine(const u8*a){for(int i=0;i<NA6;i++)if(ad[i].st&&!memcmp(ad[i].a,a,16))return i;return -1;}
void ip6_str(const u8*a,char o[46]){                   // Schreibweise nach RFC 5952: der längste Lauf von Nullen wird zu ::
  int b=-1,bl=1;for(int i=0;i<8;i++){int k=i;while(k<8&&!g16(a+k*2))k++;if(k-i>bl){b=i;bl=k-i;}if(k>i)i=k;}
  int n=0;for(int i=0;i<8;i++){if(i==b){n+=snprintf(o+n,46-n,"::");i+=bl-1;continue;}n+=snprintf(o+n,46-n,"%s%x",i&&i!=b+bl?":":"",g16(a+i*2));}}
static int rank(int i){u64 t=now_us();return ad[i].st!=A_OK?0:!i?1:ad[i].pref<=t?2:i==FIX?6:i==DH?5:(ad[i].a[0]&0xFE)==0xFC?4:3;}   // eigens vergebene zuerst, dann die im Heimnetz (fd..)
bool ip6_get(int k,char o[46]){u32 done=0;for(;;k--){int b=-1;for(int i=0;i<NA6;i++)if(!(done>>i&1)&&rank(i)&&(b<0||rank(i)>rank(b)))b=i;if(b<0)return false;if(!k){ip6_str(ad[b].a,o);return true;}for(int i=0;i<NA6;i++)if(!memcmp(ad[i].a,ad[b].a,16))done|=1u<<i;}}
const char*ip6_note(void){return !on6?0:ad[FIX].st==A_DUP?"Die feste IPv6-Adresse benutzt schon ein anderes Gerät.":on6==H6_DHCP&&ad[DH].st!=A_OK&&ad[0].st==A_OK?"Der Host wartet auf eine Adresse von DHCPv6.":0;}
static void prefix(const u8*o,u64 t){              // angekündigter Bereich: daraus entsteht eine eigene Adresse
  u32 v=g32(o+4),pr=g32(o+8);const u8*p=o+16;if(on6!=H6_AUTO||o[2]!=64||!(o[3]&0x40)||pr>v||p[0]==0xFF||(p[0]==0xFE&&(p[1]&0xC0)==0x80)||!memcmp(p,NUL,8))return;
  int f=-1;for(int i=1;i<NR6;i++){if(ad[i].st&&!memcmp(ad[i].a,p,8)){
      u64 e=until(t,v),two=t+7200000000ul;if(v>7200||e>ad[i].end)ad[i].end=e;else if(ad[i].end>two)ad[i].end=two;ad[i].pref=until(t,pr);return;}   // gefälschte kurze Fristen wirken frühestens nach 2 Stunden
    if(!ad[i].st&&f<0)f=i;}
  if(f<0||!v)return;memcpy(ad[f].a,p,8);memcpy(ad[f].a+8,ad[0].a+8,8);ad[f].end=until(t,v);ad[f].pref=until(t,pr);begin(f,t);}
static void clash(int i){char s[46];ip6_str(ad[i].a,s);kprintf("Netzwerk: %s benutzt schon ein anderes Gerät\n",s);ad[i].st=A_DUP;if(i==DH)dh_begin(DH_DECL,now_us(),0);}
void ip6_in(const u8*f,u32 n){
  const u8*h=f+14;if(!on6||n<54||h[0]>>4!=6||!memcmp(f+6,host_mac,6))return;u32 m=g16(h+4);if(m>n-54)return;const u8*src=h+8,*dst=h+24,*p=h+40;u8 nh=h[6],hop=h[7];u64 t=now_us();
  if(!nh){if(m<8)return;u32 k=(p[1]+1)*8;if(k>m)return;nh=p[0];p+=k;m-=k;}
  bool any=!memcmp(src,NUL,16),mc=dst[0]==0xFF,ll=src[0]==0xFE&&(src[1]&0xC0)==0x80;int me=mc?-1:mine(dst);
  if(src[0]==0xFF||(nh!=6&&nh!=58&&nh!=17)||(mc?memcmp(dst,ALL,16)&&gof(dst)<0:me<0||ad[me].st!=A_OK||(f[0]&1))||fold(sum(p,m,psum(src,dst,nh,m))))return;
  if(nh==6){if(!mc&&!any)tcp_in(f+6,true,src,dst,p,m);return;}
  if(m<8)return;
  if(nh==17){if(mc||any||g16(p+4)!=m||!g16(p+6))return;if(g16(p+2)==546){if(me==0&&ll)dh_in(p+8,m-8,t);}else clock_udp(src,g16(p),g16(p+2),p+8,m-8);return;}
  if(p[0]==128&&!mc&&!any&&m<=1460){memcpy(P6,p,m);P6[0]=129;send(f+6,dst,src,58,64,m,2,0);return;}
  if(p[0]==2&&!mc&&m>=60&&p[14]==6&&!memcmp(p+16,dst,16)){tcp_big(p+32,p+16,p+48,MAX(g32(p+4),1280u)-60);return;}                      // Paket war für einen Abschnitt des Wegs zu groß
  if(p[0]==130&&ll&&m>=24&&(!memcmp(p+8,NUL,16)||gof(p+8)>=0)){group(2,m<28);return;}
  if(hop!=255||p[1])return;                                                  // alles Weitere darf nur aus dem eigenen Netz kommen
  if(p[0]==135&&m>=24){int i=mine(p+8);if(i<0)return;
    if(ad[i].st==A_TEST){if(any)clash(i);return;}if(ad[i].st!=A_OK)return;
    if(any)tell(0,ad[i].a,ALL,0x20);else tell(f+6,ad[i].a,src,0x60);return;}
  if(p[0]==136&&m>=24){int i=mine(p+8);if(i>=0){if(ad[i].st==A_TEST)clash(i);return;}
    const u8*mac=f+6;for(u32 k=24;k<m;){u32 l=k+8<=m?p[k+1]*8:0;if(!l||k+l>m)return;if(p[k]==2)mac=p+k+2;k+=l;}if(!mc)nb_heard(p+8,mac);return;}
  if(p[0]==134&&m>=16&&ll&&ad[0].st==A_OK){
    for(u32 i=16;i<m;){u32 l=i+8<=m?p[i+1]*8:0;if(!l||i+l>m)return;i+=l;}          // erst alles prüfen, dann übernehmen
    nrs=9;if((p[5]&0x80)&&on6==H6_AUTO&&dh.st==DH_OFF)dh_begin(DH_SOL,t,1000);
    {int pr=p[5]>>3&3;router(src,pr==1?3:pr==3?1:2,g16(p+6),t);}
    for(u32 i=16;i<m;i+=p[i+1]*8){if(p[i]==3&&p[i+1]==4){prefix(p+i,t);onlink(p+i,until(t,g32(p+i+4)),t);}
      if(p[i]==25&&p[i+1]>=3&&p[i+1]&1)for(u32 k=8;k<p[i+1]*8u;k+=16)add_dns(p+i+k,until(t,g32(p+i+4)),false);if(p[i]==5){u32 x=g32(p+i+4);if(x>=1280&&x<=1500)mtu=x;}}}}
void ip6_tick(u64 t){
  if(!on6)return;
  for(int i=0;i<NA6;i++){if(ad[i].st==A_TEST&&t>=ad[i].t){ad[i].st=A_OK;char s[46];ip6_str(ad[i].a,s);kprintf("Netzwerk: IPv6-Adresse des Hosts ist %s\n",s);if(!i){group(4,false);trs=t;if(on6==H6_DHCP)dh_begin(DH_SOL,t,1000);if(!cert_ok)tls_cert(store.net.certip);}tell(0,ad[i].a,ALL,0x20);}
    if(i&&ad[i].st&&t>=ad[i].end)ad[i].st=A_FREE;}
  dh_tick(t);
  if(ad[0].st==A_OK&&nrs<3&&t>=trs){nrs++;trs=t+4000000;u8*p=P6;memset(p,0,16);p[0]=133;p[8]=p[9]=1;memcpy(p+10,host_mac,6);icmp(0,ad[0].a,RTR,16);}}   // nach Routern fragen
