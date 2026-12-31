// USB-Geräte und xHCI-Treiber (ältere Controller: usb2.c), für USB-Tastaturen (HID-Boot-Protokoll) und USB-Speicher (Bulk-Only), direkt an den Anschlüssen oder hinter bis zu fünf Hubs
#include "usb.h"
static struct hc*hcs[16];static int nh;
#define NT 256
static void rinit(struct ring*r){r->t=palloc(1);r->i=0;r->cyc=1;}
static void rinit2(struct ring*r){memset(r->t,0,PAGE);r->i=0;r->cyc=1;}
static u64 rput(struct ring*r,u64 p,u32 c,u32 d){
  struct trb*t=&r->t[r->i];t->a=p;t->b=p>>32;t->c=c;mb();t->d=(d&~1u)|r->cyc;mb();
  if(++r->i==NT-1){struct trb*l=&r->t[r->i];u64 b=(u64)r->t;l->a=b;l->b=b>>32;l->c=0;mb();l->d=6<<10|2|r->cyc|(d&16);mb();r->i=0;r->cyc^=1;}
  return (u64)t;}
static const u8 hid2sc[0x66]={0,0,0,0,0x1E,0x30,0x2E,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1F,0x14,0x16,0x2F,0x11,0x2D,0x15,0x2C,
 2,3,4,5,6,7,8,9,10,11,0x1C,1,0x0E,0x0F,0x39,0x0C,0x0D,0x1A,0x1B,0x2B,0x2B,0x27,0x28,0x29,0x33,0x34,0x35,0x3A,
 0x3B,0x3C,0x3D,0x3E,0x3F,0x40,0x41,0x42,0x43,0x44,0x57,0x58,0,0,0,0x80|0x52,0x80|0x47,0x80|0x49,0x80|0x53,0x80|0x4F,0x80|0x51,0x80|0x4D,0x80|0x4B,0x80|0x50,0x80|0x48,
 0,0x80|0x35,0x37,0x4A,0x4E,0x80|0x1C,0x4F,0x50,0x51,0x4B,0x4C,0x4D,0x47,0x48,0x49,0x52,0x53,0x56,0};
static void emit(u8 h,bool up){if(h<0x66&&hid2sc[h])input_scancode(hid2sc[h]&0x7F,hid2sc[h]>>7,up);}
static void report(struct kbd*k){
  static const u8 ms[8]={0x1D,0x2A,0x38,0,0x1D,0x36,0x38,0};u8*r=k->rep;
  for(int i=0;i<8;i++)if((r[0]^k->prev[0])>>i&1&&ms[i])input_scancode(ms[i],i==6||i==4,!(r[0]>>i&1));
  if(r[2]==1)return;                          // zu viele Tasten gleichzeitig
  for(int i=2;i<8;i++){u8 c=r[i];if(!c)continue;bool o=false;for(int j=2;j<8;j++)o|=k->prev[j]==c;if(!o){emit(c,false);k->rk=c;k->rt=now_us()+450000;}}
  bool held=false;for(int i=2;i<8;i++)held|=r[i]==k->rk;if(!held)k->rk=0;
  memcpy(k->prev,r,8);}
static void arm(struct hc*h,struct kbd*k){k->armed=true;if(h->o){h->o->arm(h,k);return;}rput(&k->in,(u64)k->rep,MIN(k->mps,8),1<<10|1<<5|1<<2);mw32(h->db+k->slot*4,k->dci);}
static void intr(struct hc*h,struct kbd*k,bool ok){                         // Antwort auf eine Abfrage
  k->armed=false;if(!ok)k->lost=true;                                        // ports() meldet das Gerät ab und versucht es neu
  else if(k->hub){k->chg|=k->rep[0]|(k->mps>1?k->rep[1]<<8:0);if(!k->chg)arm(h,k);}else{report(k);arm(h,k);}}
