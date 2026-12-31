// Interrupt-Steuerung moderner Gäste: lokaler APIC, I/O-APIC und die Befehle, mit denen Gäste auf Geräteregister zugreifen
#include "vmdev.h"
// ---- Lokaler APIC. Der Zeitgeber läuft mit 25 MHz, bei UEFI mit 1 GHz, passend zur Angabe in CPUID 15h.
enum{LT,LTH,LPC,L0,L1,LERR};
static int top(const u32*b){for(int i=7;i>=0;i--)if(b[i])return i*32+31-__builtin_clz(b[i]);return -1;}
static bool sw_on(struct lapic*a){return a->on&&(a->svr&0x100);}
static void la_set(struct lapic*a,u8 vec,bool level){if(vec<16||!sw_on(a))return;u32 b=1u<<(vec&31);a->irr[vec>>5]|=b;if(level)a->tmr[vec>>5]|=b;else a->tmr[vec>>5]&=~b;}
static void la_init(struct vc*p){struct lapic*a=&p->la;memset(a,0,sizeof*a);a->id=p->n;a->on=p->v->fw;a->mhz=p->v->uefi?1000:25;a->svr=0xFF;a->dfr=~0u;for(int i=0;i<6;i++)a->lvt[i]=0x10000;}
void la_reset(struct vm*v){for(int i=0;i<MAXVC;i++)la_init(&v->vc[i]);memset(&v->ioa,0,sizeof v->ioa);for(int i=0;i<24;i++)v->ioa.rte[i]=0x10000;}
static u32 shift(struct lapic*a){u32 k=(a->tdcr&3)|(a->tdcr>>1&4);return k==7?0:k+1;}
static u64 period(struct lapic*a){u64 p=((u64)a->tmict<<shift(a))/a->mhz;return p?p:1;}            // in Mikrosekunden
static u32 tmcct(struct lapic*a){if(!a->tmict||!a->start)return 0;u64 e=(now_us()-a->start)*a->mhz>>shift(a);
  if((a->lvt[LT]>>17&3)==1)return a->tmict-e%a->tmict;return e>=a->tmict?0:a->tmict-e;}
static void fire(struct lapic*a){if(!(a->lvt[LT]&0x10000))la_set(a,a->lvt[LT],false);}
void la_tick(struct vm*v,u64 t){struct lapic*a=&v->cur->la;
  if(a->next&&t>=a->next){fire(a);if((a->lvt[LT]>>17&3)==1){u64 p=MAX(period(a),100ul);a->next+=p;if(a->next+100000<t)a->next=t+p;}else a->next=0;}
  if(a->dead&&rdtsc()+v->cur->c.tsco>=a->dead){a->dead=0;fire(a);}}
u64 la_deadline(struct vm*v,bool wr,u64 x){if(wr&&(v->cur->la.lvt[LT]>>17&3)==2)v->cur->la.dead=x;return v->cur->la.dead;}
static bool match(struct lapic*a,u8 dest,bool logical){
  if(!logical)return dest==0xFF||dest==a->id;u8 l=a->ldr>>24;return a->dfr>>28==15?(l&dest)!=0:(l>>4==dest>>4&&(l&dest&15))||dest==0xFF;}
// ---- I/O-APIC: 24 Eingänge, Leitungen der ISA-Geräte und der PCI-Steckplätze
static void io_run(struct vm*v,int p){struct ioapic*o=&v->ioa;u64 e=o->rte[p];u32 b=1u<<p;
  if((e>>16&1)||!(o->irr&b))return;bool lv=e>>15&1;if(lv&&(e>>14&1))return;
  int md=e>>8&7;bool any=false,sent=false;struct vc*low=0;
  for(int i=0;i<v->nv&&md!=7;i++){struct vc*q=&v->vc[i];if(!match(&q->la,e>>56,e>>11&1))continue;any=true;if(!sw_on(&q->la))continue;
    if(md==1){if(!low||q->la.tpr>>4<low->la.tpr>>4||(q->la.tpr>>4==low->la.tpr>>4&&low->idle&&!q->idle))low=q;}else{la_set(&q->la,e,lv);kick(q);sent=true;}}
  if(low){la_set(&low->la,e,lv);kick(low);sent=true;}                  // „niedrigste Priorität“: einer von mehreren
  if(!any){if(!lv)o->irr&=~b;return;}if(!sent)return;
  if(lv)o->rte[p]|=1<<14;else o->irr&=~b;}
