// Ältere USB-Controller: EHCI (USB 2), UHCI und OHCI (USB 1.1). Geräte, Hubs und Speicher verwaltet xhci.c, hier stehen nur die Übertragungen.
// Alle Übertragungen außer den Abfragen von Tastaturen und Hubs laufen einzeln und werden abgewartet. Abgefragt wird alle 8 ms.
#include "usb.h"
#define EP(k,e) ((k)->pg+(4+(e))*PAGE)              // je Endpunkt eine Seite: vorn der Kopf, dahinter die Übertragungen
#define DEP(k,e) ((e)==0?0:(e)==1?(k)->dci>>1:(k)->dco>>1)
#define P32(p) ((u32)(u64)(p))
static int emps(struct kbd*k,int e){return e==0?k->mp0:!k->stor?k->mps:e==1?k->mi:k->mo;}
// ---- Gemeinsames
bool u2_open(struct hc*h,struct kbd*k){                       // Gerät am frisch zurückgesetzten Anschluss: Adresse vergeben
  for(bool u=true;u;){u=false;h->la=h->la%127+1;for(int i=0;i<ND;i++)u|=h->k[i].on&&h->k[i].slot==h->la;}
  k->slot=h->la;k->adr=0;k->mp0=k->spd==3?64:8;u8*b=k->pg+3*PAGE;(void)b;
  h->o->ep(h,k,0,true);if(u2_ctrl(h,k,0,5,k->slot,0,0,0))return false;udelay(5000);
  h->o->ep(h,k,0,false);k->adr=k->slot;h->o->ep(h,k,0,true);return true;}
void u2_mps(struct hc*h,struct kbd*k,int m){h->o->ep(h,k,0,false);k->mp0=m;h->o->ep(h,k,0,true);}
void u2_conf(struct hc*h,struct kbd*k){k->tgi=k->tgo=0;h->o->ep(h,k,1,true);if(k->stor)h->o->ep(h,k,2,true);}
void u2_close(struct hc*h,struct kbd*k){for(int e=2;e>=0;e--)if(k->eps>>e&1)h->o->ep(h,k,e,false);}
int u2_ctrl(struct hc*h,struct kbd*k,u8 rt,u8 rq,u16 v,u16 ix,u16 len,void*buf){
  u8*s=k->pg+3*PAGE+2048;s[0]=rt;s[1]=rq;s[2]=v;s[3]=v>>8;s[4]=ix;s[5]=ix>>8;s[6]=len;s[7]=len>>8;return h->o->ctrl(h,k,s,len,buf);}
int u2_bulk(struct hc*h,struct kbd*k,bool in,void*d,u32 n){
  if(!h->o->bulk(h,k,in,d,n))return 0;
  int e=in?1:2;h->o->ep(h,k,e,false);u2_ctrl(h,k,2,1,0,DEP(k,e)|(in?0x80:0),0,0);if(in)k->tgi=0;else k->tgo=0;h->o->ep(h,k,e,true);return -1;}
static struct hc*neu(const struct uops*o,u64 r,int ports){struct hc*h=palloc((sizeof(struct hc)+PAGE-1)/PAGE);h->o=o;h->op=r;h->ports=ports;h->sk=palloc(1);kprintf("USB: %s-Controller mit %d Anschlüssen\n",o->nm,ports);return h;}
// ---- EHCI
struct qtd{u32 next,alt,tok,buf[5],ext[5],pad[3];};
struct qh{u32 link,c1,c2,cur;struct qtd o;};
#define TOK(n,pid,dt) ((u32)(dt)<<31|(u32)(n)<<16|3<<10|(pid)<<8|0x80)
#define NQT 32                                                // Ring je Endpunkt: Am Ende steht immer eine stillgelegte Übertragung, an der der Kopf wartet.
#define QT(k,e,i) ((volatile struct qtd*)(EP(k,e)+128)+(i)%NQT)  // Den Kopf selbst ändert nur der Controller, denn er schreibt ihn auch nach dem Ende einer Übertragung noch
#define QI(k,e) (*(u32*)(EP(k,e)+4092))
static void e_unlink(struct hc*h,struct qh*q,struct qh*p){     // p: Anfang der Liste
  while((p->link&~31u)!=P32(q)){p=(void*)(u64)(p->link&~31u);if(p->link&1||p==(void*)h->sk)return;}
  p->link=q->link;mb();}
