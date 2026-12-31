// Virtueller Switch, Netzwerkkarte der VMs (virtio-net) und der TCP/IP-Teil des Hosts
#include "vmdev.h"
#include "net.h"
struct nic*uplink;u32 host_ip;static u32 hmask,hgw;u8 host_mac[6];static bool up;static u16 hvlan;
enum{SW_UP=-1,SW_HOST=-2};

// ---- Switch: jede Netzwerkkarte einer VM hat einen Anschluss und eine feste MAC. Fremde Absender werden verworfen, unbekannte Ziele gehen nach außen.
// Jedes Paket gehört zu genau einem Netzwerk. 0 ist das Hausnetz, dort sind Pakete ohne VLAN-Nummer unterwegs.
// Netzwerke mit VLAN bekommen ihre Nummer erst am Kabel (802.1Q). VMs sehen sie nie und können sie auch nicht selbst setzen.
// Der Host selbst gehört zum Hausnetz oder zum VLAN hvlan. Gibt es für diese Nummer kein Netzwerk für VMs, ist er dort allein (HOSTNET).
#define HQ 256
#define HOSTNET (MAXNET+1)
static u8*hq;static u16 hql[HQ];static u32 hqh,hqt;
static void to_host(const u8*f,u32 n){if(hq&&hqh-hqt<HQ){memcpy(hq+hqh%HQ*2048,f,n);hql[hqh++%HQ]=n;}}
static bool vnet_rx(struct vm*v,int k,const u8*f,u32 n);
const u8*port_mac(int p){return p<MAXVM?store.vm[p].mac:store.nic2[p-MAXVM].mac;}int port_net(int p){return p<MAXVM?store.vm[p].net:store.nic2[p-MAXVM].net;}
static void to_up(int net,const u8*f,u32 n){
  if(!uplink||!up)return;static u8 b[1600];
  if(!net)memcpy(b,f,n);else{if((net!=HOSTNET&&!store.vnet[net-1].up)||n>1514)return;memcpy(b,f,12);p16(b+12,0x8100);p16(b+14,net==HOSTNET?hvlan:store.vnet[net-1].vlan);memcpy(b+16,f+12,n-12);n+=4;}
  if(n<60){memset(b+n,0,60-n);n=60;}uplink->tx(uplink,b,n);}
static int by_vlan(u32 vid){                                               // Netzwerk zu einer Nummer vom Kabel, -1: hier unbekannt
  if(!vid)return 0;for(int i=0;i<MAXNET;i++)if(store.vnet[i].used&&store.vnet[i].up&&store.vnet[i].vlan==vid)return i+1;return vid==hvlan?HOSTNET:-1;}
static void snoop_host(struct vm*sv,const u8*f,u32 n){   // Hostnamen des Gastes aus seiner DHCP-Anfrage (Option 12) mitlesen, nur zur Anzeige
  if(n<282)return;u32 ihl=(f[14]&15)*4;if(ihl<20)return;
  if(f[14+9]!=17)return;u32 uo=14+ihl;if(uo+8>n)return;
  if(g16(f+uo+2)!=67)return;u32 oo=uo+8+236;if(oo+4>n||g32(f+oo)!=0x63825363)return;oo+=4;
  while(oo+2<=n){u8 t=f[oo];if(t==255)break;if(t==0){oo++;continue;}u8 l=f[oo+1];if(oo+2+l>n)break;
    if(t==12&&l){u32 m=l<31?l:31,j=0;for(u32 k=0;k<m;k++){u8 c=f[oo+2+k];if(c>=0x20&&c!=0x7f)sv->host[j++]=c;}sv->host[j]=0;return;}
    oo+=2+l;}}
static void dhcp_serve(int src,int net,const u8*f,u32 n){   // Für interne Netzwerke mit eingeschalteter Adressvergabe: eine DHCP-Anfrage des Gastes beantworten
  if(net<1||net>MAXNET||store.vnet[net-1].up||!storex.netdhcp[net-1])return;   // nur interne Netzwerke, in denen der Host die Adressen vergibt
  struct vm*sv=vms[src%MAXVM];if(!sv)return;
  if(n<282)return;u32 ihl=(f[14]&15)*4;if(ihl<20||f[14+9]!=17)return;
  u32 uo=14+ihl;if(uo+8>n||g16(f+uo+2)!=67)return;u32 bo=uo+8;if(bo+240>n||g32(f+bo+236)!=0x63825363)return;
  int mt=0;for(u32 o=bo+240;o+2<=n;){u8 t=f[o];if(t==255)break;if(t==0){o++;continue;}u8 l=f[o+1];if(o+2+l>n)break;if(t==53&&l>=1)mt=f[o+2];o+=2+l;}
  if(mt!=1&&mt!=3)return;                                    // nur DISCOVER (1) und REQUEST (3)
  u32 base=0x0A000000u|((u32)net<<16),srv=base|1,yi=base|(20+(src%MAXVM));   // 10.<Netz>.0.0/24, Host .1, Gast .(20+Steckplatz)
  sv->ip4=yi;                                               // der Host kennt die vergebene Adresse und zeigt sie gleich an
  u8 b[342];memset(b,0,sizeof b);
  memcpy(b,f+6,6);memcpy(b+6,host_mac,6);p16(b+12,0x0800);   // an die Absenderadresse des Gastes, vom Host
  u8*p=b+42;p[0]=2;p[1]=1;p[2]=6;memcpy(p+4,f+bo+4,4);p32(p+16,yi);p32(p+20,srv);memcpy(p+28,f+bo+28,6);   // BOOTP: Antwort, xid übernommen, yiaddr, siaddr, chaddr
  u8*op=p+236;u32 oi=0;p32(op,0x63825363);oi=4;
  op[oi++]=53;op[oi++]=1;op[oi++]=mt==1?2:5;op[oi++]=54;op[oi++]=4;p32(op+oi,srv);oi+=4;
  op[oi++]=51;op[oi++]=4;p32(op+oi,0xFFFFFFFFu);oi+=4;op[oi++]=1;op[oi++]=4;p32(op+oi,0xFFFFFF00u);oi+=4;op[oi++]=255;
  u32 udplen=8+236+oi,iplen=20+udplen;u8*h=b+14,*u=b+34;
  h[0]=0x45;p16(h+2,iplen);h[8]=64;h[9]=17;p32(h+12,srv);p32(h+16,0xFFFFFFFFu);*(u16*)(h+10)=fold(sum(h,20,0));
  p16(u,67);p16(u+2,68);p16(u+4,udplen);                    // UDP-Prüfsumme bleibt 0 (bei IPv4 erlaubt)
  vnet_rx(sv,src/MAXVM,b,14+iplen);}