void io_line(struct vm*v,int irq,bool on){struct ioapic*o=&v->ioa;int p=irq?irq:2;u32 b=1u<<p;bool lv=o->rte[p]>>15&1;
  if(on){if(lv||!(o->lines&b))o->irr|=b;o->lines|=b;io_run(v,p);}else{o->lines&=~b;o->irr&=~b;}}
static void eoi(struct vm*v){struct lapic*a=&v->cur->la;int n=top(a->isr);if(n<0)return;u32 b=1u<<(n&31);a->isr[n>>5]&=~b;if(!(a->tmr[n>>5]&b))return;a->tmr[n>>5]&=~b;
  struct ioapic*o=&v->ioa;for(int p=0;p<24;p++)if((u8)o->rte[p]==n&&(o->rte[p]>>14&1)){o->rte[p]&=~(1ul<<14);if(o->lines>>p&1)o->irr|=1u<<p;io_run(v,p);}}
static u32 ior(struct vm*v,u32 o){struct ioapic*a=&v->ioa;if(o==0)return a->sel;if(o!=0x10)return 0;
  switch(a->sel){case 0:return a->id<<24;case 1:return 23<<16|0x11;case 2:return a->id<<24;}u32 k=a->sel-0x10;return k<48?(u32)(a->rte[k/2]>>(k&1)*32):0;}
static void iow(struct vm*v,u32 o,u32 x){struct ioapic*a=&v->ioa;if(o==0){a->sel=x;return;}if(o!=0x10)return;if(a->sel==0){a->id=x>>24&15;return;}
  u32 k=a->sel-0x10;if(k>=48)return;u64*e=&a->rte[k/2];if(k&1)*e=(*e&0xFFFFFFFF)|(u64)x<<32;else{*e=(*e&~0xFFFFFFFFul)|(x&0x1AFFF)|(*e&0x4000);
    if(!(x>>15&1))*e&=~0x4000ul;else if(a->lines>>(k/2)&1)a->irr|=1u<<(k/2);}
  io_run(v,k/2);}
// ---- Register des lokalen APIC
static u32 lar(struct vm*v,u32 r){struct lapic*a=&v->cur->la;switch(r){
  case 0x20:return a->id<<24;case 0x30:return 0x50014;case 0x80:return a->tpr;case 0xA0:{int s=top(a->isr);return s>=0&&(u32)s>>4>a->tpr>>4?s&0xF0u:a->tpr;}case 0xD0:return a->ldr;case 0xE0:return a->dfr;case 0xF0:return a->svr;
  case 0x280:return a->esr;case 0x300:return a->icr;case 0x310:return a->icr2;case 0x380:return a->tmict;case 0x390:return tmcct(a);case 0x3E0:return a->tdcr;}
  if(r>=0x100&&r<0x280){const u32*b=r<0x180?a->isr:r<0x200?a->tmr:a->irr;return b[(r&0x70)>>4];}
  if(r>=0x320&&r<0x380)return a->lvt[(r-0x320)>>4];return 0;}
static void law(struct vm*v,u32 r,u32 x){struct lapic*a=&v->cur->la;switch(r){
  case 0x20:a->id=x>>24;break;case 0x80:a->tpr=x&0xFF;hw->set_tpr(&v->cur->c,a->tpr>>4);break;case 0xB0:eoi(v);break;case 0xD0:a->ldr=x&0xFF000000;break;case 0xE0:a->dfr=x|0x0FFFFFFF;break;
  case 0xF0:a->svr=x&0x1FF;if(!(x&0x100))for(int i=0;i<6;i++)a->lvt[i]|=0x10000;else for(int p=0;p<24;p++)io_run(v,p);break;
  case 0x280:a->esr=0;break;case 0x310:a->icr2=x&0xFF000000;break;
  case 0x300:{a->icr=x&~0x1000u;int sh=x>>18&3;int md=x>>8&7;
    for(int i=0;i<v->nv;i++){struct vc*q=&v->vc[i];if(!(sh==1?q==v->cur:sh==2?true:sh==3?q!=v->cur:match(&q->la,a->icr2>>24,x>>11&1)))continue;
      if(md<=1){la_set(&q->la,x,false);if(q!=v->cur)kick(q);if(md==1)break;}
      else if(md==5&&(x>>14&1)&&q!=v->cur){la_init(q);q->wait=true;q->idle=q->halt=false;q->boot=0;kick(q);}       // INIT hält den Prozessor an, SIPI startet ihn
      else if(md==6&&q->wait){q->wait=false;q->sipi=x;q->boot=3;kick(q);}}
    break;}
  case 0x380:a->tmict=x;if((a->lvt[LT]>>17&3)==2)break;a->start=now_us();a->next=x?a->start+period(a):0;break;
  case 0x3E0:a->tdcr=x&11;break;
  default:if(r>=0x320&&r<0x380){int i=(r-0x320)>>4;if(i==LT&&((x^a->lvt[LT])>>17&3)){a->next=a->dead=0;a->start=0;a->tmict=0;}a->lvt[i]=x&0x7FFFF&~0x1000u;if(!(a->svr&0x100))a->lvt[i]|=0x10000;}}}
