// Interner Zustand einer VM, gemeinsam für vm.c und pcdev.c
#pragma once
#include "kv.h"
struct pic{u8 irr,isr,imr,lines,base,icw,elcr;bool init,rdisr,icw4,aeoi;};
struct pitc{u16 reload,latch;u8 mode,rw,wlo;bool wphase,rphase,latched,armed;u64 start,next;};
struct ide{u8 feat,err,ns,lbal,cyl,cyh,dh,st,ctl,key,asc;bool pkt,ua,quiet;u32 pos,end,fill;u64 lba;u32 left;u16 lim;u8 cdb[12];u8*buf;};
enum{P_HOST,P_ISA,P_IDE,P_VGA,P_VBLK,P_NET,P_PM,P_VBLK2,P_NET2,P_N,P_BAL=P_N};              // P_BAL liegt nicht in cfg, sondern in b.cfg
#define P_DSK(k) ((k)?P_VBLK2:P_VBLK)                          // Festplatte k und Netzwerkkarte k einer VM (0 oder 1)
#define P_NIC(k) ((k)?P_NET2:P_NET)
struct vdsk{u64 lba,sect;u32 qpfn;u16 qlast;u8 st,isr;u32 feat;bool busy,again;u8*buf;};      // lba, sect: Lage im Datenspeicher, sect 0: nicht vorhanden. Der Rest gehört zu virtio-blk
struct vnic{bool on;u32 q[2];u16 last[2],sel;u8 st,isr;u32 feat;struct e1k*e1k;u64 bar;u8 eff[6];};    // Zustand von virtio-net oder der Intel-Karte. eff: zuletzt vom Gast benutzte Absenderadresse, falls er fremde Adressen senden darf
struct lapic{bool on;u8 id;u16 mhz;u32 irr[8],isr[8],tmr[8];u32 svr,tpr,ldr,dfr,icr,icr2,esr,tdcr,tmict,lvt[6];u64 start,next,dead;};
struct ioapic{u8 sel,id;u32 irr,lines;u64 rte[24];};
struct ata{u8 feat,err,dh,st,ctl,mult[2],blk,op,dv;bool dma;u16 ns,l[3];u8*buf;u32 pos,end;u64 lba;u32 left;u8 bm[16];};   // Erster IDE-Kanal. dv: Festplatte, für die der laufende Befehl gilt
struct mouse{u8 rate,res,wait,id,btn,lbtn,k0,k1;bool on,remote;int x,y,z;};
struct ahcip{u64 clb,fb;u32 is,ie,cmd,tfd,sig,ssts,sctl,serr,sact,ci;};     // ein AHCI-Port
struct ahci{u64 abar;u32 ghc,is;struct ahcip p[2];u8*buf;};                 // AHCI-Controller einer VM (zwei Ports); abar: Lage der Register im Gastspeicher
struct vball{bool on;u8 st,isr,sel;u32 feat,q[5];u16 last[5];u32 num,act,press;u64 given;u8 cfg[256];};   // Ballon. num: so viele Seiten soll der Gast hergeben, act: so viele hält er zurück, press: Anteil wegen knappem Speicher, given: insgesamt zurückgegeben
struct vm;
struct vc{struct vcpu c;struct lapic la;struct vm*v;int n;       // ein virtueller Prozessor
  bool idle,halt,wait;       // idle: wartet auf Interrupt, halt: für immer angehalten, wait: wartet auf den Startbefehl (SIPI)
  int cpu;volatile bool out; // vrt: gewichtete Rechenzeit für den Scheduler. cpu: Kern+1, der ihn gerade bearbeitet. out: dieser Kern hält dabei die Sperre nicht
  u8 boot,sipi;bool flush;u64 vrt;u32 seen;};      // boot: vor dem nächsten Lauf neu einrichten (1 Linux, 2 Firmware, 3 Start durch SIPI)