static void sw_in(int src,const u8*f,u32 n){
  if(n<14||n>1518)return;bool mc=f[0]&1;int hn=by_vlan(hvlan),net=src==SW_HOST?hn:0;u16 ty=g16(f+12);
  if(src>=0){net=port_net(src);if(ty==0x8100||ty==0x88A8||ty==0x9100)return;}
  else if(src==SW_UP&&ty==0x8100){if(n<18)return;if((net=by_vlan(g16(f+14)&0xFFF))<0)return;
    static u8 b[1518];memcpy(b,f,12);memcpy(b+12,f+16,n-16);f=b;n-=4;}
  if(src>=0){struct vm*sv=vms[src%MAXVM];
    if(sv&&(storex.secpol[src%MAXVM]&1))memcpy(sv->n[src/MAXVM].eff,f+6,6);   // die VM darf fremde Absenderadressen senden; wir merken uns die benutzte Adresse für die Rückrichtung
    else if(memcmp(f+6,port_mac(src),6))return;                              // sonst gefälschte Absenderadresse verwerfen
    if(sv){u32 ip=0;                                                         // IPv4-Adresse des Gastes mitlesen, nur zur Anzeige
      if(ty==0x0806&&n>=28)ip=g32(f+28);else if(ty==0x0800&&n>=34){ip=g32(f+26);snoop_host(sv,f,n);dhcp_serve(src,net,f,n);}
      if(ip&&ip!=0xFFFFFFFF&&(ip>>24)!=127&&(ip>>28)!=0xE)sv->ip4=ip;}}       // keine 0, kein Broadcast, kein 127.x, kein Multicast
  int dst=-1;
  for(int i=0;i<2*MAXVM;i++){struct vm*v=vms[i%MAXVM];int k=i/MAXVM;if(i==src||port_net(i)!=net||!v||v->state!=VM_RUN||!v->n[k].on)continue;
    bool to_me=!mc&&(!memcmp(f,port_mac(i),6)||((storex.secpol[i%MAXVM]&1)&&!memcmp(f,v->n[k].eff,6)));   // an die Port-Adresse oder an die zuletzt benutzte Adresse
    if(mc||to_me||(storex.secpol[i%MAXVM]&2))vnet_rx(v,k,f,n);   // Zustellung an den Empfänger, an alle bei Rundruf, und an mithörende VMs (Lauschmodus)
    if(to_me)dst=i;}
  if(dst>=0)return;                                             // Unicast an eine VM zugestellt, nicht nach außen weiterreichen
  if(net==hn&&src!=SW_HOST&&(mc||!memcmp(f,host_mac,6))){to_host(f,n);if(!mc)return;}
  if(src!=SW_UP)to_up(net,f,n);}

void vm_send(int src,const u8*f,u32 n){sw_in(src,f,n);}

// ---- virtio-net (PCI, Legacy-Schnittstelle)
#define QN 256
struct desc{u64 a;u32 l;u16 f,n;}PACKED;
static void nirq(struct vm*v,int k){v->n[k].isr|=1;pline(v,P_NIC(k),true);}
static bool used(struct vm*v,u64 q,u16 h,u32 l){struct{u32 i,l;}PACKED u={h,l};u16 ui,fl;
  if(!gcopy(v,q+8194,&ui,2,false))return false;
  gcopy(v,q+8196+8*(ui%QN),&u,8,true);ui++;mb();gcopy(v,q+8194,&ui,2,true);return gcopy(v,q+4096,&fl,2,false)&&!(fl&1);}
static bool net_allow_rx(struct vm*v,u32 bytes);
static bool vnet_rx(struct vm*v,int card,const u8*f,u32 n){struct vnic*w=&v->n[card];
  if(!net_allow_rx(v,n))return false;                       // ankommende Bandbreitengrenze: über der Grenze wird der Rahmen verworfen
  if(FW_E1K(v->fw))return e1k_rx(v,card,f,n);
  if(!(w->st&4)||!w->q[0])return false;u64 q=(u64)w->q[0]<<12;u16 idx,h;
  if(!gcopy(v,q+4098,&idx,2,false)||idx==w->last[0]||!gcopy(v,q+4100+2*(w->last[0]%QN),&h,2,false))return false;
  static u8 b[1600];memset(b,0,10);memcpy(b+10,f,n);n+=10;u32 o=0;u16 i=h;struct desc d;
  for(int k=0;k<QN&&o<n;k++){if(i>=QN||!gcopy(v,q+i*16,&d,16,false)||!(d.f&2))break;u32 l=MIN(d.l,n-o);if(!gcopy(v,d.a,b+o,l,true))break;o+=l;if(!(d.f&1))break;i=d.n;}
  w->last[0]++;v->nrx+=n;if(used(v,q,h,o==n?n:0))nirq(v,card);return true;}
// Nach einem Umzug: Switches im Netzwerk sollen die Adressen der VM ab jetzt an diesem Anschluss suchen (RARP, wie bei anderen Hypervisoren)
void net_hello(int vm){for(int p=vm;p<2*MAXVM;p+=MAXVM){if(p>=MAXVM&&!store.nic2[vm].on)break;u8 f[60]={0};memset(f,0xFF,6);memcpy(f+6,port_mac(p),6);static const u8 h[10]={0x80,0x35,0,1,8,0,6,4,0,3};memcpy(f+12,h,10);memcpy(f+22,port_mac(p),6);memcpy(f+32,port_mac(p),6);sw_in(p,f,60);}}
// Token-Eimer für eine Richtung: darf die VM gerade noch so viele Bytes übertragen? Über der Grenze wird der Rahmen verworfen (der Gast drosselt dann selbst).
static bool bucket(struct vm*v,u64*tok,u64*tt,u32 bytes){
  u32 mbit=storex.netlim[v->idx];if(!mbit)return true;                 // keine Grenze gesetzt
  u64 rate=(u64)mbit*125000;                                           // MBit/s -> Bytes/s
  u64 t=now_us();if(!*tt){*tt=t;*tok=rate/5;}                          // beim ersten Mal mit einem kleinen Vorrat starten
  *tok+=(t-*tt)*rate/1000000;*tt=t;                                    // auffüllen nach verstrichener Zeit
  u64 burst=rate/5;if(burst<3000)burst=3000;                          // Puffer bis etwa 200 ms, mindestens ~zwei Rahmen
  if(*tok>burst)*tok=burst;
  if(*tok<bytes)return false;                                          // zu wenig Tokens -> verwerfen
  *tok-=bytes;return true;}
static bool net_allow(struct vm*v,u32 bytes){return bucket(v,&v->ntok,&v->ntok_t,bytes);}       // ausgehend
static bool net_allow_rx(struct vm*v,u32 bytes){return bucket(v,&v->ntok_r,&v->ntok_r_t,bytes);} // ankommend, eigener Eimer bei gleicher Rate
static void vnet_tx(struct vm*v,int card){struct vnic*w=&v->n[card];
  if(!(w->st&4)||!w->q[1])return;u64 q=(u64)w->q[1]<<12;u16 idx,h;bool irq=false;
  for(int g=0;g<QN&&gcopy(v,q+4098,&idx,2,false)&&idx!=w->last[1];g++){
    if(!gcopy(v,q+4100+2*(w->last[1]%QN),&h,2,false))break;
    u8 b[1600];u32 o=0;u16 i=h;struct desc d;bool ok=false;
    for(int k=0;k<QN;k++){if(i>=QN||!gcopy(v,q+i*16,&d,16,false)||(d.f&2)||d.l>sizeof b-o||!gcopy(v,d.a,b+o,d.l,false))break;o+=d.l;if(!(d.f&1)){ok=true;break;}i=d.n;}
    w->last[1]++;if(used(v,q,h,0))irq=true;
    if(ok&&o>24&&net_allow(v,o-10)){v->ntx+=o;sw_in(v->idx+card*MAXVM,b+10,o-10);}}   // über der Bandbreitengrenze wird der Rahmen still verworfen
  if(irq)nirq(v,card);}
