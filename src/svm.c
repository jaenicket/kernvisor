// AMD-V (SVM) mit Nested Paging
#include "kv.h"
extern void svm_enter(u64*,u64,u64);
static u8*msrpm,*iopm;static bool flushbyasid,dassist,few;static u32 nasid;
struct sv{u8*v;};
#define V8(o)  (*(u8*)(V+(o)))
#define V16(o) (*(u16*)(V+(o)))
#define V32(o) (*(u32*)(V+(o)))
#define V64(o) (*(u64*)(V+(o)))
#define VM(c) u8*V=(c)->hw
enum{S_EFER=0x4D0,S_CR4=0x548,S_CR3=0x550,S_CR0=0x558,S_DR7=0x560,S_DR6=0x568,S_RFL=0x570,S_RIP=0x578,S_RSP=0x5D8,S_RAX=0x5F8,S_PAT=0x668};
static void pass(u32 m){u32 b;if(m<0x2000)b=m*2;else if(m>=0xC0000000&&m<0xC0002000)b=0x4000+(m-0xC0000000)*2;else return;msrpm[b/8]&=~(3<<(b%8));}
static bool init(const char**why){
  u32 r[4];cpuid(0x80000000,0,r);if(r[0]<0x8000000A){*why="Der Prozessor bietet kein AMD-V.";return false;}
  cpuid(0x80000001,0,r);if(!(r[2]>>2&1)){*why="Der Prozessor bietet kein AMD-V.";return false;}
  if(rdmsr(0xC0010114)>>4&1){*why="AMD-V (SVM) ist in der Firmware ausgeschaltet. Bitte dort aktivieren.";return false;}
  cpuid(0x8000000A,0,r);if(!(r[3]&1)){*why="Dem Prozessor fehlt Nested Paging.";return false;}
  nasid=MAX(r[1],2u);few=nasid<=MAXVM*MAXVC;          // reichen die Kennungen nicht für alle, wird bei jedem Wechsel verworfen
  flushbyasid=r[3]>>6&1;dassist=r[3]>>7&1;
  msrpm=palloc(2);memset(msrpm,0xFF,8192);iopm=palloc(3);memset(iopm,0xFF,12288);
  static const u32 p[]={0x174,0x175,0x176,0xC0000081,0xC0000082,0xC0000083,0xC0000084,0xC0000100,0xC0000101,0xC0000102};
  for(u32 i=0;i<sizeof p/4;i++)pass(p[i]);
  return true;}
static bool cpuon(void){                          // auf jedem Kern
  if(rdmsr(0xC0010114)>>4&1)return false;struct cpu*p=&cpus[cpu_id()];if(!p->hsave){p->hsave=palloc(1);p->hvmcb=palloc(1);}
  wrmsr(0xC0000080,rdmsr(0xC0000080)|1<<12);wrmsr(0xC0010117,(u64)p->hsave);asm volatile("vmsave %%rax"::"a"(p->hvmcb):"memory");return true;}
