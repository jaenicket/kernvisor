// Intel VT-x mit Extended Page Tables
#include "kv.h"
extern int vmx_enter(u64*,int);
extern u64 tss_base(int);
extern bool gpa_read(struct vcpu*,u64,void*,u32);
static u32 pin,p1,p2,ex,en;static u32 rev;static u8*bmp;static bool vpid;
struct vx{u8*vmcs;bool launched;u8*vap;u8 thr;};
static inline void vw(u64 f,u64 v){asm volatile("vmwrite %1,%0"::"r"(f),"r"(v):"cc");}
static inline u64 vr(u64 f){u64 v=0;asm volatile("vmread %1,%0":"=r"(v):"r"(f):"cc");return v;}
enum{G_RIP=0x681E,G_RSP=0x681C,G_RFL=0x6820,G_CR0=0x6800,G_CR4=0x6804,G_EFER=0x2806,G_PAT=0x2804,G_INTB=0x4824,C_P1=0x4002,C_EN=0x4012,E_INFO=0x4016,E_ERR=0x4018,E_LEN=0x401A};
static u32 adj(u32 want,u32 msr,u32 must,bool*ok){u64 m=rdmsr(msr);u32 v=(want|(u32)m)&(u32)(m>>32);if((v&must)!=must)*ok=false;return v;}
static void pass(u32 m){u32 o=0;if(m>=0xC0000000){o=1024;m-=0xC0000000;}if(m>=0x2000)return;bmp[o+m/8]&=~(1<<(m%8));bmp[o+2048+m/8]&=~(1<<(m%8));}
static bool init(const char**why){
  u32 r[4];cpuid(1,0,r);if(!(r[2]>>5&1)){*why="Der Prozessor meldet kein Intel VT-x.";return false;}
  u64 fc=rdmsr(0x3A);if(!(fc&1)){wrmsr(0x3A,fc|5);fc=rdmsr(0x3A);}
  if(!(fc&4)){*why="Intel VT-x ist in der Firmware ausgeschaltet. Bitte dort aktivieren.";return false;}
  u64 b=rdmsr(0x480);rev=b&0x7FFFFFFF;int t=(b>>55&1)?0xC:0;bool ok=true;
  pin=adj(1|1<<3,0x481+t,1|1<<3,&ok);
  u32 w=1<<3|1<<7|1<<10|1<<11|1<<21|1<<24|1<<28|1<<29|1u<<31;p1=adj(w,0x482+t,w,&ok);
  if(!ok||(p1&(3<<15|3<<19)&~0u&(1<<15|1<<16))){*why="Dem Prozessor fehlen benötigte VT-x-Funktionen.";return false;}
  p2=adj(1<<1|1<<5|1<<7,0x48B,1<<1|1<<7,&ok);if(!ok){*why="Dem Prozessor fehlt EPT oder Unrestricted Guest (nötig: ab ca. 2010).";return false;}
  vpid=p2>>5&1;
  w=1<<2|1<<9|1<<18|1<<19|1<<20|1<<21;ex=adj(w,0x483+t,w,&ok);
  w=1<<2|1<<14|1<<15;en=adj(w,0x484+t,w,&ok);
  u64 ep=rdmsr(0x48C);if(!ok||!(ep>>6&1)||!(ep>>14&1)||!(ep>>16&1)){*why="Dem Prozessor fehlen benötigte EPT-Funktionen.";return false;}
  if(vpid&&!(ep>>32&1&&ep>>41&1)){vpid=false;p2&=~(1u<<5);}
  bmp=palloc(1);memset(bmp,0xFF,4096);
  static const u32 ps[]={0x174,0x175,0x176,0xC0000081,0xC0000082,0xC0000083,0xC0000084,0xC0000100,0xC0000101,0xC0000102};
  for(u32 i=0;i<sizeof ps/4;i++)pass(ps[i]);
  return true;}
static bool cpuon(void){                          // auf jedem Kern
  u64 fc=rdmsr(0x3A);if(!(fc&1)){wrmsr(0x3A,fc|5);fc=rdmsr(0x3A);}if(!(fc&4))return false;
  u64 c0=READ_CR(0),c4=READ_CR(4)|1<<13;c0=(c0|rdmsr(0x486))&rdmsr(0x487);c4=(c4|rdmsr(0x488))&rdmsr(0x489);WRITE_CR(0,c0);WRITE_CR(4,c4);
  struct cpu*p=&cpus[cpu_id()];if(!p->vmxon)p->vmxon=palloc(1);*(u32*)p->vmxon=rev;u64 pa=(u64)p->vmxon;u8 f;asm volatile("vmxon %1;setna %0":"=q"(f):"m"(pa):"cc");
  return !f;}