void vnet_reset(struct vm*v,int card){struct vnic*w=&v->n[card];w->q[0]=w->q[1]=0;w->last[0]=w->last[1]=0;w->sel=0;w->st=w->isr=0;w->feat=0;}
u32 vnet_r(struct vm*v,int card,int o,int sz){struct vnic*w=&v->n[card];
  if(o>=0x14){u8 c[12]={0};memcpy(c,port_mac(v->idx+card*MAXVM),6);c[6]=1;u32 x=0;if(o-0x14+sz<=12)memcpy(&x,c+o-0x14,sz);return x;}
  switch(o){case 0:return 1<<5|1<<16;case 4:return w->feat;case 8:return w->sel<2?w->q[w->sel]:0;case 0xC:return w->sel<2?QN:0;case 0xE:return w->sel;case 0x12:return w->st;
    case 0x13:{u8 x=w->isr;w->isr=0;pline(v,P_NIC(card),false);return x;}}return 0;}
void vnet_w(struct vm*v,int card,int o,u32 x){struct vnic*w=&v->n[card];switch(o){case 4:w->feat=x;break;case 8:if(w->sel<2){w->q[w->sel]=x;w->last[w->sel]=0;}break;case 0xE:w->sel=x;break;case 0x10:if((x&0xFFFF)==1)vnet_tx(v,card);break;
  case 0x12:if(x&0xFF)w->st=x;else{vnet_reset(v,card);pline(v,P_NIC(card),false);}break;}}

// ---- IPv4 des Hosts
u32 sum(const u8*p,u32 n,u32 s){while(n>1){s+=*(u16*)p;p+=2;n-=2;}if(n)s+=*p;return s;}
u16 fold(u32 s){while(s>>16)s=(s&0xFFFF)+(s>>16);return ~s;}
u8 out[1600];void host_tx(const u8*f,u32 n){sw_in(SW_HOST,f,n);}
static void ip_send(const u8*mac,u32 src,u32 dst,u8 proto,u32 n){          // Nutzdaten liegen schon in out+34
  static u16 id;u8*f=out,*h=f+14;memcpy(f,mac,6);memcpy(f+6,host_mac,6);p16(f+12,0x0800);
  memset(h,0,20);h[0]=0x45;p16(h+2,20+n);p16(h+4,++id);h[6]=0x40;h[8]=64;h[9]=proto;p32(h+12,src);p32(h+16,dst);*(u16*)(h+10)=fold(sum(h,20,0));
  sw_in(SW_HOST,f,34+n);}
static u16 l4sum(const u8*h,u32 n){u32 s=sum(h+12,8,0);s+=__builtin_bswap16(h[9]);s+=__builtin_bswap16(n);return fold(sum(h+20,n,s));}
static const u8 BC[6]={255,255,255,255,255,255};
static void arp(const u8*mac,int op,u32 tip,const u8*tmac){u8*f=out;memcpy(f,mac,6);memcpy(f+6,host_mac,6);p16(f+12,0x0806);
  p16(f+14,1);p16(f+16,0x0800);f[18]=6;f[19]=4;p16(f+20,op);memcpy(f+22,host_mac,6);p32(f+28,host_ip);memcpy(f+32,tmac,6);p32(f+38,tip);sw_in(SW_HOST,f,42);}
void ip_str(u32 a,char*o){snprintf(o,16,"%u.%u.%u.%u",a>>24,a>>16&255,a>>8&255,a&255);}
static void set_ip(u32 a,u32 m,u32 g){bool n=a&&a!=host_ip;host_ip=a;hmask=m;hgw=g;if(n){tls_cert(a);char s[16];ip_str(a,s);kprintf("Netzwerk: Adresse des Hosts ist %s\n",s);arp(BC,1,a,BC);}}
// ---- Eigene Verbindungen: Nachbarn suchen, bei IPv4 mit ARP, bei IPv6 mit einer Nachbaranfrage. Nur Antworten auf eigene Fragen zählen
#define NNB 8
static struct{u8 a[16],mac[6],st;int n;u64 t;}nb[NNB];                      // st: 0 frei, 1 gefragt, 2 bekannt. n: Zahl der Fragen, t: nächste Frage oder Verfall
void nb_heard(const u8*a,const u8*mac){for(int i=0;i<NNB;i++)if(nb[i].st==1&&!memcmp(nb[i].a,a,16)&&!(mac[0]&1)){memcpy(nb[i].mac,mac,6);nb[i].st=2;nb[i].t=now_us()+20000000;}}
bool net_from(const u8*to){return is4(to)?host_ip!=0:ip6_src(to)!=0;}
bool net_is_me(const u8*a){return is4(a)?g32(a+12)==host_ip:ip6_mine(a);}
void net_str(const u8*a,char o[46]){if(is4(a))ip_str(g32(a+12),o);else ip6_str(a,o);}
int net_route(const u8*to,u8 mac[6]){
  u8 h[16];u64 t=now_us();if(!net_from(to))return -1;
  if(is4(to)){u32 d=g32(to+12);d=!((d^host_ip)&hmask)?d:hgw;if(!d)return -1;map4(h,d);}else if(!ip6_hop(to,h))return -1;
  int e=-1,old=0;for(int i=0;i<NNB;i++){if(nb[i].st==2&&t>=nb[i].t)nb[i].st=0;if(nb[i].st&&!memcmp(nb[i].a,h,16))e=i;if(!nb[i].st||(nb[old].st&&nb[i].t<nb[old].t))old=i;}
  if(e<0){e=old;memcpy(nb[e].a,h,16);nb[e].st=1;nb[e].n=0;nb[e].t=0;}
  if(nb[e].st==2){memcpy(mac,nb[e].mac,6);return 1;}
  if(t<nb[e].t)return 0;if(nb[e].n++>=4){nb[e].st=0;u8 g[16];if(is4(h))return -2;ip6_deaf(h);return ip6_hop(to,g)&&memcmp(g,h,16)?0:-2;}      // vielleicht gibt es einen zweiten Router
  static const u8 z[6];nb[e].t=t+1000000;if(is4(h))arp(BC,1,g32(h+12),z);else ip6_ask(h);return 0;}