static void e_ep(struct hc*h,struct kbd*k,int e,bool on){
  struct qh*q=(void*)EP(k,e);bool pr=e==1&&!k->stor;struct qh*s=(void*)(h->sk+(pr?128*(1+k->slot%8):0));
  if(!on){k->eps&=~(1<<e);e_unlink(h,q,s);
    if(pr){u32 f=mr32(h->op+12)>>3;WAIT((mr32(h->op+12)>>3)-f>=2,20);}
    else{mw32(h->op+4,32);mw32(h->op,mr32(h->op)|64);WAIT(mr32(h->op+4)&32,200);mw32(h->op+4,32);}
    return;}
  bool hs=k->spd==3;memset(q,0,PAGE);QT(k,e,0)->next=QT(k,e,0)->alt=1;
  q->c1=k->adr|DEP(k,e)<<8|(hs?2:k->spd==2?1:0)<<12|(e?0:1<<14)|emps(k,e)<<16|(!hs&&!e?1<<27:0)|(hs&&!pr?4u<<28:0);
  q->c2=(pr?hs?1:0x1C01:0)|(hs?0:(u32)k->tts<<16|(u32)k->ttp<<23)|1u<<30;
  q->o.next=P32(QT(k,e,0));q->o.alt=1;q->link=s->link;mb();s->link=P32(q)|2;mb();k->eps|=1<<e;}
static void e_fill(struct kbd*k,int e,int i,int n,int j,int pid,int dt,void*d,u32 len){     // Übertragung j von n ab Platz i
  volatile struct qtd*t=QT(k,e,i+j);u32 a=P32(d);for(int x=0;x<5;x++){t->buf[x]=len?x?(a&~4095u)+x*4096:a:0;t->ext[x]=0;}
  t->next=P32(QT(k,e,i+j+1));t->alt=P32(QT(k,e,!e&&j<n-1?i+n-1:i+n));if(j)t->tok=TOK(len,pid,dt);
  else{volatile struct qtd*l=QT(k,e,i+n);l->tok=0;l->next=l->alt=1;*(u32*)(EP(k,e)+4088)=TOK(len,pid,dt);}}
static void e_go(struct kbd*k,int e,int n){int i=QI(k,e);mb();QT(k,e,i)->tok=*(u32*)(EP(k,e)+4088);mb();QI(k,e)=(i+n)%NQT;}
static int e_run(struct hc*h,struct kbd*k,int e,int n,u64 ms){
  int f=QI(k,e);e_go(k,e,n);u64 end=now_us()+ms*1000;
  for(int i=0;i<n;){u32 v=QT(k,e,f+i)->tok;
    if(v&0x80){if(now_us()>end)break;if(mr32(h->op+4)&32)mw32(h->op+4,32);cpu_relax();continue;}
    if(v&0x40)break;
    if(v>>16&0x7FFF){if(e)return 0;if(i<n-1){i=n-1;continue;}}
    if(++i==n)return 0;}
  if(!e){h->o->ep(h,k,0,false);h->o->ep(h,k,0,true);}          // u2_bulk macht das für die anderen
  if(k->spd<3&&k->tts)for(int i=0;i<ND;i++)if(h->k[i].on&&h->k[i].slot==k->tts&&h->k[i].spd==3)u2_ctrl(h,&h->k[i],0x23,8,DEP(k,e)|k->adr<<4|(e?2:0)<<11|(e==1?1<<15:0),1,0,0);   // Puffer des Übersetzers leeren
  return -1;}
static int e_ctrl(struct hc*h,struct kbd*k,u8*s,u16 len,void*d){
  int i=QI(k,0),n=len?3:2,j=0;bool in=s[0]>>7;e_fill(k,0,i,n,j++,2,0,s,8);if(len)e_fill(k,0,i,n,j++,in,1,d,len);e_fill(k,0,i,n,j,!(in&&len),1,0,0);return e_run(h,k,0,n,1000);}
