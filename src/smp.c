// Weitere Prozessorkerne starten und ihnen VMs geben
#include "kv.h"
struct lock kl;struct cpu cpus[MAXCPU];int ncpu=1;u32 madt_id[MAXCPU];int madt_n;
extern u8 ap_boot[],ap_boot_end[];extern u64 ap_stack;
static volatile int phase;static volatile u64 tb,ta;static volatile bool dead;
void vm_cpu_loop(void);
static i64 tsc_diff(void){                        // Vorsprung der TSC des neuen Kerns, genaueste von 64 Messungen
  i64 best=0;u64 min=~0ul;
  for(int i=0;i<64;i++){ta=0;u64 a=rdtsc();tb=a;u64 e=a+tsc_khz*100;while(!ta&&rdtsc()<e)cpu_relax();u64 b=rdtsc();if(!ta)return 1l<<60;
    if(b-a<min){min=b-a;best=(i64)(ta-(a+(b-a)/2));}}
  i64 lim=min/2+tsc_khz/1000;return best<=lim&&best>=-lim?0:best;}
void ap_main(void){                               // Einstieg jedes weiteren Kerns, noch ohne Sperre: der erste Kern wartet
  int n=ncpu;u8*st=(u8*)ap_stack;cpu_setup(n,st+16384);lapic_on();cpus[n].last=0;
  cpus[n].ok=!hw||hw->cpu();cpus[n].up=1;
  for(;;){while(!tb&&phase==1)cpu_relax();if(phase==2)wrmsr(0x10,rdtsc()+ta),phase=1;if(phase==3)break;if(phase==1&&tb){u64 t=rdtsc();tb=0;ta=t;}}
  if(!cpus[n].ok||dead)for(;;)asm volatile("cli;hlt");
  phase=4;lapic_start();lock(&kl);vm_cpu_loop();}
void smp_init(void){
  cpus[0].apic=lapic_id();cpus[0].up=cpus[0].ok=1;if(!hw||strstr(boot.cmdline,"nosmp"))return;
  char*q=strstr(boot.cmdline,"cores=");if(q&&madt_n<2)for(madt_n=0;madt_n<q[6]-'0'&&madt_n<9;madt_n++)madt_id[madt_n]=madt_n;      // für Firmware, die ihre Kerne nicht meldet
  u64 p=low_page();if(!p||madt_n<2)return;
  static u8 keep[PAGE];memcpy(keep,(void*)p,PAGE);memcpy((void*)p,ap_boot,ap_boot_end-ap_boot);
  for(int i=0;i<madt_n&&ncpu<MAXCPU;i++){u32 id=madt_id[i];if(id==cpus[0].apic)continue;
    u8*st=palloc(20);ap_stack=(u64)st+65536;int n=ncpu;cpus[n].apic=id;cpus[n].up=0;tb=ta=0;phase=1;dead=false;mb();
    lapic_ipi(id,0x4500);udelay(10000);                                  // INIT, dann zweimal STARTUP
    for(int k=0;k<2&&!cpus[n].up;k++){lapic_ipi(id,0x4600|p>>12);WAIT(cpus[n].up,k?200:20);}
    if(!cpus[n].up){kprintf("Prozessorkern %u startet nicht\n",id);lapic_ipi(id,0x4500);udelay(10000);continue;}
    i64 d=tsc_diff();if(d&&d!=1l<<60){ta=-d;phase=2;WAIT(phase==1,100);d=tsc_diff();}
    dead=d!=0;if(dead)kprintf("Prozessorkern %u: Die Uhr weicht ab, er bleibt ungenutzt\n",id);
    bool ok=cpus[n].ok&&!dead;if(!cpus[n].ok)kprintf("Prozessorkern %u: Virtualisierung nicht verfügbar\n",id);
    phase=3;if(!ok){udelay(1000);continue;}
    WAIT(phase==4,1000);ncpu++;}                                         // der neue Kern wartet jetzt auf die Sperre
  memcpy((void*)p,keep,PAGE);if(ncpu>1)kprintf("%d Prozessorkerne in Betrieb\n",ncpu);}
void smp_wake(int c){lapic_ipi(cpus[c].apic,0x40F1);}
void smp_stop(void){if(ncpu<2)return;int me=cpu_id();for(int i=0;i<ncpu;i++)if(i!=me)lapic_ipi(cpus[i].apic,0x40F2);}
void cpu_nap(void){struct cpu*p=&cpus[cpu_id()];p->idle=1;unlock(&kl);cpu_idle();lock(&kl);p->idle=0;}