void net_udp(const u8*mac,const u8*dst,u16 sp,u16 dp,const void*b,u32 n){
  if(!is4(dst)){u8*u=out+54;memmove(u+8,b,n);p16(u,sp);p16(u+2,dp);p16(u+4,8+n);ip6_udp(mac,dst,8+n);return;}
  u32 to=g32(dst+12);u8*u=out+34,*h=out+14;memcpy(u+8,b,n);p16(u,sp);p16(u+2,dp);p16(u+4,8+n);p16(u+6,0);
  p32(h+12,host_ip);p32(h+16,to);h[9]=17;u16 s=l4sum(h,8+n);*(u16*)(u+6)=s?s:0xFFFF;ip_send(mac,host_ip,to,17,8+n);}
// ---- DHCP
enum{D_OFF,D_DISC,D_REQ,D_BOUND};
static int dst;static u32 dxid,doff,dsrv,dtry,ddns;static u64 dnext,dend;
static void dhcp_send(int type){
  u8*u=out+34,*b=u+8;memset(u,0,8+300);b[0]=1;b[1]=1;b[2]=6;p32(b+4,dxid);if(dst==D_BOUND)p32(b+12,host_ip);b[10]=dst==D_BOUND?0:0x80;memcpy(b+28,host_mac,6);
  p32(b+236,0x63825363);u8*o=b+240;*o++=53;*o++=1;*o++=type;
  if(type==3&&dst!=D_BOUND){*o++=50;*o++=4;p32(o,doff);o+=4;*o++=54;*o++=4;p32(o,dsrv);o+=4;}
  *o++=55;*o++=3;*o++=1;*o++=3;*o++=6;*o++=12;*o++=9;memcpy(o,"kernvisor",9);o+=9;*o=255;
  p16(u,68);p16(u+2,67);p16(u+4,308);u32 src=dst==D_BOUND?host_ip:0;
  u8*h=out+14;p32(h+12,src);p32(h+16,~0u);h[9]=17;*(u16*)(u+6)=l4sum(h,308);ip_send(BC,src,~0u,17,308);}
static void dhcp_start(void){rnd_bytes(&dxid,4);dst=D_DISC;dtry=0;dnext=0;}
static void dhcp_in(const u8*b,u32 n){
  if(n<244||b[0]!=2||g32(b+4)!=dxid||memcmp(b+28,host_mac,6)||g32(b+236)!=0x63825363||dst==D_OFF)return;
  u32 yi=g32(b+16),m=0,g=0,s=0,le=3600,ty=0,ns=0;
  for(u32 i=240;i+1<n&&b[i]!=255;){if(!b[i]){i++;continue;}u32 l=b[i+1];const u8*p=b+i+2;if(i+2+l>n)return;
    if(b[i]==53&&l)ty=*p;if(l>=4){if(b[i]==1)m=g32(p);if(b[i]==3)g=g32(p);if(b[i]==6)ns=g32(p);if(b[i]==54)s=g32(p);if(b[i]==51)le=g32(p);}i+=2+l;}
  if(ty==2&&dst==D_DISC&&yi){doff=yi;dsrv=s;dst=D_REQ;dtry=0;dnext=0;}
  else if(ty==5&&(dst==D_REQ||dst==D_BOUND)&&yi){set_ip(yi,m?m:0xFFFFFF00,g);ddns=ns;dst=D_BOUND;le=MIN(MAX(le,60u),86400u*7);u64 t=now_us();dnext=t+le*500000ul;dend=t+le*1000000ul;dtry=0;}
  else if(ty==6&&dst!=D_DISC){set_ip(0,0,0);dhcp_start();dnext=now_us()+1000000;}}
static void dhcp_tick(u64 t){
  if(dst==D_OFF||t<dnext)return;
  if(dst==D_BOUND){if(t>=dend){set_ip(0,0,0);dhcp_start();return;}dhcp_send(3);dnext=t+MAX((dend-t)/2,5000000ul);return;}
  if(dst==D_REQ&&dtry>=4)dhcp_start();
  dhcp_send(dst==D_REQ?3:1);dnext=t+(1000000ul<<MIN(dtry,4u));dtry++;}
void conn_ip(struct conn*c,char o[46]){if(c->v6)ip6_str(c->ip,o);else ip_str(g32(c->ip),o);}
// ---- TCP: nur Server, Port 443 verschlüsselt, Port 80 leitet dorthin um
#define NC 12
enum{T_FREE,T_SYN,T_EST,T_FIN,T_OPEN};            // T_OPEN: eigener Verbindungsaufbau
static struct conn*cs;static struct tls*ctls[NC];
static u32 rto(struct conn*c){return 200000u<<MIN(c->tries,4);}
static void tseg(struct conn*c,u8 fl,u32 seq,u32 n){                       // Nutzdaten stehen ab seq im Sendering
  u8*t=out+(c->v6?54:34);u32 hl=20;memset(t,0,20);p16(t,c->lport);p16(t+2,c->port);p32(t+4,seq);p32(t+8,c->rn);t[13]=fl;p16(t+14,60000);
  if(fl&2){t[20]=2;t[21]=4;p16(t+22,c->v6?ip6_mss():1460);hl=24;}t[12]=hl<<2;
  if(n){u32 o=seq%TXB,k=MIN(n,TXB-o);memcpy(t+hl,c->tx+o,k);memcpy(t+hl+k,c->tx,n-k);}
  if(c->v6){ip6_tcp(c->mac,c->la,c->ip,hl+n);return;}
  u8*h=out+14;h[9]=6;memcpy(h+12,c->la,4);memcpy(h+16,c->ip,4);*(u16*)(t+16)=l4sum(h,hl+n);ip_send(c->mac,g32(c->la),g32(c->ip),6,hl+n);}
static void tfree(struct conn*c){if(c->st){c->st=T_FREE;if(c->cl==2)nas_closed(c);else if(c->cl)mv_closed(c);else web_closed(c);}}
static void push(struct conn*c){                                            // Ist noch etwas unterwegs und kommt noch mehr, warten kleine Reste auf volle Pakete. Sonst entstünde aus jeder Bestätigung ein winziges Paket
  u32 w=MIN(c->wnd,c->cwnd);
  while(c->st==T_EST||c->st==T_FIN){
    u32 fl=c->nxt-c->una;i32 left=c->txe-c->nxt;
    if(left>0){if(fl>=w)break;u32 n=MIN(MIN((u32)left,c->mss),w-fl);if(fl&&n<c->mss&&(n<(u32)left||c->act))break;tseg(c,n==(u32)left?0x18:0x10,c->nxt,n);if(!fl)c->timer=now_us()+rto(c);c->nxt+=n;}
    else if(c->eof&&!left&&!c->finout){tseg(c,0x11,c->nxt,0);if(!fl)c->timer=now_us()+rto(c);c->nxt++;c->finout=true;c->st=T_FIN;}
    else break;}
  if((i32)(c->nxt-c->mx)>0)c->mx=c->nxt;}