static int e_bulk(struct hc*h,struct kbd*k,bool in,void*d,u32 len){
  int e=in?1:2,i=QI(k,e),n=len?(len+16383)/16384:1;for(int j=0;j<n;j++,d=(u8*)d+16384,len-=MIN(len,16384u))e_fill(k,e,i,n,j,in,0,d,MIN(len,16384u));
  return e_run(h,k,e,n,15000);}
static void e_arm(struct hc*h,struct kbd*k){k->ivl=QI(k,1);e_fill(k,1,k->ivl,1,0,1,0,k->rep,MIN(k->mps,8));e_go(k,1,1);}
static int e_done(struct hc*h,struct kbd*k){u32 v=QT(k,1,k->ivl)->tok;return v&0x80?0:v&0x40?-1:1;}
#define EPO(h,p) ((h)->op+0x44+(p)*4)
static int e_st(struct hc*h,int p){u32 s=mr32(EPO(h,p));return s&1<<13?0:s&3;}
static int e_rst(struct hc*h,int p){
  u64 r=EPO(h,p);u32 s=mr32(r);mw32(r,s);s&=~0x2Au;
  if((s>>10&3)!=1||s&4){                                       // K-Zustand: ein langsames Gerät, das der Begleiter übernimmt
    mw32(r,(s&~4u)|256);udelay(50000);mw32(r,mr32(r)&~0x12Au);WAIT(!(mr32(r)&256),20);udelay(2000);s=mr32(r)&~0x2Au;
    if(!(s&1))return 0;if(s&4)return 3;}
  if(h->ncc)mw32(r,s|1<<13);else kprintf("USB: Gerät an Anschluss %d ist zu langsam für diesen Controller\n",p+1);
  return 0;}
static const struct uops eops={"EHCI",e_st,e_rst,e_ep,e_ctrl,e_bulk,e_arm,e_done};
struct hc*ehci_new(struct pcidev*d){
  pci_enable(d);u64 c=pci_bar(d,0);if(!c)return 0;map_phys(c,0x1000,MAP_UC);
  u32 hs=mr32(c+4),hcc=mr32(c+8);u64 op=c+(mr32(c)&255);
  for(int x=hcc>>8&255,n=0;x>=0x40&&n<8;n++){u32 v=pci_r32(d,x);if((v&255)==1){pci_w32(d,x,v|1<<24);WAIT(!(pci_r32(d,x)>>16&1),1000);pci_w32(d,x+4,0xE0000000);}x=v>>8&255;}
  mw32(op,mr32(op)&~0x31u);WAIT(mr32(op+4)&4096,20);mw32(op,2);if(!WAIT(!(mr32(op)&2),500)){kprintf("USB: EHCI-Controller antwortet nicht\n");return 0;}
  struct hc*h=neu(&eops,op,MIN(hs&15,15u));h->ncc=hs>>12&15;
  for(int i=0;i<9;i++){struct qh*q=(void*)(h->sk+128*i);q->c1=i?0:1<<15;q->c2=(i?1:0)|1u<<30;q->o.next=q->o.alt=1;q->o.tok=0x40;q->link=i?1:P32(q)|2;}
  u32*fl=palloc(1);for(int i=0;i<1024;i++)fl[i]=P32(h->sk+128*(1+i%8))|2;
  if(hcc&1)mw32(op+16,0);mw32(op+8,0);mw32(op+12,0);mw32(op+20,P32(fl));mw32(op+24,P32(h->sk));mb();
  mw32(op,8<<16|0x31);WAIT(!(mr32(op+4)&4096),20);mw32(op+64,1);mr32(op+64);
  if(hs&16)for(int p=0;p<h->ports;p++)mw32(EPO(h,p),(mr32(EPO(h,p))&~0x2Au)|1<<12);
  return h;}
// ---- UHCI
struct utd{u32 link,st,tok,buf;};struct uqh{u32 link,el,pad[2];};
#define NUT 1024
#define USK(h,i) ((struct uqh*)((h)->sk+16*(i)))              // 0: Steuerung und Speicher, 1..8: Abfragen
static void n_td(struct utd*t,struct kbd*k,int pid,int e,int dt,void*d,u32 n){
  t->link=1;t->tok=((n-1)&0x7FF)<<21|(u32)dt<<19|DEP(k,e)<<15|k->adr<<8|pid;t->buf=P32(d);t->st=3<<27|(k->spd==2?1<<26:0)|(pid==0x69?1<<29:0)|1<<23;}