static void seg(int i,u16 sel,u32 lim,u32 ar){vw(0x800+i*2,sel);vw(0x4800+i*2,lim);vw(0x4814+i*2,ar);vw(0x6806+i*2,0);}
static void flush(struct vcpu*);
static void load(struct vcpu*c){struct vx*x=c->hw;u64 pa=(u64)x->vmcs;asm volatile("vmptrld %0"::"m"(pa):"cc");
  if(c->cpu!=cpu_id()){int n=c->cpu=cpu_id();vw(0xC0C,0x18+n*16);vw(0x6C0A,tss_base(n));vw(0x6C00,READ_CR(0));vw(0x6C04,READ_CR(4));flush(c);}      // auf einen anderen Kern gewechselt
  vw(0x2010,c->tsco);static const u32 m[]={0xC0000081,0xC0000082,0xC0000083,0xC0000084,0xC0000102};for(int i=0;i<5;i++)wrmsr(m[i],c->msr[i]);WRITE_CR(2,c->cr2);WRITE_DR(6,c->dr6);}
static void unload(struct vcpu*c){static const u32 m[]={0xC0000081,0xC0000082,0xC0000083,0xC0000084,0xC0000102};for(int i=0;i<5;i++)c->msr[i]=rdmsr(m[i]);c->cr2=READ_CR(2);c->dr6=READ_DR(6);
  struct vx*x=c->hw;u64 pa=(u64)x->vmcs;asm volatile("vmclear %0"::"m"(pa):"cc");x->launched=false;}      // danach darf ihn jeder Kern übernehmen
static void create(struct vcpu*c,u32 entry,u32 rsi,bool real){
  struct vx*x=c->hw;if(!x){x=c->hw=palloc(1);x->vmcs=palloc(1);x->vap=palloc(1);}
  memset(x->vap,0,PAGE);x->thr=0;
  u64 pa=(u64)x->vmcs;asm volatile("vmclear %0"::"m"(pa):"cc");memset(x->vmcs,0,PAGE);*(u32*)x->vmcs=rev;x->launched=false;
  memset(c->msr,0,sizeof c->msr);c->cr2=0;c->dr6=0xFFFF0FF0;c->cpu=cpu_id();load(c);
  vw(0x4000,pin);vw(C_P1,p1);vw(0x401E,p2);vw(0x400C,ex);vw(C_EN,en|1<<9);
  if(vpid)vw(0,c->id+1);
  vw(0x2012,(u64)x->vap);vw(0x401C,0);
  vw(0x4004,0);vw(0x2004,(u64)bmp);u64 eptp=c->npt_pa|6|3<<3;vw(0x201A,eptp);vw(0x2800,~0ul);vw(0x4006,0);vw(0x4008,0);
  // Kernel-Zustand für die Rückkehr
  vw(0xC02,8);vw(0xC00,16);vw(0xC04,16);vw(0xC06,16);vw(0xC08,0);vw(0xC0A,0);vw(0xC0C,0x18+cpu_id()*16);
  vw(0x6C00,READ_CR(0));vw(0x6C02,READ_CR(3));vw(0x6C04,READ_CR(4));vw(0x6C06,0);vw(0x6C08,0);vw(0x6C0A,tss_base(cpu_id()));vw(0x6C0C,(u64)gdt_bytes);vw(0x6C0E,(u64)idt_bytes);
  vw(0x4C00,0);vw(0x6C10,0);vw(0x6C12,0);vw(0x2C00,rdmsr(0x277));vw(0x2C02,rdmsr(0xC0000080));
  // Gast: 64-Bit-Modus mit den Seitentabellen aus vm.c
  seg(0,0x18,~0u,0xC093);seg(1,0x10,~0u,0xA09B);seg(2,0x18,~0u,0xC093);seg(3,0x18,~0u,0xC093);seg(4,0x18,~0u,0xC093);seg(5,0x18,~0u,0xC093);
  seg(6,0,0,0x10000);seg(7,0,0xFFFF,0x8B);
  vw(0x6816,0x1000);vw(0x4810,0x1F);vw(0x6818,0);vw(0x4812,0);
  vw(G_CR0,0x80000031);vw(0x6000,1<<5);vw(0x6004,0x80000031);vw(0x6802,GUEST_PT);vw(G_CR4,1<<13|0x20);vw(0x6002,1<<13);vw(0x6006,0x20);
  vw(0x681A,0x400);vw(G_RFL,2);vw(G_RIP,entry);vw(G_RSP,0);vw(G_EFER,0x500);vw(G_PAT,0x0007040600070406ul);vw(0x482A,0);vw(G_INTB,0);vw(0x4826,0);vw(0x6822,0);
  if(real){for(int i=0;i<6;i++)seg(i,0,0xFFFF,0x93);seg(1,rsi,0xFFFF,0x9B);vw(0x6808,rsi==0xF000?0xFFFF0000:rsi<<4);seg(6,0,0xFFFF,0x82);vw(0x6816,0);vw(0x4810,0xFFFF);vw(0x4812,0x3FF);
    vw(G_CR0,0x30);vw(0x6004,0x10);vw(0x6802,0);vw(G_CR4,1<<13);vw(0x6006,0);vw(G_EFER,0);vw(C_EN,en);}
  struct{u64 a,b;}PACKED d={eptp,0};asm volatile("invept %0,%1"::"m"(d),"r"(1ul):"cc");
  if(vpid){struct{u64 a,b;}PACKED e={c->id+1,0};asm volatile("invvpid %0,%1"::"m"(e),"r"(1ul):"cc");}
  memset(c->r,0,sizeof c->r);if(real)c->r[RDX]=0x600;else c->r[RSI]=rsi;c->reinject=false;}