static void events(struct hc*h){
  if(h->o){for(int i=0;i<ND;i++){struct kbd*k=&h->k[i];int r;if(k->on&&k->armed&&!k->lost&&(r=h->o->done(h,k)))intr(h,k,r>0);}return;}
  for(;;){struct trb*e=&h->ev[h->ei];barrier();if((*(volatile u32*)&e->d&1)!=h->ec)return;
    struct trb t=*e;if(++h->ei==NT){h->ei=0;h->ec^=1;}
    mw64(h->rt+0x38,(u64)&h->ev[h->ei]|8);
    int ty=t.d>>10&63,cc=t.c>>24;u64 p=t.a|(u64)t.b<<32;
    if((ty==32||ty==33)&&p==h->waitp){h->got=t;h->have=true;continue;}
    if(ty==32&&cc!=1&&cc!=13&&h->waitp&&(t.d>>24)==h->ws&&(t.d>>16&31)==h->wd){h->got=t;h->have=true;continue;}
    if(ty==32)for(int i=0;i<ND;i++){struct kbd*k=&h->k[i];if(k->on&&!k->stor&&k->slot==(int)(t.d>>24)&&k->dci==(int)(t.d>>16&31))intr(h,k,cc==1||cc==13);}
  }}
static int wait(struct hc*h,u64 p){h->waitp=p;u64 e=now_us()+(h->tmo?h->tmo:1000000);while(!h->have&&now_us()<e)events(h);
  bool ok=h->have;h->waitp=0;h->have=false;return ok?(int)(h->got.c>>24):-1;}
static int cmd(struct hc*h,u64 p,u32 c,u32 d){h->have=false;h->waitp=(u64)&h->cmd.t[h->cmd.i];u64 a=rput(&h->cmd,p,c,d);mw32(h->db,0);return wait(h,a);}
static int ctrl(struct hc*,struct kbd*,u8,u8,u16,u16,u16,void*);
static void unhalt(struct hc*h,struct kbd*k,int dc,struct ring*r,int c){       // angehaltenen Endpunkt wieder freigeben, c<0: keine Antwort
  if(c<0)cmd(h,0,0,15<<10|k->slot<<24|dc<<16);else cmd(h,0,0,14<<10|k->slot<<24|dc<<16);
  if(dc>1)ctrl(h,k,2,1,0,(dc/2)|(dc&1?0x80:0),0,0);rinit2(r);cmd(h,(u64)r->t|1,0,16<<10|k->slot<<24|dc<<16);}
static int ctrl(struct hc*h,struct kbd*k,u8 rt,u8 rq,u16 v,u16 ix,u16 len,void*buf){
  if(h->o)return u2_ctrl(h,k,rt,rq,v,ix,len,buf);h->have=false;bool in=rt>>7;
  rput(&k->ep0,rt|rq<<8|(u32)v<<16|(u64)(ix|(u32)len<<16)<<32,8,2<<10|1<<6|(len?(in?3:2)<<16:0));
  if(len)rput(&k->ep0,(u64)buf,len,3<<10|(in?1<<16:0));
  h->waitp=(u64)&k->ep0.t[k->ep0.i];u64 a=rput(&k->ep0,0,0,4<<10|1<<5|((len&&in)?0:1<<16));
  h->ws=k->slot;h->wd=1;mw32(h->db+k->slot*4,1);int c=wait(h,a);if(c==1||c==13)return 0;unhalt(h,k,1,&k->ep0,c);return -1;}
// ---- USB-Speicher: Bulk-Only-Transport
static int bulk(struct kbd*k,bool in,void*d,u32 n){struct hc*h=k->h;if(h->o)return u2_bulk(h,k,in,d,n);struct ring*r=in?&k->in:&k->out;h->have=false;
  h->ws=k->slot;h->wd=in?k->dci:k->dco;h->waitp=(u64)&r->t[r->i];u64 a=rput(r,(u64)d,n,1<<10|1<<5|(in?1<<2:0));mw32(h->db+k->slot*4,h->wd);h->tmo=15000000;int c=wait(h,a);h->tmo=0;
  if(c==1||c==13)return 0;
  unhalt(h,k,in?k->dci:k->dco,r,c);return -1;}