bool la_extint(struct vm*v){struct lapic*a=&v->vc[0].la;return !sw_on(a)||(!(a->lvt[L0]&0x10000)&&(a->lvt[L0]>>8&7)==7)||(!(v->ioa.rte[0]>>16&1)&&(v->ioa.rte[0]>>8&7)==7);}   // PIC ist durchgeschaltet
int la_pend(struct vm*v,int*blocked){struct lapic*a=&v->cur->la;*blocked=0;if(!sw_on(a))return -1;int q=top(a->irr);if(q<0)return -1;int s=top(a->isr);
  if(s>=0&&q>>4<=s>>4)return -1;if((u32)q>>4<=a->tpr>>4){*blocked=q>>4;return -1;}return q;}
void la_ack(struct vm*v,int q){struct lapic*a=&v->cur->la;u32 b=1u<<(q&31);a->irr[q>>5]&=~b;a->isr[q>>5]|=b;}

// ---- Gerätespeicher: Zugriffe landen beim passenden Gerät
bool mmio_page(struct vm*v,u64 g){g&=~(FRAME-1);return (g>=0xFEC00000&&g<0xFEE00000)||g==0xFEE00000||(v->n[0].bar&&(v->n[0].bar&~(FRAME-1))==g)||(v->n[1].bar&&(v->n[1].bar&~(FRAME-1))==g)||(v->ah.abar&&g>=v->ah.abar&&g<v->ah.abar+0x2000)||flash_page(v,g);}
static void mio(struct vm*v,u64 g,int sz,u64*x,bool wr){
  if(!wr)*x=~0ul;u32 o=g&0xFFF;if(flash_page(v,g)){flash_io(v,g,sz,x,wr);return;}if(tpm_page(v,g)){tpm_io(v,g,sz,x,wr);return;}
  for(int k=0;k<2;k++){u64 b=v->n[k].bar;if(b&&g>=b&&g<b+0x20000){if(sz==4&&!(g&3)){if(wr)e1k_w(v,k,g-b,*x);else *x=e1k_r(v,k,g-b);}else if(!wr){u32 q=e1k_r(v,k,(g-b)&~3ul);*x=q>>(g&3)*8;}return;}}
  if(v->ah.abar&&g>=v->ah.abar&&g<v->ah.abar+0x2000){u32 off=g-v->ah.abar;if(sz==4&&!(g&3)){if(wr)ahci_w(v,off,*x);else *x=ahci_r(v,off);}else if(!wr)*x=ahci_r(v,off&~3u)>>(g&3)*8;return;}
  if(g>>12==0xFEE00&&v->cur->la.on){if(wr){if(!(o&15))law(v,o,*x);}else *x=lar(v,o&~15u)>>(o&3)*8;return;}
  if(g>>12==0xFEC00){if(wr)iow(v,o&~3u,*x);else *x=ior(v,o&~3u)>>(o&3)*8;}}
static bool mrw(struct vm*v,u64 g,int sz,u64*x,bool wr){
  if(is_ram(v,g)){if(!wr)*x=0;return gcopy(v,g,x,sz,wr);}
  if(sz==8){u64 a=*x,b=*x>>32;mio(v,g,4,&a,wr);mio(v,g+4,4,&b,wr);if(!wr)*x=(u32)a|b<<32;}else mio(v,g,sz,x,wr);return true;}
