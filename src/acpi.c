// ACPI: nur so viel, wie zum Ausschalten, Neustarten und für die Zeit nötig ist
#include "kv.h"
u32 pm_timer_port;static u32 pm1a,pm1b,smi;static u8 acpi_en;static int s5a=-1,s5b;
static u8 rst_space;static u64 rst_addr;static u8 rst_val;
static u8*tab(u64 a){u32 l=*(u32*)(map_phys(a,64,MAP_WB)+4);if(l>0x1000000)return 0;return map_phys(a,l,MAP_WB);}
void acpi_init(void){
  if(!boot.rsdp){for(u64 a=0xE0000;a<0x100000;a+=16)if(!memcmp((void*)a,"RSD PTR ",8)){boot.rsdp=a;break;}}
  if(!boot.rsdp){kprintf("ACPI: keine Tabellen gefunden\n");return;}
  u8*r=(u8*)boot.rsdp;bool x=r[15]>=2&&*(u64*)(r+24);
  u8*sdt=tab(x?*(u64*)(r+24):*(u32*)(r+16));if(!sdt)return;
  int es=x?8:4;u32 n=(*(u32*)(sdt+4)-36)/es;u8*f=0;madt_n=0;
  for(u32 i=0;i<n;i++){u64 a=x?*(u64*)(sdt+36+i*8):*(u32*)(sdt+36+i*4);u8*t=tab(a);if(t&&!memcmp(t,"FACP",4))f=t;
    if(t&&!memcmp(t,"APIC",4))for(u8*p=t+44,*q=t+*(u32*)(t+4);p+2<=q&&p[1]>=2&&p+p[1]<=q;p+=p[1]){u32 id=~0u;      // alle eingeschalteten Kerne
      if(!p[0]&&p[1]>=8&&(p[4]&1))id=p[3];if(p[0]==9&&p[1]>=16&&(p[8]&1))id=*(u32*)(p+4);if(id!=~0u&&madt_n<MAXCPU)madt_id[madt_n++]=id;}}
  if(!f)return;
  u32 fl=*(u32*)(f+4);
  smi=*(u32*)(f+48);acpi_en=f[52];pm1a=*(u32*)(f+64);pm1b=*(u32*)(f+68);pm_timer_port=*(u32*)(f+76);
  if(fl>=129&&(*(u32*)(f+112)>>10&1)){rst_space=f[116];rst_addr=*(u64*)(f+120);rst_val=f[128];}
  u64 da=*(u32*)(f+40);if(!da&&fl>=148)da=*(u64*)(f+140);
  u8*d=da?tab(da):0;if(!d)return;
  u32 dl=*(u32*)(d+4);
  for(u32 i=36;i+16<dl;i++)if(!memcmp(d+i,"_S5_",4)&&d[i+4]==0x12){
    u8*p=d+i+5;p+=(*p>>6)+1;p++;                      // PkgLength, Anzahl
    if(*p==0x0A)p++;s5a=*p++;if(*p==0x0A)p++;s5b=*p;break;}
}
void host_poweroff(void){
  if(pm1a&&s5a>=0){
    if(!(inw(pm1a)&1)&&smi&&acpi_en){outb(smi,acpi_en);WAIT(inw(pm1a)&1,1000);}
    outw(pm1a,(inw(pm1a)&0xC3FF)|s5a<<10|0x2000);if(pm1b)outw(pm1b,(inw(pm1b)&0xC3FF)|s5b<<10|0x2000);
    udelay(2000000);}
}
void host_reboot(void){
  if(rst_addr&&rst_space==1){outb(rst_addr,rst_val);udelay(100000);}
  if(rst_addr&&rst_space==0){*(volatile u8*)map_phys(rst_addr,1,MAP_UC)=rst_val;udelay(100000);}
  outb(0xCF9,2);udelay(100);outb(0xCF9,6);udelay(100000);
  outb(0x64,0xFE);udelay(100000);
  struct{u16 l;u64 b;}PACKED z={0,0};asm volatile("lidt %0;int3"::"m"(z));for(;;);
}
