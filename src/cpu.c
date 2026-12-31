// Prozessor, Interrupts, Zeit
#include "kv.h"
u64 tsc_khz=1000000;char cpu_name[49];bool cpu_is_amd;
extern u64 stubs[256];extern u8 ist_top[];
struct tss{u32 r0;u64 rsp[3];u64 r1;u64 ist[7];u64 r2;u16 r3,iomap;}PACKED;
GATE u8 idt_bytes[4096] __attribute__((aligned(4096)));GATE u8 gate_stk[GATESTK] __attribute__((aligned(4096)));     // gate_stk: Einstieg aus Ring 3. Nur ein Kern zugleich rechnet dort
GATE static struct tss tsss[MAXCPU] __attribute__((aligned(16)));
static volatile u64 ticks;static u64 tsc0;

static bool x2;static u64 lapic=0xFEE00000;
static void lw(u32 r,u32 v){if(x2)wrmsr(0x800+(r>>4),v);else mw32(lapic+r,v);}
static u32 lr(u32 r){return x2?(u32)rdmsr(0x800+(r>>4)):mr32(lapic+r);}

void isr(struct frame*f){
  bool u=f->cs&3&&f->vec!=2&&f->vec!=8&&f->vec!=18;  // aus Ring 3. Meldungen der Hardware selbst gelten immer dem Kernel
  if(u&&(f->vec<32||f->vec==0x80))tpm_trap(f);
  if(f->vec==32){ticks++;lw(0xB0,0);if(u)tpm_trap(f);return;}
  if(f->vec==2){kprintf("NMI empfangen\n");return;}
  if(f->vec<32)panic("Ausnahme %lu (Fehlercode %lx)\nRIP %lx  RSP %lx  CR2 %lx\nRAX %lx RBX %lx RCX %lx RDX %lx\nRSI %lx RDI %lx RBP %lx",
    f->vec,f->err,f->rip,f->rsp,READ_CR(2),f->rax,f->rbx,f->rcx,f->rdx,f->rsi,f->rdi,f->rbp);
  if(f->vec==0xF2)for(;;)asm volatile("cli;hlt");      // ein anderer Kern hält den Rechner an
  if(f->vec!=0xFF)lw(0xB0,0);
}
static void lidt(void){struct{u16 l;u64 b;}PACKED d={4095,(u64)idt_bytes};asm volatile("lidt %0"::"m"(d));}
void cpu_setup(int n,u8*ist){                     // je Kern: eigenes TSS, gemeinsame IDT, Speichertypen
  struct tss*t=&tsss[n];t->ist[0]=(u64)ist;t->rsp[0]=(u64)gate_stk+GATESTK;t->iomap=104;
  u64 b=(u64)t;u64*g=(u64*)gdt_bytes+3+n*2;
  g[0]=103|(b&0xFFFFFF)<<16|0x89ul<<40|(b>>24&0xFF)<<56;g[1]=b>>32;
  asm volatile("ltr %w0"::"r"(0x18+n*16));lidt();
  wrmsr(0x277,0x0007040100070406ul);        // PAT: Eintrag 4 = Write-Combining
  // Was die Firmware für Ring 3 eingeschaltet haben könnte: SYSCALL, SYSENTER, RDPMC, WRFSBASE. SMEP und SMAP passen nicht zu gemeinsamen Seiten.
  wrmsr(0xC0000080,rdmsr(0xC0000080)&~1ul);wrmsr(0x174,0);asm volatile("mov %0,%%cr4"::"r"(READ_CR(4)&~(1ul<<8|1ul<<16|1ul<<20|1ul<<21)));}