static bool u_cmd(struct blk*b,const u8*q,int ql,void*d,u32 len,bool w){struct kbd*k=b->priv;if(b->gone||!k->on)return false;
  u32*c=(u32*)k->xb,*s=(u32*)(k->xb+64);memset(c,0,128);c[0]=0x43425355;c[1]=++k->tag;c[2]=len;k->xb[12]=w?0:0x80;k->xb[14]=ql;memcpy(k->xb+15,q,ql);
  if(bulk(k,false,c,31))return false;
  if(len)bulk(k,!w,d,len);
  if(bulk(k,true,s,13)&&bulk(k,true,s,13)){ctrl(k->h,k,0x21,0xFF,0,k->rk,0,0);return false;}
  bool ok=s[0]==0x53425355&&s[1]==k->tag&&k->xb[76]==0;
  if(!ok&&q[0]!=3){static u8 sn[32] __attribute__((aligned(32)));static const u8 rs[16]={3,0,0,0,18};u_cmd(b,rs,6,sn,18,false);}
  return ok;}
static bool u_rw(struct blk*b,u64 l,u32 n,void*d,bool w){return scsi_rw(b,l,n,d,w,u_cmd);}
static bool u_fl(struct blk*b){(void)b;return true;}static void u_ref(struct blk*b){scsi_cap(b,u_cmd);}
static void storage(struct kbd*k){
  struct blk*b=0;for(int i=0;i<nblks;i++)if(blks[i]->kind==BK_USB&&blks[i]->gone){b=blks[i];break;}bool nw=!b;if(nw)b=palloc(1);if(nw&&nblks==16)return;
  memset(b,0,sizeof*b);b->bus="USB";b->kind=BK_USB;b->priv=k;b->rw=u_rw;b->flush=u_fl;b->refresh=u_ref;b->maxsect=64;b->ssize=512;b->port=k->port+1;k->b=b;
  static u8 iq[64] __attribute__((aligned(64)));static const u8 inq[16]={0x12,0,0,0,36};memset(iq,0,64);
  strlcpy(b->model,"USB-Speicher",41);if(u_cmd(b,inq,6,iq,36,false)){int n=0;for(int i=8;i<32;i++){u8 c=iq[i];if(c<32||c>126)c=' ';if(c==' '&&(!n||b->model[n-1]==' '))continue;b->model[n++]=c;}b->model[n]=0;}
  u_ref(b);if(nw)blk_add(b);else kprintf("USB-Speicher %s wieder verbunden\n",b->model);}
// ---- Geräte und Hubs
static const char*where(struct kbd*k){static char t[24];int n=snprintf(t,sizeof t,"%d",k->port+1);for(u32 r=k->route;r;r>>=4)n+=snprintf(t+n,sizeof t-n,".%u",r&15);return t;}
static void off(struct hc*h,struct kbd*k){if(h->o){u2_close(h,k);return;}cmd(h,0,0,10<<10|k->slot<<24);h->dcbaa[k->slot]=0;}
static void drop(struct hc*h,struct kbd*k){                                // Gerät abmelden, vorher alles, was daran hängt
  for(int i=0;i<ND;i++)if(h->k[i].on&&h->k[i].up==k)drop(h,&h->k[i]);
  if(k->b)k->b->gone=true;else if(!k->hub){memset(k->rep,0,8);report(k);}      // gehaltene Umschalttasten loslassen
  k->on=false;off(h,k);}