static void seg(u8*V,int o,u16 sel,u16 at,u32 lim){V16(o)=sel;V16(o+2)=at;V32(o+4)=lim;V64(o+8)=0;}
static void create(struct vcpu*c,u32 entry,u32 rsi,bool real){
  if(!c->hw)c->hw=palloc(1);VM(c);memset(V,0,PAGE);
  V32(0x0C)=1|1<<1|1<<3|1<<18|1<<22|1<<24|1u<<26|1u<<27|1<<28|1u<<31|1<<15;   // INTR NMI INIT RDPMC CPUID INVD HLT INVLPGA(26) IOIO MSR SHUTDOWN
  V32(0x10)=0x7F|1<<10|1<<11|1<<12|1<<13;                                              // VMRUN..SKINIT, MONITOR/MWAIT, XSETBV
  V64(0x40)=(u64)iopm;V64(0x48)=(u64)msrpm;V32(0x58)=(few?(u32)c->id%(nasid-1):(u32)c->id)+1;V8(0x5C)=1;
  V64(0x60)=1<<24;                          // V_INTR_MASKING
  V64(0x90)=1;V64(0xB0)=c->npt_pa;
  seg(V,0x400,0x18,0xC93,~0u);seg(V,0x410,0x10,0xA9B,~0u);seg(V,0x420,0x18,0xC93,~0u);seg(V,0x430,0x18,0xC93,~0u);
  seg(V,0x440,0x18,0xC93,~0u);seg(V,0x450,0x18,0xC93,~0u);V32(0x464)=0x1F;V64(0x468)=0x1000;
  seg(V,0x470,0,0x82,0);seg(V,0x490,0,0x8B,0xFFFF);
  V64(S_EFER)=1<<12|0x500;V64(S_CR0)=0x80000031;V64(S_CR3)=GUEST_PT;V64(S_CR4)=0x20;V64(S_DR7)=0x400;V64(S_DR6)=0xFFFF0FF0;V64(S_RFL)=2;V64(S_RIP)=entry;V64(S_PAT)=0x0007040600070406ul;
  if(real){for(int i=0;i<6;i++)seg(V,0x400+i*16,0,0x93,0xFFFF);seg(V,0x410,rsi,0x9B,0xFFFF);V64(0x418)=rsi==0xF000?0xFFFF0000:rsi<<4;V32(0x464)=0;V64(0x468)=0;V32(0x484)=0x3FF;
    V64(S_EFER)=1<<12;V64(S_CR0)=0x10;V64(S_CR3)=V64(S_CR4)=0;}
  memset(c->r,0,sizeof c->r);if(real)c->r[RDX]=0x600;else c->r[RSI]=rsi;c->reinject=false;c->cpu=cpu_id();}
static void load(struct vcpu*c){VM(c);struct cpu*p=&cpus[cpu_id()];if(c->cpu!=cpu_id()||(few&&p->cur!=c)){c->cpu=cpu_id();V8(0x5C)=1;}p->cur=c;V64(0x50)=c->tsco;}      // nach einem Kernwechsel alte Übersetzungen verwerfen
static void unload(struct vcpu*c){(void)c;}
static void skip(struct vcpu*c,struct vmexit*x){VM(c);
  if(x->raw==0x7B)V64(S_RIP)=V64(0x80);else V64(S_RIP)+=x->raw==0x78?1:x->raw==0x8D?3:2;
  V64(0x68)&=~1ul;}