static void skip(struct vcpu*c,struct vmexit*x){(void)c;(void)x;vw(G_RIP,vr(G_RIP)+vr(0x440C));vw(G_INTB,vr(G_INTB)&~3ul);}
static void flush(struct vcpu*c){u64 eptp=c->npt_pa|6|3<<3;struct{u64 a,b;}PACKED d={eptp,0};asm volatile("invept %0,%1"::"m"(d),"r"(1ul):"cc");
  if(vpid){struct{u64 a,b;}PACKED e={c->id+1,0};asm volatile("invvpid %0,%1"::"m"(e),"r"(1ul):"cc");}}
static u64 greg(struct vcpu*c,int i){return i==4?vr(G_RSP):c->r[i];}
static void run(struct vcpu*c,struct vmexit*x){struct vx*v=c->hw;
  if(c->reinject){vw(E_INFO,c->reinj_info);vw(E_ERR,c->reinj_err);vw(E_LEN,c->reinj_len);c->reinject=false;}
  x->kind=X_NONE;vw(0x401C,MIN(v->thr,v->vap[0x80]>>4));v->thr=0;
  if(vmx_enter(c->r,v->launched)){x->kind=X_FAIL;x->raw=0x10000|vr(0x4400);return;}
  v->launched=true;
  u32 iv=vr(0x4408);if(iv>>31){c->reinject=true;c->reinj_info=iv&~(1u<<12);c->reinj_err=vr(0x440A);c->reinj_len=vr(0x440C);}
  u32 e=vr(0x4402);x->raw=e;x->qual=vr(0x6400);
  switch(e){
  case 0:x->kind=X_INTR;if((vr(0x4404)&0x800007FF)!=0x80000202)x->kind=X_FAIL;break;
  case 1:x->kind=X_INTR;irq_window();break;case 2:x->kind=X_SHUTDOWN;break;
  case 7:x->kind=X_IRQWIN;vw(C_P1,p1);break;
  case 10:x->kind=X_CPUID;break;case 12:x->kind=X_HLT;break;
  case 28:{int cr=x->qual&15,ty=x->qual>>4&3;if(ty!=0){x->kind=X_FAIL;break;}u64 val=greg(c,x->qual>>8&15);
    if(cr==0){u64 old=vr(G_CR0),ef=vr(G_EFER);
      if(!(old>>31&1)&&(val>>31&1)&&(ef>>8&1))ef|=1<<10;if((old>>31&1)&&!(val>>31&1))ef&=~(1ul<<10);
      vw(G_EFER,ef);vw(G_CR0,val|1<<5);vw(0x6004,val);vw(C_EN,ef>>10&1?en|1<<9:en&~(1u<<9));
      // 32-Bit-PAE: beim Einschalten der Seitenverwaltung die vier Verzeichniszeiger laden
      if((val>>31&1)&&!(old>>31&1)&&!(ef>>10&1)&&(vr(G_CR4)>>5&1)){u64 p[4]={0};gpa_read(c,vr(0x6802)&0xFFFFFFE0,p,32);for(int i=0;i<4;i++)vw(0x280A+i*2,p[i]);}
      flush(c);}
    else if(cr==4&&(val>>13&1)){x->kind=X_UD;x->val=13;break;}
    else if(cr==4){vw(G_CR4,val|1<<13);vw(0x6006,val);}
    else{x->kind=X_FAIL;break;}
    skip(c,x);break;}
  case 30:x->kind=X_IO;x->port=x->qual>>16;x->size=(x->qual&7)+1;x->in=x->qual>>3&1;x->str=x->qual>>4&1;if(x->str){x->rep=x->qual>>5&1;x->asz=2<<(vr(0x440E)>>7&7);x->gla=vr(0x640A);}break;
  case 31:x->kind=X_MSR_R;break;case 32:x->kind=X_MSR_W;break;
  case 43:break;                                   // Gast lässt wieder mehr Interrupts zu
  case 48:case 49:x->kind=X_NPF;x->gpa=vr(0x2400);break;
  case 55:x->kind=X_XSETBV;break;
  case 13:skip(c,x);break;                         // INVD wird übergangen
  case 11:case 15:case 18 ... 27:case 36:case 39:case 50:case 53:x->kind=X_UD;break;
  default:x->kind=X_FAIL;}
}
static bool can(struct vcpu*c){return (vr(G_RFL)>>9&1)&&!(vr(G_INTB)&3)&&!c->reinject&&!(vr(E_INFO)>>31&1);}
static void inject(struct vcpu*c,u8 v){(void)c;vw(E_INFO,v|1u<<31);}
static void window(struct vcpu*c){(void)c;vw(C_P1,p1|1<<2);}
static void ud(struct vcpu*c,int v){(void)c;vw(E_INFO,v|3<<8|(v==13?1<<11:0)|1u<<31);vw(E_ERR,0);}
static u64 gefer(struct vcpu*c){(void)c;return vr(G_EFER);}
static void sefer(struct vcpu*c,u64 v){(void)c;vw(G_EFER,(v&0x901)|(vr(G_EFER)&0x400));}
static u64 gpat(struct vcpu*c){(void)c;return vr(G_PAT);}static void spat(struct vcpu*c,u64 v){(void)c;vw(G_PAT,v);}
static bool ifs(struct vcpu*c){(void)c;return vr(G_RFL)>>9&1;}static u64 rip(struct vcpu*c){(void)c;return vr(G_RIP);}
static u64 reg(struct vcpu*c,int w){(void)c;return w==GR_CR0?vr(G_CR0):w==GR_CR3?vr(0x6802):w==GR_CR4?vr(G_CR4):w==GR_MODE?({u32 a=vr(0x4816);a>>13&1?8:a>>14&1?4:2;}):w>=GR_SEG?vr(0x6806+(w-GR_SEG)*2):vr(G_RFL);}
static void pf(struct vcpu*c,u64 a,u32 e){c->cr2=a;WRITE_CR(2,a);vw(E_INFO,14|3<<8|1<<11|1u<<31);vw(E_ERR,e);}
static void srip(struct vcpu*c,u64 r){(void)c;vw(G_RIP,r);vw(G_INTB,vr(G_INTB)&~3ul);}static void sfl(struct vcpu*c,u64 f){(void)c;vw(G_RFL,f);}
static u8 gtpr(struct vcpu*c){return ((struct vx*)c->hw)->vap[0x80]>>4;}static void stpr(struct vcpu*c,u8 p){((struct vx*)c->hw)->vap[0x80]=p<<4;}
static void tprwin(struct vcpu*c,u8 p){((struct vx*)c->hw)->thr=p;}
// Alle Felder des Gastzustands und die veränderlichen Steuerfelder. Der Rest entsteht in create neu.
static void state(struct vcpu*c,u64*b,bool ld){struct vx*x=c->hw;
  static const u16 q[]={0x4810,0x4812,0x4824,0x4826,0x482A,C_P1,C_EN,E_INFO,E_ERR,E_LEN,0x2802,G_PAT,G_EFER,0x280A,0x280C,0x280E,0x2810,0x6004,0x6006,
    G_CR0,0x6802,G_CR4,0x6816,0x6818,0x681A,G_RSP,G_RIP,G_RFL,0x6822,0x6824,0x6826};
  load(c);u32 n=0;
#define F(f) do{if(ld)vw(f,b[n]);else b[n]=vr(f);n++;}while(0)
  for(u32 i=0;i<sizeof q/2;i++)F(q[i]);for(int i=0;i<8;i++){F(0x800+i*2);F(0x4800+i*2);F(0x4814+i*2);F(0x6806+i*2);}
  if(ld){x->vap[0x80]=b[n];x->thr=b[n+1];}else{b[n]=x->vap[0x80];b[n+1]=x->thr;}
  unload(c);}
struct hwops vmx_ops={"Intel VT-x mit EPT",init,cpuon,create,load,unload,run,can,inject,window,skip,ud,gefer,sefer,gpat,spat,ifs,rip,reg,pf,flush,srip,sfl,gtpr,stpr,tprwin,state};

struct hwops*hw;const char*hw_why="Prozessorhersteller wird nicht unterstützt.";
void hw_init(void){struct hwops*h=cpu_is_amd?&svm_ops:&vmx_ops;if(h->init(&hw_why)&&(hw_why="Die Virtualisierung lässt sich auf diesem Prozessor nicht einschalten.",h->cpu())){hw=h;kprintf("Virtualisierung: %s\n",h->name);}else kprintf("Virtualisierung: %s\n",hw_why);}