static void hub_scan(struct hc*h,struct kbd*k,bool first);
static int enumerate(struct hc*h,int port,int spd,struct kbd*up,int upp){    // 0: eingerichtet oder nicht verwendbar, -1: Fehler bei der Übertragung
  struct kbd*k=0;for(int i=0;i<ND;i++)if(!h->k[i].on){k=&h->k[i];break;}if(!k){kprintf("USB: mehr als %d Geräte werden nicht verwaltet\n",ND);return 0;}
  u8*pg=k->pg?k->pg:palloc(8);memset(k,0,sizeof*k);memset(pg,0,8*PAGE);k->pg=pg;k->port=port;k->h=h;k->spd=spd;k->up=up;k->upp=upp;k->born=now_us();
  if(up){k->depth=up->depth+1;k->route=up->route|(u32)upp<<4*up->depth;if(spd<3){if(up->spd==3){k->tts=up->slot;k->ttp=upp;}else{k->tts=up->tts;k->ttp=up->ttp;}}}
  if(!h->o){if(cmd(h,0,0,9<<10)!=1)return -1;k->slot=h->got.d>>24;}
  u8*ic=pg,*oc=pg+2*PAGE,*b=pg+3*PAGE;if(!h->o)h->dcbaa[k->slot]=(u64)oc;k->ep0.t=(void*)(pg+4*PAGE);k->in.t=(void*)(pg+5*PAGE);k->out.t=(void*)(pg+6*PAGE);k->ep0.cyc=k->in.cyc=k->out.cyc=1;k->rep=k->xb=pg+7*PAGE;
  u32*in=(u32*)ic,*sl=(u32*)(ic+h->cs),*e0=(u32*)(ic+2*h->cs);
  if(h->o){if(!u2_open(h,k))goto bad;goto da;}
  int mps=spd==3?64:spd>=4?512:8;
  in[1]=3;sl[0]=1<<27|spd<<20|k->route;sl[1]=(port+1)<<16;sl[2]=k->ttp<<8|k->tts;
  e0[1]=3<<1|4<<3|mps<<16;e0[2]=(u32)(u64)k->ep0.t|1;e0[3]=(u64)k->ep0.t>>32;e0[4]=8;
  if(cmd(h,(u64)ic,0,11<<10|k->slot<<24)!=1)goto bad;
  udelay(5000);
da:if(ctrl(h,k,0x80,6,0x100,0,8,b))goto bad;
  if(spd==1&&b[7]!=8){if(b[7]!=16&&b[7]!=32&&b[7]!=64)goto bad;if(h->o)u2_mps(h,k,b[7]);else{in[0]=0;in[1]=2;e0[1]=3<<1|4<<3|b[7]<<16;cmd(h,(u64)ic,0,13<<10|k->slot<<24);}}
  if(ctrl(h,k,0x80,6,0x200,0,9,b))goto bad;
  u16 tl=MIN(*(u16*)(b+2),1024);if(ctrl(h,k,0x80,6,0x200,0,tl,b))goto bad;
  int ifn=-1,ep=0,iv=0;bool kb=false,hb=false;int si=-1,bi=0,bo=0,mi=0,mo=0;bool ms=false;
  for(int i=0;i+2<=tl&&b[i]>1&&i+b[i]<=tl;i+=b[i]){
    if(b[i+1]==4&&b[i]>=9){if(ep)break;hb=b[i+5]==9;kb=hb||(b[i+5]==3&&b[i+7]==1);if(kb)ifn=b[i+2];ms=b[i+5]==8&&b[i+6]==6&&b[i+7]==0x50&&!b[i+3]&&si<0;if(ms)si=b[i+2];}
    if(b[i+1]!=5||b[i]<7)continue;int m=*(u16*)(b+i+4)&0x7FF;
    if(ms&&(b[i+3]&3)==2){if(b[i+2]&0x80){bi=b[i+2]&15;mi=m;}else{bo=b[i+2]&15;mo=m;}}
    if(kb&&!ep&&(b[i+2]&0x80)&&(b[i+3]&3)==3&&m){ep=b[i+2]&15;k->mps=m;iv=b[i+6];}}
  if(!ep&&bi&&bo&&mi&&mo){                       // Speichergerät
    if(ctrl(h,k,0,9,b[5],0,0,0))goto bad;
    k->stor=true;k->rk=si;k->dci=bi*2+1;k->dco=bo*2;if(h->o){k->mi=mi;k->mo=mo;u2_conf(h,k);goto sp;}
    memset(ic,0,2*PAGE);in[1]=1|1u<<k->dci|1u<<k->dco;memcpy(sl,oc,h->cs);sl[0]=(sl[0]&0x07FFFFFF)|MAX(k->dci,k->dco)<<27;sl[3]=0;
    u32*e=(u32*)(ic+(k->dci+1)*h->cs);e[1]=3<<1|6<<3|mi<<16;e[2]=(u32)(u64)k->in.t|1;e[3]=(u64)k->in.t>>32;e[4]=1024;
    e=(u32*)(ic+(k->dco+1)*h->cs);e[1]=3<<1|2<<3|mo<<16;e[2]=(u32)(u64)k->out.t|1;e[3]=(u64)k->out.t>>32;e[4]=1024;
    if(cmd(h,(u64)ic,0,12<<10|k->slot<<24)!=1)goto bad;
    sp:k->on=true;storage(k);return 0;}
  if(!ep||(hb&&k->depth>=5)){if(hb)kprintf("USB: Hub an Anschluss %s liegt zu tief\n",where(k));off(h,k);return 0;}      // anderes Gerät
  if(ctrl(h,k,0,9,b[5],0,0,0))goto bad;
  int tt=0,good=0;
  if(hb){                                        // Hub: Beschreibung lesen, danach die Anschlüsse einschalten
    if(ctrl(h,k,0xA0,6,spd>=4?0x2A00:0x2900,0,spd>=4?12:8,b)||b[0]<7||!b[2])goto bad;
    k->hub=true;k->np=MIN(b[2],15);tt=b[3]>>5&3;good=b[5]*2;if(spd>=4&&ctrl(h,k,0x20,12,k->depth,0,0,0))goto bad;}
  else{ctrl(h,k,0x21,11,0,ifn,0,0);ctrl(h,k,0x21,10,0,ifn,0,0);}
  if(spd>=3)iv=MAX(iv,1)-1;else{int l=0;while(iv>>(l+1))l++;iv=l+3;}
  k->dci=ep*2+1;if(h->o){u2_conf(h,k);goto ab;}
  memset(ic,0,2*PAGE);in[1]=1|1u<<k->dci;memcpy(sl,oc,h->cs);sl[0]=(sl[0]&0x07FFFFFF)|k->dci<<27;sl[3]=0;if(hb){sl[0]|=1<<26;sl[1]=(sl[1]&0xFFFFFF)|k->np<<24;if(spd==3)sl[2]|=tt<<16;}
  u32*e=(u32*)(ic+(k->dci+1)*h->cs);e[0]=MIN(iv,15)<<16;e[1]=3<<1|7<<3|k->mps<<16;e[2]=(u32)(u64)k->in.t|1;e[3]=(u64)k->in.t>>32;e[4]=MIN(k->mps,8)|k->mps<<16;
  if(cmd(h,(u64)ic,0,12<<10|k->slot<<24)!=1)goto bad;
ab:k->on=true;
  if(!hb){arm(h,k);kprintf("USB: Tastatur an Anschluss %s\n",where(k));return 0;}
  kprintf("USB: Hub mit %d Anschlüssen an Anschluss %s\n",k->np,where(k));
  for(int i=1;i<=k->np;i++)ctrl(h,k,0x23,3,8,i,0,0);
  udelay(MAX(good,150)*1000);hub_scan(h,k,true);arm(h,k);return 0;
bad:off(h,k);return -1;}
static bool pstat(struct hc*h,struct kbd*k,int p,u16*o){                     // Zustand eines Anschlusses am Hub: o[0] jetzt, o[1] Änderungen, die damit quittiert sind
  u16*b=(u16*)(k->pg+3*PAGE);b[0]=b[1]=0;if(ctrl(h,k,0xA3,0,0,p,4,b))return false;o[0]=b[0];o[1]=b[1];
  static const u8 f[8]={16,17,18,19,20,29,25,26};for(int i=0;i<8;i++)if(o[1]>>i&1)ctrl(h,k,0x23,1,f[i],p,0,0);return true;}