static void n_ep(struct hc*h,struct kbd*k,int e,bool on){
  if(on)k->eps|=1<<e;else k->eps&=~(1<<e);if(e!=1||k->stor)return;      // nur Abfragen haben einen eigenen Kopf
  struct uqh*q=(void*)EP(k,1),*p=USK(h,1+k->slot%8);
  if(on){q->el=1;q->link=p->link;mb();p->link=P32(q)|2;mb();return;}
  while((p->link&~15u)!=P32(q)){if(p->link&1)return;p=(void*)(u64)(p->link&~15u);}
  p->link=q->link;mb();udelay(2500);}
static int n_run(struct hc*h,struct kbd*k,int pid,int e,u8*tg,u8*d,u32 n,u64 ms){
  struct utd*t=(void*)h->td;int m=emps(k,e);u64 end=now_us()+ms*1000;
  do{int c=0;do{u32 x=MIN(n,(u32)m);n_td(&t[c],k,pid,e,(*tg+c)&1,d,x);if(c)t[c-1].link=P32(&t[c])|4;c++;d+=x;n-=x;}while(n&&c<NUT);
    struct uqh*q=USK(h,0);mb();q->el=P32(t);mb();int i=0,r=2;
    while(r==2){u32 v=*(volatile u32*)&t[i].st;
      if(v&1<<23){if(now_us()>end)r=-1;else cpu_relax();continue;}
      if(v&1<<22){r=-1;break;}
      i++;if(((v+1)&0x7FF)<(((t[i-1].tok>>21)+1)&0x7FF))r=0;else if(i==c)r=1;}
    if(r==1)WAIT(*(volatile u32*)&q->el&1,3);                    // der Controller schreibt den Kopf erst nach dem Zustand der Übertragung
    q->el=1;mb();*tg=(*tg+i)&1;if(r<0){udelay(2500);return -1;}if(!r)return 0;}while(n);
  return 0;}
static int n_ctrl(struct hc*h,struct kbd*k,u8*s,u16 len,void*d){
  u8 g=0;bool in=s[0]>>7;if(n_run(h,k,0x2D,0,&g,s,8,1000))return -1;g=1;if(len&&n_run(h,k,in?0x69:0xE1,0,&g,d,len,1000))return -1;g=1;return n_run(h,k,in&&len?0xE1:0x69,0,&g,0,0,1000);}
static int n_bulk(struct hc*h,struct kbd*k,bool in,void*d,u32 n){return n_run(h,k,in?0x69:0xE1,in?1:2,in?&k->tgi:&k->tgo,d,n,15000);}
static void n_arm(struct hc*h,struct kbd*k){struct uqh*q=(void*)EP(k,1);struct utd*t=(void*)(q+1);n_td(t,k,0x69,1,k->tgi,k->rep,MIN(k->mps,8));mb();q->el=P32(t);mb();}
static int n_done(struct hc*h,struct kbd*k){struct uqh*q=(void*)EP(k,1);u32 v=((volatile struct utd*)(q+1))->st;if(v&1<<23)return 0;if(v&1<<22){q->el=1;return -1;}
  if(((v+1)&0x7FF)==(((((struct utd*)(q+1))->tok>>21)+1)&0x7FF)&&!(*(volatile u32*)&q->el&1))return 0;q->el=1;k->tgi^=1;return 1;}
static int n_st(struct hc*h,int p){return inw(h->op+16+p*2)&3;}
static int n_rst(struct hc*h,int p){
  u16 r=h->op+16+p*2;outw(r,0x200);udelay(50000);outw(r,0);udelay(20);
  for(int i=0;i<10;i++){outw(r,0xE);udelay(10000);u16 s=inw(r);if(!(s&1))return 0;if(s&4&&!(s&10)){udelay(10000);return s&0x100?2:1;}}return 0;}
