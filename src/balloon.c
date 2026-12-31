// Speicherrückgabe durch das Gastsystem: virtio-balloon (PCI, Legacy-Schnittstelle)
// Zwei Wege: Das Gastsystem meldet von sich aus freie Bereiche (Free Page Reporting), und der Host kann es bitten, Seiten herzugeben (Ballon).
// Alle Angaben des Gastes gelten als unzuverlässig: Er kann damit nur eigene Seiten leeren.
#include "vmdev.h"
#define QN 128
#define F_OOM (1u<<2)                              // Wird es im Gast eng, darf er sich Ballonseiten zurücknehmen
#define F_REPORT (1u<<5)
struct desc{u64 a;u32 l;u16 f,n;}PACKED;
void bal_reset(struct vm*v){memset(&v->b,0,sizeof v->b);v->b.on=!v->fw||v->fw==FW_VIRTIO;}
static bool lin(struct vm*v,u64 g,u64*o){if(!is_ram(v,g))return false;*o=g<v->mem?g:g-(1ul<<32)+v->mem;return true;}
static void irq(struct vm*v,u8 b){v->b.isr|=b;pline(v,P_BAL,true);}
// Ganze Seiten im Bereich a..a+l hergeben. left begrenzt die Arbeit je Meldung, denn währenddessen wartet der Host.
static void range(struct vm*v,u64 a,u64 l,u64*left){
  u64 e=a+l;if(e<a)return;a=ALIGN_UP(a,PAGE);e&=~(PAGE-1);
  while(a<e&&*left){u64 o;if(!lin(v,a,&o))return;u32 c=o%FRAME/PAGE,n=MIN(MIN((e-a)/PAGE,512ul-c),*left);v->b.given+=fr_give(v,o/FRAME,c,n);a+=n*PAGE;*left-=n;}}
static void run(struct vm*v,u32 k){struct vball*b=&v->b;
  if(k>4||!b->q[k]||!(b->st&4))return;u64 q=(u64)b->q[k]<<12,av=q+QN*16,us=q+4096,left=v->nfr*512ul;u16 idx,h;bool any=false,out=false;
  for(int g=0;g<QN&&gcopy(v,av+2,&idx,2,false)&&idx!=b->last[k];g++){
    if(!gcopy(v,av+4+2*(b->last[k]%QN),&h,2,false))break;struct desc d;u16 i=h;
    if(k!=1&&!out){vm_quiet(v);out=true;}                    // erst verlassen alle Prozessoren den Gast, dann ändert sich der Speicher
    for(int m=0;m<QN;m++){if(i>=QN||!gcopy(v,q+i*16,&d,16,false))break;
      if(k>1){if(d.f&2)range(v,d.a,d.l,&left);}              // gemeldeter freier Bereich
      else if(!k&&!(d.f&2)){static u32 pf[1024];u32 n=MIN(d.l/4,1024u);if(gcopy(v,d.a,pf,n*4,false))for(u32 x=0;x<n;x++)range(v,(u64)pf[x]<<12,PAGE,&left);}
      if(!(d.f&1))break;i=d.n;}
    b->last[k]++;struct{u32 i,l;}PACKED u={h,0};u16 ui;if(!gcopy(v,us+2,&ui,2,false))break;gcopy(v,us+4+8*(ui%QN),&u,8,true);ui++;mb();gcopy(v,us+2,&ui,2,true);any=true;}
  if(any)irq(v,1);}
u32 bal_r(struct vm*v,int o,int sz){struct vball*b=&v->b;
  if(o>=0x14){u32 c[2]={b->num,b->act},x=0;if(o-0x14+sz<=8)memcpy(&x,(u8*)c+o-0x14,sz);return x;}
  switch(o){case 0:return storex.memr[v->idx].limit?F_REPORT:F_OOM|F_REPORT;      // Mit Obergrenze darf der Gast nichts zurücknehmen, er rechnet dann mit weniger Speicher
    case 4:return b->feat;case 8:return b->sel<5?b->q[b->sel]:0;case 0xC:return b->sel<5?QN:0;case 0xE:return b->sel;case 0x12:return b->st;
    case 0x13:{u8 x=b->isr;b->isr=0;pline(v,P_BAL,false);return x;}}return 0;}
void bal_w(struct vm*v,int o,u32 x,int sz){struct vball*b=&v->b;
  if(o>=0x18&&o+sz<=0x1C){memcpy((u8*)&b->act+o-0x18,&x,sz);return;}
  switch(o){case 4:b->feat=x;break;case 8:if(b->sel<5){b->q[b->sel]=x;b->last[b->sel]=0;}break;case 0xE:b->sel=MIN(x&0xFFFF,255u);break;case 0x10:run(v,x&0xFFFF);break;
  case 0x12:if(x&0xFF)b->st=x;else{b->st=b->isr=b->sel=0;b->feat=b->act=0;memset(b->q,0,sizeof b->q);memset(b->last,0,sizeof b->last);pline(v,P_BAL,false);}break;}}
bool bal_on(int i){struct vm*v=vm_get(i);return vm_state(i)==VM_RUN&&v->b.on&&(v->b.st&4);}
bool bal_rep(int i){return bal_on(i)&&(vm_get(i)->b.feat&F_REPORT);}
u32 bal_mb(int i){return bal_on(i)?vm_get(i)->b.act/256:0;}
// Einmal je Sekunde: Wie viel soll welche VM hergeben? Eine Obergrenze gilt dauerhaft, dazu kommt ein Anteil, solange der Host knapp ist.
void bal_tick(void){u64 all=mem_total()/PAGE,fr=mem_pages();
  for(int i=0;i<MAXVM;i++){if(!bal_on(i))continue;struct vm*v=vm_get(i);struct vball*b=&v->b;if(v->pause||v->downt||v->trk)continue;
    u32 ram=v->nfr*512,lim=storex.memr[i].limit*256u,rs=storex.memr[i].reserve*256u,step=ram/32,keep=MAX(rs,MAX(ram/2,MIN(ram,24576u)));      // unter Druck behält eine VM die Hälfte, mindestens 96 MB und ihre Reservierung
    if(fr<all/10){if(b->act+step/2>=b->num&&v->owned>rs)b->press=MIN(b->press+step,ram-MIN(ram,keep));}
    else if(fr>all/5)b->press-=MIN(b->press,step);
    u32 base=lim&&lim<ram?ram-(lim-lim/16):0,n=MIN(MAX(base,b->press),ram-MIN(ram,16384u));
    if(n!=b->num){b->num=n;irq(v,2);}}}