static void put(struct conn*c,const u8*p,u32 n){u32 o=c->txe%TXB,k=MIN(n,TXB-o);memcpy(c->tx+o,p,k);memcpy(c->tx,p+k,n-k);c->txe+=n;}
static u32 take(struct conn*c,u8*d,u32 cap){                                // nächstes Stück der Antwort
  u32 n;if(c->ro<c->hl){n=MIN(cap,c->hl-c->ro);memcpy(d,c->hdr+c->ro,n);}else{n=MIN(cap,c->hl+c->bl-c->ro);memcpy(d,c->body+c->ro-c->hl,n);}c->ro+=n;return n;}
static void pump(struct conn*c){                                            // Antwort (verschlüsselt) in den Sendering füllen
  if(c->st!=T_EST){push(c);return;}
  while(!c->eof){
    u32 room=TXB-(c->txe-c->una),n;
    if(!c->tls){static u8 t[4096];if(!c->act)break;if(c->ro==c->hl+c->bl){c->act=false;break;}if(!room)break;n=take(c,t,MIN(room,4096u));put(c,t,n);continue;}
    int s=tls_state(c->tls);
    if(s&TL_CLOSED){c->eof=true;c->act=false;c->close=true;break;}
    if(s&TL_SENDREC){if(!room)break;u8*p=tls_buf(c->tls,TL_SENDREC,&n);n=MIN(n,room);put(c,p,n);tls_ack(c->tls,TL_SENDREC,n);continue;}
    if(c->act&&(s&TL_SENDAPP)){
      if(c->ro==c->hl+c->bl){if(c->more){c->want=true;break;}c->act=false;if(c->close)tls_close(c->tls);continue;}
      u8*p=tls_buf(c->tls,TL_SENDAPP,&n);n=take(c,p,n);tls_ack(c->tls,TL_SENDAPP,n);if(c->ro==c->hl+c->bl)tls_flush(c->tls);continue;}
    if(c->close&&!c->act)c->eof=true;
    break;}
  if(!c->act&&(c->finin||(c->close&&!c->tls)))c->eof=true;
  push(c);}
void tcp_reply(struct conn*c){c->act=true;c->ro=0;pump(c);}
static void given(struct conn*c,const u8*d,u32 n){if(c->cl==2)nas_data(c,d,n);else if(c->cl)mv_data(c,d,n);else web_data(c,d,n);}
static u32 room(struct conn*c){return c->upl?(u32)MIN(c->upl,1ul<<30):RQMAX-c->rqn;}
static u32 feed(struct conn*c,const u8*d,u32 n){                            // empfangene Bytes verarbeiten, liefert die Zahl der verbrauchten
  if(c->eof||c->st!=T_EST)return n;
  if(!c->tls){if(c->close)return n;u32 k=MIN(n,room(c));if(k)given(c,d,k);return k;}
  u32 o=0;for(;;){int s=tls_state(c->tls);u32 k;
    if(s&TL_CLOSED||c->close){pump(c);return n;}
    if(s&TL_RECVAPP){static u8 t[16384];u8*p=tls_buf(c->tls,TL_RECVAPP,&k);k=MIN(MIN(k,room(c)),(u32)sizeof t);if(!k)return o;memcpy(t,p,k);tls_ack(c->tls,TL_RECVAPP,k);given(c,t,k);continue;}
    if(s&TL_SENDREC){pump(c);s=tls_state(c->tls);}
    if(o<n&&(s&TL_RECVREC)){u8*p=tls_buf(c->tls,TL_RECVREC,&k);k=MIN(k,n-o);memcpy(p,d+o,k);tls_ack(c->tls,TL_RECVREC,k);o+=k;continue;}
    pump(c);return o;}}
static void whom(struct conn*c,const u8*mac,bool v6,const u8*src,const u8*dst){memcpy(c->mac,mac,6);c->v6=v6;memcpy(c->ip,src,v6?16:4);memcpy(c->la,dst,v6?16:4);}
static void rst(const u8*mac,bool v6,const u8*src,const u8*dst,const u8*t,u32 n){static struct conn c;whom(&c,mac,v6,src,dst);c.port=g16(t);c.lport=g16(t+2);u8 f=t[13];if(f&4)return;c.rn=g32(t+4)+n+((f&2)!=0)+(f&1);tseg(&c,0x14,f&16?g32(t+8):0,0);}
static struct conn*find(bool v6,const u8*src,const u8*dst,u16 port,u16 lp){u32 l=v6?16:4;if(cs)for(int i=0;i<NC;i++)if(cs[i].st&&cs[i].port==port&&cs[i].lport==lp&&cs[i].v6==v6&&!memcmp(cs[i].ip,src,l)&&!memcmp(cs[i].la,dst,l))return &cs[i];return 0;}
void tcp_big(const u8*peer,const u8*me,const u8*t,u32 mss){                  // t: Anfang des eigenen Pakets, das unterwegs nicht durchpasste
  struct conn*c=find(true,peer,me,g16(t+2),g16(t));u32 s=g32(t+4);if(!c||mss>=c->mss||(i32)(s-c->una)<0||(i32)(c->mx-s)<0)return;
  c->mss=mss;if(c->st==T_SYN)return;if(c->finout){c->finout=false;c->st=T_EST;}c->nxt=c->una;c->timer=now_us()+rto(c);push(c);}