static void hub_scan(struct hc*h,struct kbd*k,bool first){
  u32 chg=first?~0u:k->chg;k->chg=0;bool ss=k->spd>=4;
  if(chg&1&&!first){u16*b=(u16*)(k->pg+3*PAGE);b[1]=0;if(!ctrl(h,k,0xA0,0,0,0,4,b))for(int i=0;i<2;i++)if(b[1]>>i&1)ctrl(h,k,0x20,1,i,0,0,0);}
  for(int p=1;p<=k->np&&!k->lost;p++){if(!(chg>>p&1))continue;u16 s[2],m=1u<<p;
    if(!pstat(h,k,p,s)){k->lost=true;return;}
    if(!(s[0]&1)||s[1]&1){for(int i=0;i<ND;i++)if(h->k[i].on&&h->k[i].up==k&&h->k[i].upp==p)drop(h,&h->k[i]);k->seen&=~m;k->tries[p]=0;}
    if(s[1]&8&&!(s[0]&8))ctrl(h,k,0x23,3,8,p,0,0);                         // nach einer Überlast wieder einschalten
    if(!(s[0]&1)){k->late&=~m;continue;}if(k->seen&m)continue;
    if(!first&&!(k->late&m)){k->late|=m;k->chg|=m;continue;}               // Stecker erst zur Ruhe kommen lassen
    k->late&=~m;k->seen|=m;
    if(!ss||!(s[0]&2)){if(ctrl(h,k,0x23,3,4,p,0,0)){k->lost=true;return;}u64 e=now_us()+800000;do{udelay(5000);if(!pstat(h,k,p,s)){k->lost=true;return;}}while(!(s[1]&16)&&now_us()<e);udelay(20000);}
    if(!(s[0]&1)||s[1]&1){k->seen&=~m;k->chg|=m;continue;}
    if(!(s[0]&2)||enumerate(h,k->port,ss?k->spd:s[0]&0x200?2:s[0]&0x400?3:1,k,p))if(k->tries[p]++<3){k->seen&=~m;k->chg|=m;}}}
