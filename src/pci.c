#include "kv.h"
static u32 adr(struct pcidev*d,int r){return 1u<<31|d->bus<<16|d->dev<<11|d->fn<<8|(r&0xFC);}
u32 pci_r32(struct pcidev*d,int r){outl(0xCF8,adr(d,r));return inl(0xCFC);}
void pci_w32(struct pcidev*d,int r,u32 v){outl(0xCF8,adr(d,r));outl(0xCFC,v);}
u64 pci_bar(struct pcidev*d,int i){u32 b=pci_r32(d,0x10+i*4);if(b&1)return b&~3u;u64 a=b&~15u;if((b>>1&3)==2)a|=(u64)pci_r32(d,0x14+i*4)<<32;return a;}
void pci_enable(struct pcidev*d){pci_w32(d,4,(pci_r32(d,4)&0xFFFF)|0x406);}   // Speicher, Busmaster, INTx aus
void pci_scan(void(*cb)(struct pcidev*)){
  for(int b=0;b<256;b++)for(int s=0;s<32;s++)for(int f=0;f<8;f++){
    struct pcidev d={b,s,f,0,0,0};u32 id=pci_r32(&d,0);
    if((id&0xFFFF)==0xFFFF){if(!f)break;continue;}
    d.vendor=id;d.device=id>>16;d.cls=pci_r32(&d,8)>>8;cb(&d);
    if(!f&&!(pci_r32(&d,12)>>23&1))break;}
}