void tcp_in(const u8*mac,bool v6,const u8*src,const u8*dst,const u8*t,u32 n){
  u16 lp=n<20?0:g16(t+2);if(!lp||(lp!=80&&lp!=443&&!find(v6,src,dst,g16(t),lp)))return;u32 hl=t[12]>>4<<2;if(hl<20||hl>n)return;u8 f=t[13];u32 seq=g32(t+4),ack=g32(t+8);const u8*d=t+hl;n-=hl;u64 now=now_us();
  struct conn*c=find(v6,src,dst,g16(t),lp);
  if(c&&c->st==T_OPEN){
    if(f&16&&ack!=c->nxt)return;if(f&4){if(f&16)tfree(c);return;}if((f&18)!=18)return;
    for(u32 i=20;i<hl;){u8 k=t[i];if(!k)break;if(k==1){i++;continue;}if(i+1>=hl||t[i+1]<2)break;if(k==2&&i+4<=hl)c->mss=MIN(MAX(g16(t+i+2),200u),1460u);i+=t[i+1];}
    c->rn=seq+1;c->una=ack;c->wnd=g16(t+14);c->cwnd=10*c->mss;c->tries=0;c->last=now;c->timer=now+rto(c);c->st=T_EST;tseg(c,0x10,c->nxt,0);pump(c);return;}
  if(c&&c->cl&&(f&2)){tseg(c,0x10,c->nxt,0);return;}
  if(c&&(f&2)&&c->st!=T_SYN){tfree(c);c=0;}
  if(c&&(f&4)){if(seq==c->rn)tfree(c);return;}
  if(!c){
    if((f&0x17)!=2||!cs){rst(mac,v6,src,dst,t,n);return;}
    for(int i=0;i<NC;i++)if(!cs[i].st)c=&cs[i];
    if(!c){for(int i=0;i<NC;i++)if((cs[i].st==T_SYN||(cs[i].st==T_EST&&!cs[i].act&&!cs[i].upl&&!cs[i].cl))&&(!c||cs[i].last<c->last))c=&cs[i];if(!c)return;tfree(c);}   // die am längsten ruhende Verbindung weicht
    u8*b=c->buf,*x=c->tx;struct tls*tl=ctls[c-cs];memset(c,0,sizeof*c);c->buf=b;c->tx=x;c->lport=lp;if(lp==443){c->tls=tl;tls_start(tl);}c->st=T_SYN;whom(c,mac,v6,src,dst);c->port=g16(t);c->mss=v6?1220:536;u32 mm=v6?ip6_mss():1460;
    for(u32 i=20;i<hl;){u8 k=t[i];if(!k)break;if(k==1){i++;continue;}if(i+1>=hl||t[i+1]<2)break;if(k==2&&i+4<=hl)c->mss=MIN(MAX(g16(t+i+2),200u),mm);i+=t[i+1];}
    u32 is;rnd_bytes(&is,4);c->rn=seq+1;c->una=is;c->nxt=c->mx=is+1;c->txe=c->nxt;c->wnd=g16(t+14);c->cwnd=10*c->mss;c->last=now;c->timer=now+rto(c);tseg(c,0x12,is,0);return;}
  if(c->st==T_SYN&&(f&2)){tseg(c,0x12,c->una,0);return;}
  if(!(f&16))return;c->last=now;
  if((i32)(ack-c->mx)>0){tseg(c,0x10,c->nxt,0);return;}
  if(c->st==T_SYN){if(ack!=c->nxt){rst(mac,v6,src,dst,t,n);return;}c->st=T_EST;}
  u32 ow=c->wnd;c->wnd=g16(t+14);
  if((i32)(ack-c->una)>0){c->cwnd=MIN(c->cwnd+(ack-c->una),65535u);c->una=ack;if((i32)(c->nxt-ack)<0)c->nxt=ack;c->tries=0;c->dup=0;c->timer=now+rto(c);
    if(c->st==T_EST){bool was=c->act;pump(c);if(was&&!c->act&&!c->close){given(c,0,0);feed(c,0,0);}}   // Antwort ist unterwegs: nächste Anfrage
    if(c->finout&&c->nxt==ack&&c->nxt==c->mx){if(c->finin){tfree(c);return;}c->timer=now+2000000;}}
  else if(ack==c->una&&c->nxt!=c->una&&!n&&c->wnd==ow&&!(f&1)&&++c->dup==3){c->cwnd=MAX(c->cwnd/2,2*c->mss);if(c->finout){c->finout=false;c->st=T_EST;}c->nxt=c->una;c->timer=now+rto(c);}
  if(n||(f&1)){
    u32 skip=c->rn-seq;
    if((i32)skip>=0&&skip<=n&&!c->finin){                                   // nur lückenlos anschließende Daten
      u32 k=n-skip,g=k?feed(c,d+skip,k):0;c->rn+=g;
      if(g==k&&(f&1)){c->rn++;c->finin=true;pump(c);}
      if(c->st)tseg(c,0x10,c->nxt,0);
      if(c->finin&&c->finout&&c->una==c->mx){tfree(c);return;}}
    else tseg(c,0x10,c->nxt,0);}
  if(c->st)pump(c);}
void tcp_abort(struct conn*c){if(!c->st)return;if(c->st!=T_OPEN)tseg(c,0x14,c->nxt,0);c->st=T_FREE;}
static struct conn*dial(const u8*to,const u8*mac,u16 port,const u8*pin,bool plain){struct conn*c=0;bool v6=!is4(to);const u8*me=v6?ip6_src(to):0;if(!cs||(v6?!me:!host_ip))return 0;for(int i=0;i<NC;i++)if(!cs[i].st)c=&cs[i];if(!c)return 0;
  u8*b=c->buf,*x=c->tx;struct tls*tl=ctls[c-cs];memset(c,0,sizeof*c);c->buf=b;c->tx=x;c->tls=plain?0:tl;c->cl=plain?2:1;c->upl=1ul<<40;if(!plain)tls_client(tl,pin);u8 s[16],d[16];if(v6){memcpy(s,to,16);memcpy(d,me,16);}else{memcpy(s,to+12,4);p32(d,host_ip);}whom(c,mac,v6,s,d);c->port=port;c->mss=v6?1220:536;
  do{u16 r;rnd_bytes(&r,2);c->lport=plain?600+r%424:49152+r%16384;}while(find(v6,s,d,port,c->lport));
  u32 is;rnd_bytes(&is,4);c->una=is;c->nxt=c->mx=is+1;c->txe=c->nxt;c->last=now_us();c->timer=c->last+rto(c);c->st=T_OPEN;tseg(c,2,is,0);return c;}
struct conn*tcp_open(const u8*to,const u8*mac,u16 port,const u8*pin){return dial(to,mac,port,pin,false);}struct conn*tcp_dial(const u8*to,const u8*mac,u16 port){return dial(to,mac,port,0,true);}
static bool tcp_tick(u64 t){bool any=false;if(cs)for(int i=0;i<NC;i++){struct conn*c=&cs[i];if(!c->st)continue;
  if(c->want){c->want=false;any=true;web_more(c);c->ro=c->hl;if(!c->want)pump(c);if(!c->st)continue;}                  // lange Antworten entstehen stückweise, dazwischen läuft alles andere weiter
 
  if(c->st!=T_SYN&&c->st!=T_OPEN&&c->nxt==c->una){if(c->finout&&t>c->timer)tfree(c);
    else if((i32)(c->txe-c->nxt)>0&&!c->wnd&&t>c->timer){tseg(c,0x10,c->nxt-1,0);c->timer=t+1000000;if(t-c->last>30000000)tfree(c);}      // Empfänger gerade voll: nachfragen
    else if(!c->act&&t-c->last>(c->upl?30000000ul:60000000ul))tfree(c);continue;}
  if(t<c->timer)continue;
  if(++c->tries>8){tfree(c);continue;}
  c->timer=t+rto(c);if(c->st==T_SYN||c->st==T_OPEN){tseg(c,c->st==T_SYN?0x12:2,c->una,0);continue;}
  c->cwnd=2*c->mss;if(c->finout){c->finout=false;c->st=T_EST;}c->nxt=c->una;push(c);}return any;}