static void ports(struct hc*h){
  for(int i=0;i<ND;i++){struct kbd*k=&h->k[i],*u=k->up;if(!k->on||!k->lost)continue;        // Übertragungsfehler: abmelden und neu versuchen, höchstens viermal kurz nacheinander
    int p=k->port;u8*t=u?&u->tries[k->upp]:&h->tries[p];if(now_us()-k->born>60000000)*t=0;kprintf("USB: Gerät an Anschluss %s antwortet nicht\n",where(k));drop(h,k);
    if((*t)++<4){if(u){u->seen&=~(1u<<k->upp);u->chg|=1u<<k->upp;}else h->pdone[p]=0;}}
  if(h->o)for(int p=0;p<h->ports;p++){int s=h->o->st(h,p);
    if(h->pdone[p]&&s!=1){h->pdone[p]=0;h->tries[p]=0;for(int i=0;i<ND;i++)if(h->k[i].on&&!h->k[i].up&&h->k[i].port==p)drop(h,&h->k[i]);}
    if(!(s&1)||h->pdone[p])continue;h->pdone[p]=1;s=h->o->rst(h,p);if(s&&enumerate(h,p,s,0,0)&&h->tries[p]++<3)h->pdone[p]=0;}
  else for(int p=0;p<h->ports;p++){u64 pr=h->op+0x400+p*16;u32 s=mr32(pr);
    if(h->pdone[p]&&(!(s&1)||s&1<<17)){h->pdone[p]=0;h->tries[p]=0;for(int i=0;i<ND;i++)if(h->k[i].on&&!h->k[i].up&&h->k[i].port==p)drop(h,&h->k[i]);}
    if(!(s&1)||h->pdone[p])continue;h->pdone[p]=1;
    if(!(s&2)){mw32(pr,(s&0x0E00C3E0)|0x10);if(!WAIT(mr32(pr)&(1<<21),500)){mw32(pr,(mr32(pr)&0x0E00C3E0)|0xFE0000);continue;}}                                 // Port-Reset
    mw32(pr,(mr32(pr)&0x0E00C3E0)|0xFE0000);udelay(20000);s=mr32(pr);if(!(s&2))continue;
    if(enumerate(h,p,s>>10&15,0,0)&&h->tries[p]++<3)h->pdone[p]=0;}
  for(int i=0;i<ND;i++){struct kbd*k=&h->k[i];if(k->on&&k->hub&&k->chg&&!k->lost){hub_scan(h,k,false);if(k->on&&!k->lost&&!k->chg&&!k->armed)arm(h,k);}}}