struct vm{
  struct vc*cur;struct vc vc[MAXVC];int nv;u32 gen;u64*npt;bool trk;   // cur: Prozessor, dessen Ausstieg gerade behandelt wird. gen zählt jeden Neuanfang
  int idx,state;bool pause,woke;u32 entry,esi;      // pause: kein Kern rechnet weiter an dieser VM. woke: gerade fortgesetzt, das mitgelieferte Linux stellt dann seine Uhr
  char err[80];u64*fr;u32 nfr;u32 owned;u64 mem,hi;u8 fw;bool fresh,uefi;   // owned: eigene 4-KiB-Seiten (ohne die geteilte Nullseite). fr: je 2 MiB die Nullseite, ein ganzer Rahmen oder Seitentabelle|1
  struct pic pic[2];struct pitc pit[3];u8 p61;u8 cmos;u8 cram[128];
  u8 ier,lcr,mcr,scr,fcr;u8 dll,dlm;bool thre;u8 rx[2048];u32 rh,rt;
  u32 pcia;u8 cfg[P_N][256];
  u16 plev;struct blk*dev;struct vdsk d[2];struct vnic n[2];u64 nrx,ntx,drd,dwr,cbusy;u64 ntok,ntok_t,ntok_r,ntok_r_t;u32 ip4;char host[32];   // Token-Eimer für die Bandbreitengrenze, je Richtung (ohne _r: ausgehend, mit _r: ankommend). ip4: zuletzt beobachtete IPv4-Adresse des Gastes
  // Firmware-Gäste
  u64 rom,rom2,junk,vram[8];u32 vbar;u8 flst,flmode,flpend,fllock;u64 fldue,fllast;
  u16 fwsel;u32 fwoff;
  struct ioapic ioa;struct ata ata;struct mouse ms;u64 mtrr[32],rtcn;u32 rtcs;
  u16 kq[64];u32 kh,kt;u8 kctr,kwait,kbwait;u8 tq[256];u32 th,tt;u64 tnext;bool kscan;      // kq: im Tastaturcontroller, tq: noch in der Tastatur, kscan: Tastatur meldet Tasten
  u16 dispi[11],dix;u8 dac[768];u16 dacw,dacr;u8 crtc[256],ci,seq[8],si,gc[16],gi,attr[32],ai,misc;bool aff;
  struct ide ide;struct blk*cd;u64 cdlba,cdsect;struct ahci ah;
  struct term term;bool wantreset;u16 pmsts,pmen,pmcnt;bool pmsb;u64 downt;u64 t0,busy,winbusy;u32 pct;u64 capt,capus;
  struct vball b;      // Neues nur hier anhängen: Ein festgehaltener Zustand aus 0.58 und früher endet davor und bleibt lesbar
};
#define VMSZ_OLD ALIGN_UP(__builtin_offsetof(struct vm,b),_Alignof(struct vm))
_Static_assert(VMSZ_OLD==0x4dc0,"Aufbau von struct vm passt nicht mehr zu festgehaltenen Zuständen aus 0.58");
static inline u8*pcfg(struct vm*v,int d){return d==P_BAL?v->b.cfg:v->cfg[d];}
void bal_reset(struct vm*); u32 bal_r(struct vm*,int o,int sz); void bal_w(struct vm*,int o,u32 x,int sz),bal_tick(void),vm_quiet(struct vm*); u32 fr_give(struct vm*,u32 j,u32 c,u32 n);
static inline bool is_ram(struct vm*v,u64 g){return g<v->mem||(g>=1ul<<32&&g-(1ul<<32)<v->hi);}      // mem: RAM ab 0 (höchstens 3 GB), hi: der Rest ab 4 GB
const char*flash_setup(struct vm*,u8*img); void flash_end(struct vm*,bool off),flash_tick(struct vm*,u64 now); void*flash_mem(struct vm*,u32*n); u32 mod_find(const char*); bool flash_page(struct vm*,u64 gpa); void tpm_reset(struct vm*,bool fresh),tpm_stop(int),tpm_resumed(struct vm*),*tpm_mem(struct vm*,u32*n); bool tpm_page(struct vm*,u64 gpa); void tpm_io(struct vm*,u64 gpa,int sz,u64*x,bool wr); void flash_io(struct vm*,u64 gpa,int sz,u64*x,bool wr);
bool gcopy(struct vm*,u64 gpa,void*,u64 n,bool wr);
void line(struct vm*,int irq,bool on);
void pline(struct vm*,int dev,bool on);                      // Interruptleitung eines PCI-Geräts, mehrere Geräte dürfen sich eine teilen
bool disk_rw(struct vm*,int k,u64 lba,u32 n,void*buf,bool wr); bool disk_flush(struct vm*,int k);
static inline bool vm_takes(struct vm*v){return v&&(v->state==VM_RUN||v->state==VM_SAVE);}   // Eingaben zählen auch, während die VM für Snapshot oder Umzug kurz stillsteht
struct vm*vm_get(int i); void vm_wait_out(struct vm*); void trk_mark(struct vm*,u64 off,u64 n),trk_end(struct vm*); bool trk_fault(struct vm*,u64 gpa);   // trk: geänderte Teile des Arbeitsspeichers werden für einen Umzug gesammelt
void npt_map(struct vm*,u64 gpa,u64 hpa); void npt_flush(struct vm*); void kick(struct vc*);
void pc_reset(struct vm*);                                   // Gerätezustand nach dem Einschalten
const char*pc_setup(struct vm*,u8*bios,u64 blen);            // Speicher für den Firmware-Start
bool pc_in(struct vm*,u16 p,int sz,u32*r); bool pc_out(struct vm*,u16 p,u32 x,int sz);
void k_tick(struct vm*,u64 t); void pm_tick(struct vm*,u64 t); bool pm_button(struct vm*);   // Energieverwaltung (ACPI)
void pc_release(struct vm*); void pc_media(struct vm*);
const char*sus_begin(struct vm*); const char*vm_prepare(struct vm*); void vm_release(struct vm*); bool vm_used(struct vm*);   // Speicher belegen, freigeben; rechnet noch ein Kern an der VM?
int pc_parts(struct vm*,void**p,u32*n); void pc_remap(struct vm*); void flash_map(struct vm*);  // Gerätepuffer (höchstens 8), Speicher der Geräte wieder einblenden
void*e1k_mem(struct vm*,int k,u32*n);
u32 pc_cdread(struct vm*,u64 gpa,u32 n);                      // liest höchstens n Bytes des laufenden CD-Blocks
bool xlate(struct vm*,u64 lin,bool wr,u64*gpa);
void la_reset(struct vm*); void la_tick(struct vm*,u64 t); u64 la_deadline(struct vm*,bool wr,u64); bool la_extint(struct vm*); int la_pend(struct vm*,int*blocked); void la_ack(struct vm*,int vec);
void io_line(struct vm*,int irq,bool on); bool mmio_page(struct vm*,u64 gpa); bool mmio(struct vm*,u64 gpa); bool cr8_write(struct vm*);
void rtc_tick(struct vm*,u64 t); u32 pc_hdrw(struct vm*,u64 gpa,u32 n,bool wr);              // Festplattendaten am Port 1F0 blockweise
void e1k_reset(struct vm*,int k); u32 e1k_r(struct vm*,int k,u32); void e1k_w(struct vm*,int k,u32,u32); u32 e1k_ior(struct vm*,int k,int); void e1k_iow(struct vm*,int k,int,u32); bool e1k_rx(struct vm*,int k,const u8*,u32);
void ahci_reset(struct vm*); u32 ahci_r(struct vm*,u32 off); void ahci_w(struct vm*,u32 off,u32 x);
void vnet_reset(struct vm*,int k); u32 vnet_r(struct vm*,int k,int o,int sz); void vnet_w(struct vm*,int k,int o,u32 x);   // Netzwerkkarte
const u8*port_mac(int p); int port_net(int p);                // Anschluss am Switch: Nummer der VM, für die zweite Karte plus MAXVM