// ---- Eingang des Hosts
static void host_in(u8*f,u32 n){
  rnd_stir(now_us());u16 ty=g16(f+12);
  if(ty==0x0806&&n>=42){if(host_ip&&g16(f+20)==2){u8 a[16];map4(a,g32(f+28));nb_heard(a,f+22);}if(host_ip&&g16(f+20)==1&&g32(f+38)==host_ip)arp(f+22,2,g32(f+28),f+22);return;}
  if(ty==0x86DD){ip6_in(f,n);return;}
  if(ty!=0x0800||n<34)return;u8*h=f+14;u32 hl=(h[0]&15)*4,tl=g16(h+2);
  if(h[0]>>4!=4||hl<20||tl<hl||tl>n-14||fold(sum(h,hl,0))||(g16(h+6)&0x3FFF))return;
  u32 dstip=g32(h+16),src=g32(h+12),m=tl-hl;u8*p=h+hl;
  u32 ps=sum(h+12,8,0)+__builtin_bswap16(h[9])+__builtin_bswap16(m);
  if(h[9]==17&&m>=8){u32 ul=g16(p+4);if(g16(p+2)==68&&g16(p)==67&&ul>=8&&ul<=m&&(!*(u16*)(p+6)||!fold(sum(p,m,ps))))dhcp_in(p+8,ul-8);else if(host_ip&&dstip==host_ip&&!(f[0]&1)&&ul>=8&&ul<=m&&(!*(u16*)(p+6)||!fold(sum(p,m,ps)))){u8 a[16];map4(a,src);clock_udp(a,g16(p),g16(p+2),p+8,ul-8);}return;}
  if(!host_ip||dstip!=host_ip||(f[0]&1))return;
  if(h[9]==1&&m>=8&&p[0]==8&&!fold(sum(p,m,0))&&m<=1480){memcpy(out+34,p,m);out[34]=0;*(u16*)(out+36)=0;*(u16*)(out+36)=fold(sum(out+34,m,0));ip_send(f+6,host_ip,src,1,m);return;}
  if(h[9]==6&&!fold(sum(p,m,ps)))tcp_in(f+6,false,h+12,h+16,p,m);}
// ---- Einrichtung und Takt
struct hostnet hnet;u32 net_backs;static struct hostnet hnew;static u64 tryat,tryend;
static void restart(void){                                                  // mit hnet neu beginnen, wartende Pakete gehören noch zum alten Netzwerk
  if(cs)for(int i=0;i<NC;i++)tfree(&cs[i]);
  hqt=hqh;hvlan=hnet.vlan;ddns=0;memset(nb,0,sizeof nb);clock_restart();set_ip(0,0,0);dst=D_OFF;ip6_restart(up?hnet.v6:H6_OFF);if(!up)return;if(hnet.fixed)set_ip(hnet.ip,hnet.mask,hnet.gw);else dhcp_start();}
static void from_store(void){struct netcfg*n=&store.net;tryat=tryend=0;struct ext*x=&storex;hnet=(struct hostnet){n->fixed,n->vlan>>15?x->v6mode==H6_FIXED||x->v6mode==H6_DHCP?x->v6mode:H6_AUTO:H6_OFF,(n->vlan&0x7FFF)<4095?n->vlan&0x7FFF:0,n->ip,n->mask,n->gw};if(hnet.v6==H6_FIXED){hnet.plen=x->plen;memcpy(hnet.ip6,x->ip6,16);memcpy(hnet.gw6,x->gw6,16);}}
void net_apply(void){from_store();restart();}                               // Einstellungen aus dem Datenspeicher übernehmen
static bool keep(const struct hostnet*h){struct netcfg*n=&store.net;n->fixed=h->fixed;n->vlan=h->vlan|(h->v6?0x8000:0);n->ip=h->ip;n->mask=h->mask;n->gw=h->gw;
  struct ext*x=&storex,o=*x;if(h->v6)x->v6mode=h->v6;if(h->v6==H6_FIXED){x->plen=h->plen;memcpy(x->ip6,h->ip6,16);memcpy(x->gw6,h->gw6,16);}    // sonst bleibt die feste Adresse als Vorschlag erhalten
  return (!memcmp(&o,x,sizeof o)||storex_save())&&store_save();}
bool net_set(const struct hostnet*h){bool ok=keep(h);net_apply();return ok;}
void net_try(const struct hostnet*h){hnew=*h;tryat=now_us()+1000000;}       // die Antwort an den Browser geht noch über das alte Netzwerk
u32 net_trial(void){u64 t=now_us();return tryend>t?(tryend-t)/1000000+1:0;}
void net_confirm(void){if(!tryend)return;tryend=0;kprintf("Netzwerk: neue Einstellungen des Hosts bestätigt%s\n",keep(&hnet)?"":", Speichern fehlgeschlagen");}
static void trial_tick(u64 t){
  if(tryat&&t>=tryat){tryat=0;tryend=t+180000000;hnet=hnew;if(hnet.vlan)kprintf("Netzwerk: neue Einstellungen des Hosts zur Probe, VLAN %u\n",hnet.vlan);else kprintf("Netzwerk: neue Einstellungen des Hosts zur Probe, ohne VLAN\n");restart();}
  if(tryend&&t>=tryend){net_backs++;kprintf("Netzwerk: ohne Bestätigung gelten wieder die bisherigen Einstellungen\n");net_apply();}}
static bool ipnum(const char*s,u32*o){u32 r=0;for(int i=0;i<4;i++){u32 v=0;int n=0;while(*s>='0'&&*s<='9'&&n<3){v=v*10+*s++-'0';n++;}if(!n||v>255||*s!=(i<3?'.':0))return false;s++;r=r<<8|v;}*o=r;return true;}
const char*net_check(struct hostnet*h,const char*ip,const char*mask,const char*gw){
  if(h->vlan>4094)return "Bitte eine VLAN-Nummer von 1 bis 4094 wählen.";
  if(!h->fixed){h->ip=h->mask=h->gw=0;return 0;}
  if(!ipnum(ip,&h->ip)||!ipnum(mask,&h->mask)||(gw[0]&&!ipnum(gw,&h->gw)))return "Bitte Adressen in der Form 192.168.1.50 eingeben.";
  if(!gw[0])h->gw=0;u32 k=~h->mask,a=h->ip>>24;if(!h->mask||(k&(k+1)))return "Bitte eine Netzmaske wie 255.255.255.0 eingeben.";
  if(!a||a==127||a>=224||(k>1&&(!(h->ip&k)||(h->ip&k)==k)))return "Diese Adresse eignet sich nicht für den Host. Bitte eine andere wählen.";
  return 0;}
static bool ip6num(const char*s,u8*o){                                      // RFC 4291: acht Gruppen, eine Folge von Nullen darf :: heißen
  u16 w[8]={0};int n=0,gap=-1;if(s[0]==':'&&s[1]!=':')return false;if(s[0]==':'){gap=0;s+=2;}
  while(*s){u32 v=0;int d=0;for(;d<4;d++,s++){char c=*s;if(c>='0'&&c<='9')v=v*16+c-'0';else if((c|32)>='a'&&(c|32)<='f')v=v*16+(c|32)-'a'+10;else break;}
    if(!d||n==8)return false;w[n++]=v;if(!*s)break;if(*s++!=':')return false;if(*s==':'){if(gap>=0)return false;gap=n;s++;}else if(!*s)return false;}
  if(gap<0?n!=8:n>7)return false;memset(o,0,16);for(int i=0;i<n;i++)p16(o+(gap>=0&&i>=gap?8-n+i:i)*2,w[i]);return true;}