// Rechenbefehl mit Speicherziel: Ergebnis und Flags wie auf dem Prozessor
static bool alu(int op,int sz,u64*d,u64 s,u64*fl){
  if(op==2||op==3)return false;int k=64-sz*8;u64 a=*d<<k,b=s<<k,f=0;
#define A(i) asm(i " %2,%0;pushf;pop %1":"+r"(a),"=r"(f):"r"(b):"cc")
  switch(op){case 0:A("add");break;case 1:A("or");break;case 4:A("and");break;case 5:A("sub");break;case 6:A("xor");break;case 7:{u64 c=a;A("sub");a=c;break;}default:{u64 c=a;A("and");a=c;}}
  *d=a>>k;*fl=(*fl&~0x8C1ul)|(f&0x8C1);return true;}
static bool step(struct vm*v,u64 gpa,int*len){struct vcpu*c=&v->cur->c;u8 b[16];int md=hw->reg(c,GR_MODE);u64 ip=(md==8?0:hw->reg(c,GR_SEG+1))+hw->rip(c),g,x=0;if(md!=8)ip=(u32)ip;
  int n=0;for(;n<15;n++){if((!n||!((ip+n)&4095))&&!xlate(v,ip+n,false,&g))break;if(!gcopy(v,g,b+n,1,false))break;g++;}
  if(!n)return false;memset(b+n,0,16-n);
  int p=0,rex=0,rep=0,as=md,os=md==2?2:4;for(;p<8;p++){u8 q=b[p];if(q==0x66)os=md==2?4:2;else if(q==0x67)as=md==4?2:4;else if(q==0xF3||q==0xF2)rep=q;else if(q!=0xF0&&q!=0x26&&q!=0x2E&&q!=0x36&&q!=0x3E&&q!=0x64&&q!=0x65)break;}
  if(md==8&&(b[p]&0xF0)==0x40)rex=b[p++];if(rex&8)os=8;
  int op=b[p++];if(op==0x0F)op=0xF00|b[p++];
  if(op>=0xA0&&op<=0xA3){int sz=op&1?os:1;p+=as;*len=p;u64 m=sz==1?0xFF:sz==2?0xFFFF:~0ul;if(op&2){x=c->r[RAX];return mrw(v,gpa,sz,&x,true);}
    mrw(v,gpa,sz,&x,false);if(sz==4)c->r[RAX]=(u32)x;else c->r[RAX]=(c->r[RAX]&~m)|(x&m);return true;}
  if(op==0xAA||op==0xAB||op==0xA4||op==0xA5){                                  // Zeichenkettenbefehle, ein Schritt je Ausstieg, beim TPM mehrere
    int left=tpm_page(v,gpa)?512:1;again:x=0;
    int sz=op&1?os:1;u64 m=as==8?~0ul:(1ul<<as*8)-1;bool df=hw->reg(c,GR_RFLAGS)>>10&1;if(rep&&!(c->r[RCX]&m)){*len=p;return true;}
    u64 dg,sg,di=c->r[RDI]&m,si=c->r[RSI]&m;if(md!=8){di+=hw->reg(c,GR_SEG);si+=hw->reg(c,GR_SEG+3);}
    if(!xlate(v,di,true,&dg)){hw->pf(c,di,2);*len=0;return true;}if(op<0xAA){if(!xlate(v,si,false,&sg)){hw->pf(c,si,0);*len=0;return true;}mrw(v,sg,sz,&x,false);}else x=c->r[RAX];
    mrw(v,dg,sz,&x,true);i64 d=df?-sz:sz;
#define ADV(k,q) do{u64 t=c->r[k]+(q);c->r[k]=as==4?(u32)t:(c->r[k]&~m)|(t&m);}while(0)
    ADV(RDI,d);if(op<0xAA)ADV(RSI,d);*len=p;if(rep){ADV(RCX,-1);if(c->r[RCX]&m){*len=0;if(--left)goto again;}}return true;}
  u8 mr=b[p++];int mod=mr>>6,rm=mr&7,r=(mr>>3&7)|(rex&4)<<1,ext=mr>>3&7;if(mod==3)return false;
  if(as==2){if(mod==1)p++;else if(mod==2||(!mod&&rm==6))p+=2;}
  else{if(rm==4){u8 sib=b[p++];if(!mod&&(sib&7)==5)p+=4;}else if(!mod&&rm==5)p+=4;if(mod==1)p++;else if(mod==2)p+=4;}
  if(p>14)return false;
  bool by=!(op&1);int sz=by?1:os;
#define RD(i,s) ({u64 q;if((s)==1&&!rex&&(i)>=4)q=c->r[(i)-4]>>8;else q=c->r[i];q;})
  void wreg(int i,int s,u64 q){if(s==4)c->r[i]=(u32)q;else if(s==8)c->r[i]=q;else if(s==2)c->r[i]=(c->r[i]&~0xFFFFul)|(q&0xFFFF);else if(!rex&&i>=4)c->r[i-4]=(c->r[i-4]&~0xFF00ul)|(q&0xFF)<<8;else c->r[i]=(c->r[i]&~0xFFul)|(q&0xFF);}
  u64 imm(int s){u64 q=0;if(s==1)q=(i64)(signed char)b[p];else if(s==2){u16 t;memcpy(&t,b+p,2);q=t;}else{i32 t;memcpy(&t,b+p,4);q=(i64)t;}p+=s==8?4:s;return q;}
  u64 fl=hw->reg(c,GR_RFLAGS),d=0,s;
  switch(op){
  case 0x88:case 0x89:x=RD(r,sz);mrw(v,gpa,sz,&x,true);break;
  case 0x8A:case 0x8B:mrw(v,gpa,sz,&x,false);wreg(r,sz,x);break;
  case 0xC6:case 0xC7:x=imm(sz);mrw(v,gpa,sz,&x,true);break;
  case 0xFB6:case 0xFB7:sz=op&1?2:1;mrw(v,gpa,sz,&x,false);wreg(r,os,sz==1?(u8)x:(u16)x);break;
  case 0xFBE:case 0xFBF:sz=op&1?2:1;mrw(v,gpa,sz,&x,false);wreg(r,os,sz==1?(u64)(i64)(signed char)x:(u64)(i64)(int16_t)x);break;
  case 0x63:mrw(v,gpa,4,&x,false);wreg(r,os,(i64)(i32)x);break;
  case 0x86:case 0x87:mrw(v,gpa,sz,&d,false);x=RD(r,sz);mrw(v,gpa,sz,&x,true);wreg(r,sz,d);break;
  case 0x84:case 0x85:mrw(v,gpa,sz,&d,false);alu(8,sz,&d,RD(r,sz),&fl);hw->set_fl(c,fl);break;
  case 0xF6:case 0xF7:if(ext>1)return false;s=imm(sz);mrw(v,gpa,sz,&d,false);alu(8,sz,&d,s,&fl);hw->set_fl(c,fl);break;
  case 0x80:case 0x81:case 0x83:s=imm(op==0x83?1:sz);mrw(v,gpa,sz,&d,false);if(!alu(ext,sz,&d,s,&fl))return false;if(ext!=7)mrw(v,gpa,sz,&d,true);hw->set_fl(c,fl);break;
  default:if(op>=0x40||(op&7)>3)return false;
    mrw(v,gpa,sz,&d,false);s=RD(r,sz);if(op&2){u64 t=d;d=s;s=t;}if(!alu(op>>3,sz,&d,s,&fl))return false;if(op>>3!=7){if(op&2)wreg(r,sz,d);else mrw(v,gpa,sz,&d,true);}hw->set_fl(c,fl);}
  *len=p;return true;}
bool cr8_write(struct vm*v){                                  // mov %reg,%cr8 nach einem Ausstieg nachvollziehen
  struct vcpu*c=&v->cur->c;u64 ip=hw->rip(c),g;u8 b,rex=0;int st=0;
  for(int n=0;n<15;n++){if(!xlate(v,ip+n,false,&g)||!gcopy(v,g,&b,1,false))return false;
    if(st==0){if((b&0xF0)==0x40)rex=b;else if(b==0x0F)st=1;else if(b!=0xF0&&b!=0x66&&b!=0xF2&&b!=0xF3)return false;}
    else if(st==1){if(b!=0x22)return false;st=2;}
    else{u8 p=c->r[(b&7)|(rex&1)<<3]&15;v->cur->la.tpr=p<<4;hw->set_tpr(c,p);hw->set_rip(c,ip+n+1);return true;}}
  return false;}
bool mmio(struct vm*v,u64 gpa){int n=0;if(!step(v,gpa,&n))return false;if(n){u64 r=hw->rip(&v->cur->c)+n;hw->set_rip(&v->cur->c,hw->reg(&v->cur->c,GR_MODE)==8?r:(u32)r);}return true;}