u64 cpu_ist(int n){return tsss[n].ist[0];}
u64 tss_base(int n){return (u64)&tsss[n];}
void cpu_init(void){
  for(int i=0;i<256;i++){u64 a=stubs[i];u64*e=(u64*)(idt_bytes+i*16);
    e[0]=(a&0xFFFF)|8ul<<16|(u64)(i==8||i==2||i==18?1:0)<<32|(i==0x80?0xEEul:0x8Eul)<<40|(a>>16&0xFFFF)<<48;e[1]=a>>32;}
  cpu_setup(0,ist_top);
  u32 r[4];cpuid(0,0,r);cpu_is_amd=r[1]==0x68747541||r[1]==0x6F677948;
  for(int i=0;i<3;i++)cpuid(0x80000002+i,0,(u32*)(cpu_name+i*16));
  char*s=cpu_name;while(*s==' ')s++;memmove(cpu_name,s,strlen(s)+1);
  // alten PIC umlenken und vollständig sperren
  outb(0x20,0x11);outb(0xA0,0x11);outb(0x21,0xE0);outb(0xA1,0xE8);outb(0x21,4);outb(0xA1,2);outb(0x21,1);outb(0xA1,1);outb(0x21,0xFF);outb(0xA1,0xFF);
}
// Zählerstand des ACPI-Timers mit passendem TSC-Wert. Von vielen Versuchen zählt der kürzeste: Unterbricht die Firmware (SMI) oder
// ein anderer Rechner auf demselben Host das Ablesen, verfälscht das sonst die Taktfrequenz.
static u32 pm_at(u16 p,u64*t){u64 b=~0ul;u32 v=0;for(int i=0;i<60;i++){u64 a=rdtsc();u32 x=inl(p)&0xFFFFFF;u64 e=rdtsc()-a;if(e<b){b=e;v=x;*t=a+e/2;}}return v;}
static u64 via_pm(void){
  u16 p=pm_timer_port;if(!p)return 0;
  u32 a=inl(p)&0xFFFFFF,b=a;for(int i=0;i<1000000&&b==a;i++)b=inl(p)&0xFFFFFF;
  if(a==b)return 0;
  u64 t,e;a=pm_at(p,&t);do b=inl(p);while(((b-a)&0xFFFFFF)<178977);             // 50 ms
  b=pm_at(p,&e);return (e-t)*3579545/((b-a)&0xFFFFFF)/1000;}
static u64 via_pit(void){
  outb(0x61,(inb(0x61)&~2)|1);outb(0x43,0xB0);outb(0x42,0x9B);outb(0x42,0xE8);  // 59547 Takte
  u64 t=rdtsc();u32 n=0;while(!(inb(0x61)&0x20))if(++n>50000000)return 0;
  return (rdtsc()-t)*1193182/59547/1000;}
static u32 per;
void lapic_on(void){                              // APIC dieses Kerns einschalten, im selben Modus wie beim ersten Kern
  u64 m=rdmsr(0x1B)|1<<11|(x2?1<<10:0);if(m!=rdmsr(0x1B))wrmsr(0x1B,m);
  lw(0xF0,0x1FF);lw(0x80,0);lw(0x350,0x10000);lw(0x360,0x10000);lw(0x3E0,3);lw(0x320,0x10000);lw(0x380,~0u);}
void lapic_start(void){lw(0x320,0x20000|32);lw(0x380,per);}           // 1000 Takte je Sekunde
u32 lapic_id(void){u32 i=lr(0x20);return x2?i:i>>24;}
void lapic_ipi(u32 a,u32 cmd){                    // Nachricht an einen anderen Kern
  if(x2){mb();wrmsr(0x830,(u64)a<<32|cmd);return;}if(a>254)return;
  while(lr(0x300)>>12&1)cpu_relax();lw(0x310,a<<24);lw(0x300,cmd);}
void timer_init(void){
  u32 r[4]={0};cpuid(0,0,r);u64 k=0;const char*q="CPUID";
  if(!cpu_is_amd&&r[0]>=0x15){cpuid(0x15,0,r);if(r[0]&&r[1]&&r[2])k=(u64)r[2]*r[1]/r[0]/1000;}
  if(!k){k=via_pm();q="ACPI-Timer";}
  if(!k){k=via_pit();q="PIT";}
  if(!k)panic("Keine Zeitquelle zum Abgleich der TSC gefunden");
  tsc_khz=k;tsc0=rdtsc();
  kprintf("TSC: %lu MHz (%s)\n",k/1000,q);
  u64 m=rdmsr(0x1B);x2=m>>10&1;if(!(m>>11&1)){m|=1<<11;wrmsr(0x1B,m);}
  lapic=m&0xFFFFFF000ul;if(!x2)map_phys(lapic,PAGE,MAP_UC);
  lapic_on();udelay(20000);
  per=(~0u-lr(0x390))/20;lw(0x380,0);
  if(!per)panic("Lokaler APIC-Timer läuft nicht");
  lapic_start();
}
u64 now_us(void){u64 d=rdtsc()-tsc0;return d/tsc_khz*1000+d%tsc_khz*1000/tsc_khz;}
void udelay(u64 u){u64 e=rdtsc()+u*tsc_khz/1000;while(rdtsc()<e)cpu_relax();}
void cpu_idle(void){asm volatile("sti;hlt;cli":::"memory");}
void irq_window(void){asm volatile("sti;nop;nop;cli":::"memory");}