bool ip6_usable(const u8*a){return a[0]&&a[0]!=0xFF&&!(a[0]==0xFE&&a[1]>=0x80);}   // weder reserviert noch Gruppe noch nur im lokalen Netz gültig
const char*net_check6(struct hostnet*h,const char*s,const char*gw){
  h->plen=0;memset(h->ip6,0,16);memset(h->gw6,0,16);if(h->v6>H6_DHCP)return "Anfrage nicht verstanden.";if(h->v6!=H6_FIXED)return 0;
  char a[40];u32 n=0,p=64;while(s[n]&&s[n]!='/'&&n<39){a[n]=s[n];n++;}a[n]=0;
  if(s[n]=='/'){const char*q=s+n+1;for(p=0;*q>='0'&&*q<='9'&&p<200;q++)p=p*10+*q-'0';if(*q||!p||p>128)n=0;}else if(s[n])n=0;
  if(!n||!ip6num(a,h->ip6))return "Bitte die IPv6-Adresse in der Form fd00::50/64 eingeben.";
  bool z=p<127;for(u32 i=p;i<128;i++)if(h->ip6[i/8]>>(7-i%8)&1)z=false;
  if(z||!ip6_usable(h->ip6))return "Diese IPv6-Adresse eignet sich nicht für den Host. Bitte eine andere wählen.";
  if(gw[0]&&(!ip6num(gw,h->gw6)||(!ip6_usable(h->gw6)&&!ip6_local(h->gw6))||!memcmp(h->gw6,h->ip6,16)))return "Bitte den IPv6-Router in der Form fd00::1 oder fe80::1 eingeben.";
  h->plen=p;return 0;}
// Mehrere Karten: Eine arbeitet, die übrigen stehen bereit. Fällt ihre Leitung aus, übernimmt die nächste mit Verbindung. Adresse und MAC des Hosts bleiben gleich,
// deshalb laufen Verbindungen weiter. Die Switches draußen lernen durch kurze Rundrufe, dass alle Adressen jetzt an einem anderen Anschluss liegen.
static int hello;static u64 hellot;
static void announce(void){u8 f[60]={0};memset(f,0xFF,6);memcpy(f+6,host_mac,6);static const u8 h[10]={0x80,0x35,0,1,8,0,6,4,0,3};memcpy(f+12,h,10);memcpy(f+22,host_mac,6);memcpy(f+32,host_mac,6);
  to_up(by_vlan(hvlan),f,60);for(int i=0;i<MAXVM;i++)if(vm_state(i)==VM_RUN)net_hello(i);}
static void use_nic(struct nic*n){static u8 b[2048];uplink=n;for(int i=0;i<1024&&n->rx(n,b);i++);}      // was sich vorher angesammelt hat, ist veraltet
static void pick(void){
  struct nic*o=0;for(int i=0;i<nnics;i++){struct nic*n=nics[i];n->on=n->link(n);n->was|=n->on;if(n->on&&!o&&n!=uplink)o=n;}
  if(hello&&now_us()>=hellot){hello--;hellot=now_us()+1000000;if(up)announce();}
  static u64 first;if(!first)first=now_us();
  static bool known;                                                        // MAC des Hosts: die der ersten Karte, die Verbindung hatte
  if(!known&&o&&!nics[0]->on&&now_us()<first+6000000)return;                 // nach dem Einschalten braucht manche Karte ein paar Sekunden. Sonst wechselte die Adresse von Start zu Start
  if(o&&!(uplink&&uplink->on)){if(known)kprintf("Netzwerk: %s übernimmt\n",o->name);use_nic(o);if(up){hello=3;hellot=0;return;}}
  if(uplink&&uplink->on){if(!known){known=true;memcpy(host_mac,uplink->mac,6);}if(!up){up=true;restart();hello=1;hellot=now_us()+1000000;}return;}
  if(up){up=false;ip6_restart(H6_OFF);kprintf("Netzwerk: Verbindung getrennt\n");}}
void net_init(void){
  from_store();hvlan=hnet.vlan;rnd_stir(rdtsc());rnd_bytes(host_mac,6);host_mac[0]=2;hq=(u8*)frame_alloc();
  if(nnics){uplink=nics[0];memcpy(host_mac,uplink->mac,6);cs=palloc((sizeof*cs*NC+PAGE-1)/PAGE);
    for(int i=0;i<NC;i+=2){u8*b=(u8*)frame_alloc();if(!b)panic("Kein Speicher für den Webserver");cs[i].buf=b;cs[i+1].buf=b+CBUF;}
    for(int i=0;i<NC;i++){cs[i].tx=palloc(TXB/PAGE);ctls[i]=palloc((tls_size()+PAGE-1)/PAGE);}}
  else kprintf("Netzwerk: keine unterstützte Netzwerkkarte gefunden\n");}
void net_poll(void){static u8 b[2048];if(uplink)for(int i=0;i<256;i++){u32 n=uplink->rx(uplink,b);if(!n)break;if(n>1&&up)sw_in(SW_UP,b,n);}}
bool net_tick(void){                                                        // nur außerhalb laufender VMs
  static u64 nl;u64 t=now_us();bool any=false;if(t>=nl){nl=t+250000;pick();trial_tick(t);}   // Zeit wird unten neu gelesen, sonst wirken frische Verbindungen uralt
  net_poll();while(hqt!=hqh){host_in(hq+hqt%HQ*2048,hql[hqt%HQ]);hqt++;any=true;}
  t=now_us();if(up){dhcp_tick(t);ip6_tick(t);clock_tick(t);syslog_tick(t);mv_tick(t);}any|=nas_tick(t);return tcp_tick(t)||any;}
void net_status(char*o,u32 cap){char a[16];ip_str(host_ip,a);
  snprintf(o,cap,"%s",!nnics?"keine unterstützte Netzwerkkarte":!up?"Kabel nicht verbunden":!host_ip?"Adresse wird angefordert ...":a);}
bool net_num(const char*s,u8*a){u32 ip;if(ipnum(s,&ip)){map4(a,ip);return true;}return ip6num(s,a)&&(ip6_usable(a)||ip6_local(a));}
bool net_ask(int k,u8*srv,bool*v6){                                         // jeder Server kennt A und AAAA, gefragt wird nur nach Adressen, die der Host auch erreichen kann
  static const u8 far[16]={0x20,1};bool a4=host_ip!=0,a6=ip6_src(far)!=0;u32 d=host_ip?!hnet.fixed&&ddns?ddns:hgw:0;
  for(int i=0;;i++){if(!i){if(!d)continue;map4(srv,d);}else{if(!ip6_dns(i-1,srv))return false;if(!ip6_src(srv))continue;}
    if(a4&&!k--){*v6=false;return true;}if(a6&&!k--){*v6=true;return true;}}}
bool net_url(char o[64]){char a[46];if(host_ip){ip_str(host_ip,a);snprintf(o,64,"https://%s",a);return true;}if(ip6_get(0,a)){snprintf(o,64,"https://[%s]",a);return true;}return false;}