static const struct uops nops={"UHCI",n_st,n_rst,n_ep,n_ctrl,n_bulk,n_arm,n_done};
struct hc*uhci_new(struct pcidev*d){
  u64 b=pci_r32(d,0x20);if(!(b&1)||!(b&0xFFE0))return 0;b&=0xFFE0;pci_enable(d);pci_w32(d,4,(pci_r32(d,4)&0xFFFF)|1);
  pci_w32(d,0xC0,(pci_r32(d,0xC0)&0xFFFF0000)|0x8F00);         // Nachbildung einer PS/2-Tastatur durch das BIOS beenden
  outw(b+4,0);outw(b,0);udelay(2000);outw(b,2);if(!WAIT(!(inw(b)&2),50)){kprintf("USB: UHCI-Controller antwortet nicht\n");return 0;}
  struct hc*h=neu(&nops,b,2);h->td=palloc(4);u32*fl=palloc(1);
  for(int i=0;i<9;i++){USK(h,i)->el=1;USK(h,i)->link=i?P32(h->sk)|2:1;}
  for(int i=0;i<1024;i++)fl[i]=P32(USK(h,1+i%8))|2;
  mb();outl(b+8,P32(fl));outw(b+6,0);outw(b+2,0x1F);outw(b,0xC1);return h;}
// ---- OHCI
struct oed{u32 f,tail,head,next;};struct otd{u32 f,cbp,next,be;};
#define NOT 32
#define OED(h,i) ((struct oed*)((h)->sk+1024+16*(i)))         // 0: Steuerung, 1: Speicher, 2..9: Abfragen
static void o_ep(struct hc*h,struct kbd*k,int e,bool on){
  volatile struct oed*q=(void*)EP(k,e);struct oed*p=OED(h,e==0?0:k->stor?1:2+k->slot%8);
  if(on){memset((void*)q,0,PAGE);q->f=k->adr|DEP(k,e)<<7|(e?e==1?2:1:0)<<11|(k->spd==2?1<<13:0)|emps(k,e)<<16;q->head=q->tail=P32(q+4);
    q->next=p->next;mb();p->next=P32(q);mb();k->eps|=1<<e;return;}
  k->eps&=~(1<<e);q->f|=1<<14;while(p->next!=P32(q)){if(!p->next)return;p=(void*)(u64)p->next;}
  u32 c=mr32(h->op+4);mw32(h->op+4,c&~0x30u);p->next=q->next;mb();udelay(2500);mw32(h->op+0x24,0);mw32(h->op+0x2C,0);mw32(h->op+4,c);}
static int o_idx(struct kbd*k,int e){struct oed*q=(void*)EP(k,e);return ((q->tail&4095)-64)/16;}
#define OTD(k,e,i) ((volatile struct otd*)(EP(k,e)+64)+(i)%NOT)
static void o_td(struct kbd*k,int e,int i,int pid,int tg,void*d,u32 n,bool kurz){
  volatile struct otd*t=OTD(k,e,i);t->f=0xFu<<28|(u32)tg<<24|7<<21|pid<<19|(kurz?1<<18:0);t->cbp=n?P32(d):0;t->be=n?P32(d)+n-1:0;t->next=P32(OTD(k,e,i+1));}
static void o_go(struct hc*h,struct kbd*k,int e,int i,int n){volatile struct oed*q=(void*)EP(k,e);mb();q->tail=P32(OTD(k,e,i+n));mb();if(!e||k->stor)mw32(h->op+8,e?4:2);}
static int o_state(struct kbd*k,int e,int i,int n){            // 0: läuft, 1: fertig, -1: Fehler
  volatile struct oed*q=(void*)EP(k,e);u32 hd=q->head;if(!(hd&1)&&(hd&~15u)!=q->tail)return 0;if(!(hd&1))return 1;
  bool u=false;for(int j=0;j<n;j++){u32 c=OTD(k,e,i+j)->f>>28;if(c&&c<14){u=c==9;break;}}
  q->f|=1<<14;mb();q->tail=hd&~15u;mb();                       // angehalten: Rest verwerfen, das Umschaltbit bleibt
  u32 x=P32(OTD(k,e,0));q->tail=x;q->head=x|(hd&2);mb();q->f&=~(1u<<14);mb();return u&&e?1:-1;}