static void run(struct vcpu*c,struct vmexit*x){VM(c);
  if(c->reinject){V64(0xA8)=c->reinj_info|(u64)c->reinj_err<<32;c->reinject=false;}
  V64(S_RAX)=c->r[RAX];V64(S_RSP)=c->r[RSP];
  svm_enter(c->r,(u64)V,(u64)cpus[cpu_id()].hvmcb);
  c->r[RAX]=V64(S_RAX);c->r[RSP]=V64(S_RSP);V8(0x5C)=0;V64(0xA8)=0;
  if(V64(0x88)>>31&1&&(V64(0x88)>>8&7)!=4){c->reinject=true;c->reinj_info=V64(0x88);c->reinj_err=V64(0x88)>>32;}
  u64 e=V64(0x70);x->raw=e;x->qual=V64(0x78);x->kind=X_NONE;
  switch(e){
  case 0x60:case 0x61:x->kind=X_INTR;irq_window();break;
  case 0x64:x->kind=X_IRQWIN;V32(0x0C)&=~(1u<<4);V64(0x60)&=~(1ul<<8);break;
  case 0x18:x->kind=X_CR8;V32(0)&=~(1u<<24);break;
  case 0x72:x->kind=X_CPUID;break;case 0x78:x->kind=X_HLT;break;
  case 0x7B:x->kind=X_IO;x->port=x->qual>>16;x->in=x->qual&1;x->str=x->qual>>2&1;x->size=x->qual>>4&7;if(x->str){x->rep=x->qual>>3&1;x->asz=(V16(0x412)>>9&1)&&(V64(S_EFER)>>10&1)?8:(V16(0x412)>>10&1)?4:2;int sg=x->in?0:3;
    if(x->qual>>7&7)x->asz=x->qual>>7&1?2:x->qual>>8&1?4:8;
    if(!x->in&&dassist)sg=x->qual>>10&7;else x->dec=true;           // ohne Decode Assist muss vm.c die Präfixe lesen
    x->gla=sg;}break;
  case 0x7C:x->kind=x->qual&1?X_MSR_W:X_MSR_R;break;
  case 0x7F:x->kind=X_SHUTDOWN;break;case 0x8D:x->kind=X_XSETBV;break;
  case 0x400:x->kind=X_NPF;x->gpa=V64(0x80);break;
  case 0x6F:case 0x76:case 0x7A:case 0x80 ... 0x86:case 0x8A:case 0x8B:x->kind=X_UD;break;
  default:x->kind=X_FAIL;}
}
static bool can(struct vcpu*c){VM(c);return (V64(S_RFL)>>9&1)&&!(V64(0x68)&1)&&!c->reinject&&!(V64(0xA8)>>31&1);}
static void inject(struct vcpu*c,u8 v){VM(c);V64(0xA8)=v|1ul<<31;}
static void window(struct vcpu*c){VM(c);V32(0x0C)|=1u<<4;V64(0x60)=(V64(0x60)&~(0xFul<<16))|1ul<<8|0xFul<<16|1ul<<20;}
static void ud(struct vcpu*c,int v){VM(c);V64(0xA8)=v|3<<8|(v==13?1<<11:0)|1ul<<31;}
static u64 gefer(struct vcpu*c){VM(c);return V64(S_EFER)&~(1ul<<12);}
static void sefer(struct vcpu*c,u64 v){VM(c);V64(S_EFER)=(v&0x901)|(V64(S_EFER)&0x400)|1<<12;}
static u64 gpat(struct vcpu*c){VM(c);return V64(S_PAT);}static void spat(struct vcpu*c,u64 v){VM(c);V64(S_PAT)=v;}
static bool ifs(struct vcpu*c){VM(c);return V64(S_RFL)>>9&1;}static u64 rip(struct vcpu*c){VM(c);return V64(S_RIP);}
static u64 reg(struct vcpu*c,int w){VM(c);if(w==GR_MODE)return (V16(0x412)>>9&1)&&(V64(S_EFER)>>10&1)?8:(V16(0x412)>>10&1)?4:2;if(w>=GR_SEG)return V64(0x408+(w-GR_SEG)*16);return V64(w==GR_CR0?S_CR0:w==GR_CR3?S_CR3:w==GR_CR4?S_CR4:S_RFL);}
static void pf(struct vcpu*c,u64 a,u32 e){VM(c);V64(0x640)=a;V64(0xA8)=14|3<<8|1<<11|1ul<<31|(u64)e<<32;}
static void flush(struct vcpu*c){VM(c);V8(0x5C)=1;}
static void srip(struct vcpu*c,u64 r){VM(c);V64(S_RIP)=r;V64(0x68)&=~1ul;}static void sfl(struct vcpu*c,u64 f){VM(c);V64(S_RFL)=f;}
static u8 gtpr(struct vcpu*c){VM(c);return V8(0x60)&15;}static void stpr(struct vcpu*c,u8 p){VM(c);V8(0x60)=p&15;}
static void tprwin(struct vcpu*c,u8 p){VM(c);(void)p;V32(0)|=1u<<24;}      // nächstes Schreiben von CR8 abfangen
static void state(struct vcpu*c,u64*b,bool ld){VM(c);if(!ld){memcpy(b,V,PAGE);return;}
  static const u16 q[]={0,8,0x60,0x68,0xA8};for(u32 i=0;i<sizeof q/2;i++)V64(q[i])=b[q[i]/8];memcpy(V+0x400,(u8*)b+0x400,PAGE-0x400);V8(0x5C)=1;}      // Ausstiegsgründe, wartende Interrupts, Register
struct hwops svm_ops={"AMD-V mit Nested Paging",init,cpuon,create,load,unload,run,can,inject,window,skip,ud,gefer,sefer,gpat,spat,ifs,rip,reg,pf,flush,srip,sfl,gtpr,stpr,tprwin,state};