static struct pcidev old[16];static int nold;
void xhci_probe(struct pcidev*d){
  if(d->cls!=0x0C0330){if(nold<16)old[nold++]=*d;return;}
  if(nh==4||strstr(boot.cmdline,"nousb"))return;
  pci_enable(d);u64 c=pci_bar(d,0);if(!c)return;map_phys(c,0x10000,MAP_UC);
  u32 hs1=mr32(c+4),hs2=mr32(c+8),hcc=mr32(c+16);
  for(u32 x=(hcc>>16)*4;x;){u64 a=c+x;u32 v=mr32(a);if((v&255)==1){mw32(a,v|1<<24);WAIT(!(mr32(a)>>16&1),1000);mw32(a+4,(mr32(a+4)&0x1F1FEE)|0xE0000000);}u32 n=v>>8&255;if(!n)break;x+=n*4;}
  struct hc*h=palloc((sizeof(struct hc)+PAGE-1)/PAGE);h->op=c+(mr32(c)&255);h->rt=c+(mr32(c+24)&~31u);h->db=c+(mr32(c+20)&~3u);h->ports=hs1>>24;h->cs=hcc&4?64:32;
  mw32(h->op,mr32(h->op)&~1u);WAIT(mr32(h->op+4)&1,100);
  mw32(h->op,2);udelay(1000);if(!WAIT(!(mr32(h->op)&2)&&!(mr32(h->op+4)>>11&1),1000)){kprintf("USB: Controller antwortet nicht\n");return;}
  mw32(h->op+0x38,hs1&255);h->dcbaa=palloc(1);
  u32 sp=(hs2>>21&31)<<5|hs2>>27;if(sp){u64*a=palloc((sp*8+PAGE-1)/PAGE);for(u32 i=0;i<sp;i++)a[i]=(u64)palloc(1);h->dcbaa[0]=(u64)a;}
  mw64(h->op+0x30,(u64)h->dcbaa);rinit(&h->cmd);mw64(h->op+0x18,(u64)h->cmd.t|1);
  h->ev=palloc(1);h->ec=1;u64*st=palloc(1);st[0]=(u64)h->ev;st[1]=NT;
  mw32(h->rt+0x28,1);mw64(h->rt+0x38,(u64)h->ev|8);mw64(h->rt+0x30,(u64)st);
  mw32(h->op,1);WAIT(!(mr32(h->op+4)&1),100);
  for(int p=0;p<h->ports;p++){u64 r=h->op+0x400+p*16;if(!(mr32(r)>>9&1))mw32(r,0x200);}
  udelay(150000);kprintf("USB: xHCI-Controller mit %d Anschlüssen\n",h->ports);
  hcs[nh++]=h;ports(h);}
void usb_start(void){                                                        // ältere Controller, zuerst EHCI: Er gibt langsame Geräte an seine Begleiter ab
  if(strstr(boot.cmdline,"nousb"))return;
  for(int r=0;r<2;r++){int a=nh;for(int i=0;i<nold&&nh<16;i++){struct pcidev*d=&old[i];int t=d->cls&255;if((t==0x20)!=!r)continue;
      struct hc*h=t==0x20?ehci_new(d):t==0x10?ohci_new(d):t==0?uhci_new(d):0;if(h)hcs[nh++]=h;}
    if(nh>a)udelay(150000);for(int i=a;i<nh;i++)ports(hcs[i]);}}
void xhci_poll(void){
  for(int n=0;n<nh;n++){struct hc*h=hcs[n];events(h);u64 t=now_us();
    for(int i=0;i<ND;i++){struct kbd*k=&h->k[i];if(k->on&&!k->stor&&k->rk&&t>k->rt){emit(k->rk,false);k->rt=t+35000;}}
    if(t>h->next){h->next=t+500000;ports(h);}}}