static int o_run(struct hc*h,struct kbd*k,int e,int i,int n,u64 ms){
  o_go(h,k,e,i,n);u64 end=now_us()+ms*1000;int r;while(!(r=o_state(k,e,i,n)))if(now_us()>end){h->o->ep(h,k,e,false);h->o->ep(h,k,e,true);return -1;}else cpu_relax();return r>0?0:-1;}
static int o_ctrl(struct hc*h,struct kbd*k,u8*s,u16 len,void*d){
  int i=o_idx(k,0),n=0;bool in=s[0]>>7;o_td(k,0,i+n++,0,2,s,8,false);if(len)o_td(k,0,i+n++,in?2:1,3,d,len,true);o_td(k,0,i+n++,in&&len?1:2,3,0,0,false);return o_run(h,k,0,i,n,1000);}
static int o_bulk(struct hc*h,struct kbd*k,bool in,void*d,u32 len){
  int e=in?1:2,i=o_idx(k,e),n=0;do{u32 c=MIN(len,4096u);len-=c;o_td(k,e,i+n++,in?2:1,0,d,c,!len);d=(u8*)d+c;}while(len);return o_run(h,k,e,i,n,15000);}
static void o_arm(struct hc*h,struct kbd*k){k->ivl=o_idx(k,1);o_td(k,1,k->ivl,2,0,k->rep,MIN(k->mps,8),true);o_go(h,k,1,k->ivl,1);}
static int o_done(struct hc*h,struct kbd*k){return o_state(k,1,k->ivl,1);}
static int o_st(struct hc*h,int p){u32 s=mr32(h->op+0x54+p*4);return (s&1)|(s>>15&2);}
static int o_rst(struct hc*h,int p){
  u64 r=h->op+0x54+p*4;mw32(r,0x1F0000);
  for(int i=0;i<5;i++){if(!(mr32(r)&1))return 0;mw32(r,16);if(!WAIT(mr32(r)&1<<20,200))return 0;mw32(r,1<<20);}   // je 10 ms
  udelay(20000);u32 s=mr32(r);if((s&3)!=3)return 0;return s&512?2:1;}
static const struct uops oops={"OHCI",o_st,o_rst,o_ep,o_ctrl,o_bulk,o_arm,o_done};
struct hc*ohci_new(struct pcidev*d){
  pci_enable(d);u64 c=pci_bar(d,0);if(!c)return 0;map_phys(c,0x1000,MAP_UC);
  if(mr32(c+4)&256){mw32(c+16,1<<30);mw32(c+8,8);if(!WAIT(!(mr32(c+4)&256),1000))mw32(c+4,mr32(c+4)&~256u);}
  mw32(c+20,0xC000007F);mw32(c+4,0);mr32(c+4);udelay(50000);u32 fi=mr32(c+52)&0x3FFF;if(fi<11000||fi>13000)fi=11999;
  mw32(c+8,1);if(!WAIT(!(mr32(c+8)&1),20)){kprintf("USB: OHCI-Controller antwortet nicht\n");return 0;}
  struct hc*h=neu(&oops,c,MIN(mr32(c+0x48)&255,15u));for(int i=0;i<10;i++)OED(h,i)->f=1<<14;
  u32*cc=(u32*)h->sk;for(int i=0;i<32;i++)cc[i]=P32(OED(h,2+i%8));mb();
  mw32(c+0x18,P32(cc));mw32(c+0x20,P32(OED(h,0)));mw32(c+0x24,0);mw32(c+0x28,P32(OED(h,1)));mw32(c+0x2C,0);
  mw32(c+4,0xBF&~8u);mw32(c+0x34,(~mr32(c+0x34)&1u<<31)|((fi-210)*6/7)<<16|fi);mw32(c+0x40,fi*9/10);
  mw32(c+0x48,(mr32(c+0x48)&~0x100u)|0x200);mw32(c+0x50,1<<16);for(int p=0;p<h->ports;p++)mw32(c+0x54+p*4,256);
  udelay(MAX((mr32(c+0x48)>>24)*2,20u)*1000);return h;}
