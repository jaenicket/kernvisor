// KernVisor - gemeinsame Deklarationen
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdbool.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int32_t i32; typedef int64_t i64;
#define KV_VERSION "0.67"
#define PAGE 4096ul
#define FRAME 0x200000ul
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ALIGN_UP(x,a) (((x)+(a)-1)&~((u64)(a)-1))
#define PACKED __attribute__((packed))

// ---- CPU-Zugriffe
static inline void outb(u16 p,u8 v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline void outw(u16 p,u16 v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static inline void outl(u16 p,u32 v){asm volatile("outl %0,%1"::"a"(v),"Nd"(p));}
static inline u8 inb(u16 p){u8 v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u16 inw(u16 p){u16 v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u32 inl(u16 p){u32 v;asm volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u64 rdmsr(u32 m){u32 a,d;asm volatile("rdmsr":"=a"(a),"=d"(d):"c"(m));return a|(u64)d<<32;}
static inline void wrmsr(u32 m,u64 v){asm volatile("wrmsr"::"c"(m),"a"((u32)v),"d"((u32)(v>>32)));}
static inline u64 rdtsc(void){u32 a,d;asm volatile("lfence;rdtsc":"=a"(a),"=d"(d));return a|(u64)d<<32;}
static inline void cpuid(u32 l,u32 s,u32 r[4]){asm volatile("cpuid":"=a"(r[0]),"=b"(r[1]),"=c"(r[2]),"=d"(r[3]):"a"(l),"c"(s));}
static inline void mb(void){asm volatile("mfence":::"memory");}
static inline void barrier(void){asm volatile("":::"memory");}
static inline void cpu_relax(void){asm volatile("pause");}
#define READ_CR(n) ({u64 _v;asm volatile("mov %%cr" #n ",%0":"=r"(_v));_v;})
#define WRITE_CR(n,v) asm volatile("mov %0,%%cr" #n::"r"((u64)(v)):"memory")
#define READ_DR(n) ({u64 _v;asm volatile("mov %%db" #n ",%0":"=r"(_v));_v;})
#define WRITE_DR(n,v) asm volatile("mov %0,%%db" #n::"r"((u64)(v)))
static inline u32 mr32(u64 a){return *(volatile u32*)a;}
static inline void mw32(u64 a,u32 v){*(volatile u32*)a=v;}
static inline void mw64(u64 a,u64 v){*(volatile u32*)a=(u32)v;*(volatile u32*)(a+4)=(u32)(v>>32);}

// ---- lib.c
#define strlcpy kv_strlcpy                        // eigener Name neben <string.h>
void *memset(void*,int,size_t); void *memcpy(void*,const void*,size_t); void *memmove(void*,const void*,size_t);
int memcmp(const void*,const void*,size_t); size_t strlen(const char*); int strcmp(const char*,const char*);
char *strstr(const char*,const char*); void strlcpy(char*,const char*,size_t);
int vsnprintf(char*,size_t,const char*,va_list);
int snprintf(char*,size_t,const char*,...) __attribute__((format(printf,3,4)));
void kprintf(const char*,...) __attribute__((format(printf,1,2)));
void panic(const char*,...) __attribute__((noreturn,format(printf,1,2)));
u32 crc32(const void*,size_t);
u64 rnd64(void);
extern char klog[]; extern u32 klog_len; void klog_clear(void);
int klog_pop(char*o,u32 max); void syslog_tick(u64 t);     // eine fertige Protokollzeile entnehmen; Versand an einen Server im Netz

// ---- cpu.c
extern u64 tsc_khz;
extern char cpu_name[49];
extern bool cpu_is_amd;
extern u8 gdt_bytes[]; extern u8 idt_bytes[];
struct frame{u64 r15,r14,r13,r12,r11,r10,r9,r8,rdi,rsi,rbp,rbx,rdx,rcx,rax,vec,err,rip,cs,rfl,rsp,ss;};
#define GATE __attribute__((section(".gate")))      // bleibt eingeblendet, während das TPM rechnet
#define GATESTK 8192
extern u8 gate_stk[GATESTK]; u64 cpu_ist(int n); void tpm_trap(struct frame*);
void cpu_init(void); void timer_init(void);
u64 now_us(void); void udelay(u64); 
void cpu_idle(void);                 // schläft bis zum nächsten Timer-Takt
void irq_window(void);               // lässt anstehende Host-Interrupts zu
#define WAIT(cond,ms) ({u64 _e=now_us()+(ms)*1000ul;bool _ok;while(!(_ok=(cond))&&now_us()<_e)cpu_relax();_ok||(cond);})

// ---- smp.c : mehrere Prozessorkerne
// Eine große Sperre schützt den ganzen Kernel. Ein Kern gibt sie nur ab, während ein Gast rechnet, eine Festplatte arbeitet oder er schläft.
#define MAXCPU 32
struct lock{volatile u32 next,cur,held;};
extern u64 tsc_khz;
// Reihum nach gezogener Nummer. Läuft KernVisor selbst als VM, kann der Nächste gerade ohne Prozessor sein. Bleibt die Sperre deshalb rund 15 Mikrosekunden
// frei, darf ein späterer Kern überholen. Die übersprungenen Nummern sind dann alle an der Reihe, und wer zuerst zugreift, bekommt die Sperre.
static inline void lock(struct lock*l){u32 t=1,seen=0;u64 since=0;asm volatile("lock xaddl %0,%1":"+r"(t),"+m"(l->next)::"memory","cc");
  for(;;){if(!l->held){u32 c=l->cur;bool my=(i32)(c-t)>=0;
      if(!my){u64 n=rdtsc();if(!since||c!=seen){since=n;seen=c;}else my=n-since>tsc_khz/64;}
      if(my){u32 h=1;asm volatile("xchgl %0,%1":"+r"(h),"+m"(l->held)::"memory");if(!h)break;}}
    cpu_relax();}
  if((i32)(t-l->cur)>=0)l->cur=t+1;}
static inline void unlock(struct lock*l){barrier();l->held=0;}
static inline bool trylock(struct lock*l){u32 h=1;if(!l->held)asm volatile("xchgl %0,%1":"+r"(h),"+m"(l->held)::"memory");return !h;}      // nur wenn gerade frei, ohne Nummer
extern struct lock kl; extern int ncpu;      // ncpu: Kerne, die VMs ausführen können
static inline int cpu_id(void){u16 t;asm volatile("str %0":"=r"(t));return (t-0x18)>>4;}   // jeder Kern hat sein eigenes TSS
struct cpu{u32 apic;volatile u8 up,idle;u8 ok;int vm;struct vcpu*last,*cur;void*hsave,*hvmcb,*vmxon;};
extern struct cpu cpus[MAXCPU];
extern u32 madt_id[MAXCPU]; extern int madt_n;
void smp_init(void); void smp_wake(int cpu); void smp_stop(void); void cpu_nap(void);   // cpu_nap: schlafen, ohne die Sperre zu halten
void cpu_setup(int n,u8*ist); void lapic_on(void); void lapic_ipi(u32 apic,u32 cmd); u32 lapic_id(void); void lapic_start(void);
u64 low_page(void);

// ---- mem.c
struct mbinfo { char cmdline[256]; u64 rsdp; struct{u64 start,end;char name[32];} mod[8]; int nmod;
  u64 fb; u32 fbw,fbh,fbpitch; u8 fbbpp,fbtype,rpos,gpos,bpos; };
extern struct mbinfo boot;
void mem_init(u64 mbi);
u64 frame_alloc(void); void frame_free(u64);
struct vm; u64 mem_zero(void),mem_pages(void),mem_frames(void),page_alloc(void); void page_free(u64);
// Gastspeicher in Stücken zu 2 MiB: leer, am Stück oder in 4-KiB-Seiten. j: Nummer des Stücks, c: Seite darin
bool shared(struct vm*,u32 j); u64 whole(struct vm*,u32 j),page_at(struct vm*,u32 j,u32 c),own(struct vm*,u32 j,u32 c); void reshare(struct vm*,u32 j),fr_map(struct vm*,u32 j),fr_get(struct vm*,u32 j,u32 off,u32 n,void*); bool fr_put(struct vm*,u32 j,u32 off,u32 n,const void*); u64*trk_leaf(struct vm*,u32 j);
void *palloc(int pages);             // zusammenhängend, genullt, unter 4 GiB
u64 mem_total(void); u64 mem_free(void); u64 mem_committed(void); u64 vm_own_mb(int); bool mem_may_grow(struct vm*,u32 n);
const char*pool_set(const char*name,u32 reserve,u32 limit),*pool_join(int vm,const char*name); void pool_sum(const char*name,u64*used,u64*zu);   // Ressourcenpools: Werte setzen, VM zuordnen, belegter und zugesagter Speicher in MB
enum {MAP_WB,MAP_UC,MAP_WC};
void *map_phys(u64 pa,u64 len,int type);

// ---- acpi.c
void acpi_init(void); extern u32 pm_timer_port; 
void host_poweroff(void); void host_reboot(void) __attribute__((noreturn));

// ---- pci.c
struct pcidev { u8 bus,dev,fn; u16 vendor,device; u32 cls; };
u32 pci_r32(struct pcidev*,int); void pci_w32(struct pcidev*,int,u32);
u64 pci_bar(struct pcidev*,int); void pci_enable(struct pcidev*);
void pci_scan(void (*cb)(struct pcidev*));

// ---- crypto.c
void sha256(const void*,u64,u8 out[32]); void pbkdf2(const char*pw,const u8 salt[16],u32 iter,u8 out[32]);
bool equal_ct(const void*,const void*,u32); void rnd_stir(u64); void rnd_bytes(void*,u32);

// ---- nic.c / net.c / web.c
struct nic { char name[40]; u8 mac[6]; void *priv; bool on,was; bool (*link)(struct nic*);        // on: hat gerade Verbindung, was: hatte seit dem Start schon einmal Verbindung
  bool (*tx)(struct nic*,const void*,u32); u32 (*rx)(struct nic*,u8*); };   // rx: 0 = nichts da, 1 = verworfen
extern struct nic *nics[4]; extern int nnics; extern struct nic *uplink; extern u32 host_ip; extern u8 host_mac[6];
void nic_probe(struct pcidev*);
enum { H6_OFF,H6_AUTO,H6_FIXED,H6_DHCP };                                  // IPv6 des Hosts: aus, vom Router (mit DHCPv6, wenn er es ansagt), feste Adresse, immer DHCPv6
struct hostnet { u8 fixed,v6; u16 vlan; u32 ip,mask,gw; u8 plen,ip6[16],gw6[16]; };                     // Netzwerk des Hosts mit der Weboberfläche
extern struct hostnet hnet; extern u32 net_backs;                           // gültige Einstellungen, Zahl der Rückkehren zu den alten
const char *net_check(struct hostnet*,const char*ip,const char*mask,const char*gw); bool net_set(const struct hostnet*);   // prüfen, fest übernehmen
void net_try(const struct hostnet*); void net_confirm(void); u32 net_trial(void);   // zur Probe: ohne net_confirm gelten nach drei Minuten wieder die alten
void net_init(void); void net_apply(void); void net_poll(void); bool net_tick(void);
const char *net_check6(struct hostnet*,const char*ip6,const char*gw6); const char *ip6_note(void); void ip6_str(const u8*,char o[46]); void net_status(char*,u32); bool net_url(char o[64]); bool ip6_get(int k,char o[46]); void ip_str(u32,char*);
extern u8 cert_fp[32]; extern bool cert_ok;       // Fingerabdruck des Zertifikats
u32 rtc_sec(void);                              // Uhrzeit des Rechners in Sekunden seit 1970
u32 day_no(u32 y,u32 m,u32 d);                   // Tage seit 1970
void rtc_set(u32 utc);                          // Uhr des Rechners stellen
#define BUILD_DAY 20813u                        // 26.12.2026: eine Uhr, die davor steht, ist nicht gestellt
// clock.c: Uhr des Hosts in Weltzeit (UTC), auf Wunsch mit einem Zeitserver abgeglichen
enum { DST_NONE,DST_EU,DST_US };                // Regel für die Sommerzeit
u32 clock_sec(void),clock_local(u32 utc),clock_utc(u32 local); i32 clock_age(void);   // clock_age: Sekunden seit dem letzten Abgleich oder -1
int log_stamp(char o[24]);                       // jetzige Ortszeit als "[TT.MM.JJJJ HH:MM:SS] " für das Protokoll, liefert die Länge
const char *clock_setup(i32 off,u32 dst,bool on,const char*server);
void clock_restart(void),clock_tick(u64 t),clock_udp(const u8*from,u16 sp,u16 dp,const u8*b,u32 n);
// Eigene Verbindungen des Hosts. Adressen haben immer 16 Bytes, eine IPv4-Adresse steht darin als ::ffff:a.b.c.d (RFC 4291)
bool net_num(const char*s,u8*a); void net_str(const u8*a,char o[46]); bool net_from(const u8*to),net_is_me(const u8*a);   // net_from: Der Host hat eine passende eigene Adresse
int net_route(const u8*to,u8 mac[6]);                                       // 1: mac ist bekannt, 0: gefragt, gleich noch einmal, -1: kein Weg, -2: niemand antwortet
bool net_ask(int k,u8*srv,bool*v6);                                         // k-ter Weg der Namensauflösung: DNS-Server und ob nach einer IPv6-Adresse gefragt wird
void net_udp(const u8*mac,const u8*to,u16 sp,u16 dp,const void*b,u32 n);
u32 rtc_day(void);                              // Tage seit 1970
void web_setpw(const char*);                    // Passwort des Kontos admin

// ---- con.c : logischer Bildschirm 80x25
#define COLS 80
#define ROWS 25
void con_init(void); void con_render(void);
void con_clear(u8 attr);
int  con_put(int x,int y,u8 attr,const char *utf8);       // liefert Endspalte
int  con_printf(int x,int y,u8 attr,const char *fmt,...) __attribute__((format(printf,4,5)));
void con_fill(int x,int y,int w,int h,u8 attr);
void con_box(int x,int y,int w,int h,u8 attr,const char*title);
void con_cell(int x,int y,u8 ch,u8 attr);
void con_image(u32 w,u32 h,void(*row)(void*,u32 y,u32*out),void*ctx); // w=0: zurück zum Text
void con_cursor(int x,int y);                             // x<0: aus
extern bool con_serial; extern bool con_early;
void con_log(const char*);
u8 uni2cp(u32 u);
void serial_putc(char c); int serial_getc(void);
// Terminal eines Gastes
struct term { u8 ch[ROWS-1][COLS]; u8 at[ROWS-1][COLS]; int x,y,sx,sy,top,bot; u8 attr; bool wrap,cur,rev,bold; u8 fg,bg;
  int st; int par[8]; int np; bool priv; u32 u; int ulen; void (*reply)(void*,const char*); void *ctx; };
void term_reset(struct term*); void term_putc(struct term*,u8); void term_draw(struct term*,int y0);

// ---- input.c
enum { K_F1=0x1001,K_F2,K_F3,K_F4,K_F5,K_F6,K_F7,K_F8,K_F9,K_F10,K_F11,K_F12,
       K_UP=0x1101,K_DOWN,K_LEFT,K_RIGHT,K_HOME,K_END,K_PGUP,K_PGDN,K_DEL,K_INS };
extern int kbd_layout;               // 0=DE 1=US
void input_init(void); void input_poll(void);
void input_scancode(u8 code,bool ext,bool up);
extern void (*raw_key)(u8 code,bool ext,bool up);  // direkte Weitergabe an einen Gast
bool char2sc(int key,u8*code,bool*ext,bool*shift,bool*ctrl);
int  key_get(void);                  // 0 = keine Taste
void xhci_probe(struct pcidev*); void xhci_poll(void); void usb_start(void);

// ---- block
#define SECT 512
struct health { u8 ok,bad,why; int temp,used; u32 hours,err,wait; };   // ok: Werte gelesen, bad: der Datenträger meldet selbst einen drohenden Ausfall (why: NVMe-Gründe), temp in °C oder -1,
                                     // used: Abnutzung in % oder -1, err: Medienfehler oder unlesbare Sektoren, wait: ersetzte Sektoren (nur SATA)
struct blk { char model[41]; const char *bus; u64 sectors; u32 ssize;
  bool (*rw)(struct blk*,u64 lba,u32 n,void*dma,bool wr); bool (*flush)(struct blk*); void *priv; u32 maxsect; int port;
  int kind; bool gone; void (*refresh)(struct blk*); bool (*health)(struct blk*,struct health*); struct health h; u8 hmiss; bool hung; void (*off)(struct blk*); };   // hung: antwortet nicht mehr, off: für immer abschalten
enum { BK_DISK,BK_USB,BK_CD,BK_FILE };
extern struct blk *blks[16]; extern int nblks;
void blk_add(struct blk*);
bool scsi_rw(struct blk*,u64,u32,void*,bool,bool(*cmd)(struct blk*,const u8*,int,void*,u32,bool));
void scsi_cap(struct blk*,bool(*cmd)(struct blk*,const u8*,int,void*,u32,bool));
bool blk_rw(struct blk*,u64 lba,u64 n,void*buf,bool wr); bool blk_flush(struct blk*); void blk_health(u64 t); void blk_lock(bool); bool blk_try(void); extern bool blk_quick;   // blk_quick: bei einem gespiegelten Datenspeicher nicht so lange auf einen hängenden Datenträger warten
void ahci_probe(struct pcidev*); void nvme_probe(struct pcidev*);

// ---- fat.c : ISO-Dateien auf Sticks mit FAT16, FAT32 oder exFAT
struct frun{u64 at,len;}; struct fblk; struct fblk *file_new(struct frun**); void file_done(struct fblk*,struct blk*par,const char*nm,u32 n,u64 size); bool ntfs_scan(struct blk*,u64 at); extern char stick_note[100];
bool isiso(const char*); void utf_name(char*o,const u16*w,int n); void shorten(char*o,const char*s);
void fat_scan(struct blk*const*list,int n); struct blk *fat_found(int i); struct blk *fat_blk(int i); int fat_index(struct blk*);

// ---- store.c
#define MAXVM 16
#define MAXMEM 61440u                   // Arbeitsspeicher je VM in MB
#define MAXVC 8                         // Prozessoren je VM
#define FWK(f) ((f)&3)                  // vmcfg.fw: Bit 0-1 Art der Geräte, Bit 2 TPM, Bit 3 Secure Boot (beides nur mit UEFI), Bit 4-6 Zahl der Prozessoren minus 1, Bit 7 Start mit UEFI
#define NVC(f) (((f)>>4&7)+1)
#define FWE(f) ((f)>>7&1)
#define FWT(f) ((f)>>2&1)
#define FWS(f) ((f)>>3&1)
enum { FW_VIRTIO=1,FW_COMPAT,FW_AHCI };        // vmcfg.fw: 0 = mitgeliefertes Linux, sonst Geräte für eigene Systeme (virtio, IDE+Intel, AHCI+Intel)
#define FW_E1K(f) (FWK(f)>=FW_COMPAT)          // IDE- und AHCI-Variante nutzen die Intel-Netzwerkkarte
struct vmcfg { u8 used,autostart,fw,iso; u32 mem_mb; u64 disk_start,disk_sect; char name[32]; u8 mac[6],net,prep; } PACKED;    // net: 0 Hausnetz, sonst Nummer des Netzwerks, prep: Festplatte wird noch gelöscht
#define MAXISO 8
struct isocfg { u8 used,dev;   // used 2: wird gerade übertragen
  u8 pad[6]; u64 start,sect; char name[40]; } PACKED;   // dev: nur im Probebetrieb
struct netcfg { u8 fixed,pwset; u16 vlan; u32 ip,mask,gw; u32 iter; u8 salt[16],hash[32]; u8 key[32]; u32 certday,certip; } PACKED;   // vlan: VLAN des Hosts, 0 = Hausnetz, Bit 15: IPv6 eingeschaltet. key: privater Schlüssel des Webservers
#define MAXNET 8
struct vnet { u8 used,up; u16 vlan; char name[20]; } PACKED;   // Netzwerk am Switch. up: über das Kabel des Hosts mit dieser VLAN-Nummer, sonst nur zwischen den VMs
struct vmres { u8 prio,cap; } PACKED;                                      // Rechenzeit einer VM. prio: 0 normal, 1 niedrig, 2 hoch. cap: Obergrenze in Prozent ihrer Prozessoren, 0 = keine
struct vmmem { u16 reserve,limit; } PACKED;                                // Arbeitsspeicher einer VM in MiB. reserve: garantierte Mindestmenge, 0 = keine. limit: Obergrenze für den tatsächlich belegten Host-Speicher, 0 = keine
#define MAXUSER 8
enum { U_ALL=1,U_SOME };                                                 // user.used: Konto für alle VMs oder nur für die in user.vms (ein Bit je VM)
enum { R_VIEW,R_OPER,R_ADMIN };                                            // ansehen, VMs bedienen, alles verwalten
struct user { u8 used,role; char name[20]; u16 vms; u32 iter; u8 salt[16],hash[32]; } PACKED;   // weitere Konten neben „admin“, dessen Passwort in netcfg liegt
struct nic2 { u8 on,net,mac[6]; } PACKED;                                  // zweite Netzwerkkarte einer VM
struct susp { u32 at,len; u8 ok,pad[3]; } PACKED;                           // festgehaltener Zustand einer angehaltenen VM, Lage und Länge in MiB. ok 0: Platz ist reserviert, 1: gültig, 2: gültig und beim nächsten Start des Hosts fortzusetzen
struct plan { u8 days,hour,min,keep; u32 last; } PACKED;                    // Snapshots nach Zeitplan. days: Wochentage ab Montag als Bits, 0 = aus. keep: so viele bleiben erhalten. last: bis zu diesem Zeitpunkt erledigt
struct timecfg { int16_t off; u8 dst,on; char srv[44]; } PACKED;                // off: Abstand der Normalzeit zur Weltzeit in Minuten, on: Abgleich mit dem Zeitserver srv
struct super { char magic[8]; u32 crc; u32 version; u64 sectors; u32 layout; u32 serialno; struct vmcfg vm[MAXVM]; struct isocfg iso[MAXISO]; struct netcfg net; struct vnet vnet[MAXNET]; u32 nv[MAXVM]; struct vmres res[MAXVM]; struct user user[MAXUSER]; struct vmcfg dsk[MAXVM]; struct nic2 nic2[MAXVM]; struct susp sus[MAXVM]; struct plan plan[MAXVM]; struct timecfg time; } PACKED;   // nv: UEFI-Einstellungen je VM, 1 MiB ab dieser Stelle (in MiB)
// Festplatten haben eigene Nummern: 0 bis 15 die erste jeder VM, ab MAXVM die zweite. Von einem Eintrag in dsk[] zählen nur used, prep, disk_start und disk_sect
#define MAXPOOL 8
struct pool { char name[24]; u32 reserve,limit; } PACKED;               // Ressourcenpool: gilt für alle VMs, deren Gruppe so heißt. MiB, 0 = keine. reserve: für die Gruppe freigehaltener Speicher, limit: Obergrenze für den zugesagten Speicher der eingeschalteten VMs
struct ext { char magic[8]; u32 crc,serialno; u8 part[16]; u8 v6mode,plen,pad[2],ip6[16],gw6[16]; struct vmmem memr[MAXVM]; u16 netlim[MAXVM]; u8 secpol[MAXVM]; u8 bootorder[MAXVM]; u16 bootdelay[MAXVM]; char note[MAXVM][96]; u8 netdhcp[MAXNET]; char hostname[32]; char logsrv[46]; u16 logport; u8 logon; u8 logpad; u8 maint; char vmgroup[MAXVM][24]; struct pool pool[MAXPOOL]; char nassrv[16],naspath[90]; u32 nasuid,nasgid; struct plan bplan[MAXVM]; u32 bok[MAXVM]; } PACKED;   // zweiter Verwaltungsblock, der Platz im ersten ist belegt. netlim: Bandbreite je VM in MBit/s, 0 = unbegrenzt. secpol: Netzwerk-Sicherheitsrichtlinie je VM, Bit 0 = fremde Absenderadressen zulassen, Bit 1 = alle Pakete empfangen (Lauschmodus). bootorder: Reihenfolge beim Auto-Start je VM, 0 = ohne feste Reihenfolge (zuletzt). bootdelay: Wartezeit in Sekunden nach dem Start dieser VM, bevor die nächste startet. note: freie Notiz je VM. netdhcp: der Host vergibt in diesem internen Netzwerk selbst Adressen (DHCP). hostname: frei wählbare Bezeichnung des Hosts, um mehrere Hosts auseinanderzuhalten. part: Kennung der Partition, v6mode: H6_..., plen, ip6 und gw6: feste IPv6-Adresse und Router. logsrv: IP-Adresse eines Servers, an den das Protokoll per Syslog (UDP) gesendet wird, logport: dessen Port (sonst 514), logon: eingeschaltet. maint: Wartungsmodus, der Host startet dann keine VMs. vmgroup: frei wählbare Gruppe (Ordner) je VM, um VMs im Überblick zu bündeln
#define MAXDSK (2*MAXVM)
extern struct super store; extern struct ext storex; bool storex_save(void); extern struct blk *store_blk; extern u64 store_lba;
static inline struct vmcfg *dcfg(int d) { return d<MAXVM?&store.vm[d]:&store.dsk[d-MAXVM]; }
#define STORE_DATA 2048ul            // Datenbereich beginnt 1 MiB hinter dem Anfang
#define IMG_SECTORS 135168ul         // Größe des Systemabbilds (mkimage.py)
bool store_used(u64 at),gpt_clone(struct blk*from,struct blk*to); u64 gpt_need(u64 end,u32 ssize);   // store_used: ist das MiB ab at belegt?
// mir.c: Datenspeicher auf zwei Datenträgern
struct blk *mir_open(struct blk*,u64 lba,u64 len,const u8*part,bool same(struct blk*,struct blk*,u64)),*mir_partner(struct blk*,u64 lba,const u8*part); int mir_gen(struct blk*,u64 lba,const u8*part),mir_role(struct blk*),mir_state(int*pct);
bool mir_stale(struct blk*,u64 lba,const u8*part),mir_tick(void); const char *mir_add(struct blk*),*mir_del(void),*mir_lost(void); void mir_close(void);
bool store_find(void); bool store_present(struct blk*),store_stale(struct blk*); struct blk *store_partner(struct blk*); struct blk *iso_dev(int i,u64*lba);
u64 iso_probe(struct blk*,char name[40]); int iso_import(struct blk*,void(*prog)(u64,u64),const char**err); bool store_save(void);
bool store_alloc(u64 sect,u64*start); u64 store_free_sectors(void);
bool install_to(struct blk*,u8*img,u64 imglen,int layout,bool keep,void(*prog)(const char*,u64,u64),const char**err);
bool blk_has_data(struct blk*);
void iso_name(const u8*sect16,char name[40]);
const char *vnet_new(const char*name,bool up,u32 vlan),*vnet_del(u32 n),*vnet_rename(u32 n,const char*name); bool vnet_ok(u32 n);
int vm_create(struct vmcfg*,const char**err); const char *vm_delete(int); bool store_tick(void);   // Rückgabe -1 bzw. Fehlertext
// backup.c: VM als Datei sichern und wiederherstellen. Texte sind Fehlermeldungen, 0 heißt in Ordnung
const char *bk_busy(int vm),*bk_can_export(int vm),*bk_export(int vm,bool live),*bk_import(const char*name,bool live),*bk_import_data(const u8*,u32),*bk_import_end(void);
void bk_export_end(bool ok),bk_import_abort(const char*why); i32 bk_next(u8*o,u32 cap); int bk_pct(void),bk_got(void),bk_vm(void); bool bk_tick(void); void bk_dirty(int disk,u64 lba,u32 n); int bk_state(void);   // live: Umzug mit Arbeitsspeicher. bk_state: 0 Festplatte, 1 der Zustand kommt gerade, 2 er ist da
const char *bk_nostart(int vm),*bk_why(void); bool bk_free(void); int bk_done(void); void bk_keep(int disk,u64 lba,u32 n); u64 bk_area(u64 at,u64 n),bk_room(void);   // bk_keep: alten Inhalt vor dem Schreiben aufheben
// nas.c: Sicherungen auf ein Netzlaufwerk (NFS 3)
bool nas_tick(u64 t); const char *nas_set(const char*srv,const char*path,u32 uid,u32 gid),*nas_now(int vm),*nas_list(void),*nas_restore(const char*file,const char*name),*nas_del(const char*file),*nas_plan(int vm,u32 days,u32 hour,u32 min,u32 keep),*nas_err(int vm); void nas_stop(void),nas_forget(int vm); int nas_state(int*vm,int*pct); u32 nas_json(char*o,u32 cap);
u32 plan_due(const struct plan*p,u32 t);
const char *bk_lock(int vm),*bk_make(struct vmcfg*,u64 disk2,bool nic2); bool bk_put(u64 block,const u8*),bk_get(u64 block,u8*); void bk_dev(int);   // für ova.c
// ova.c: Austausch mit VMware und VirtualBox, zip.c: Deflate im zlib-Rahmen
const char *ova_begin(int vm),*ova_take(int vm),*ova_data(const u8*,u32),*ova_end(void); void ova_free(void),ova_reset(const char*name,int dev); bool ova_tick(void),ova_done(void); i32 ova_next(u8*o,u32 cap); int ova_vm(void),ova_pct(void); u64 ova_size(void);
u32 zip(const u8*s,u32 n,u8*o,u32 cap); i32 unzip(const u8*s,u32 n,u8*o,u32 cap);
int vm_prep(int); void vm_prep_start(int); void vm_prep_done(int dsk);      // Fortschritt der Hintergrundarbeit in Prozent oder -1
int vm_clone(int src,const char*name,const char**err);
const char*vm_rename(int,const char*name),*vm_grow(int,int k,u64 mb);        // vm_grow: erste (k=0) oder zweite Festplatte (k=1) im Hintergrund vergrößern
const char*disk2_add(int,u64 sect,u8 prep),*vm_disk2(int,u64 mb),*vm_nic2(int,bool on,u32 net);   // zweite Festplatte (0 MB: entfernen) und zweite Netzwerkkarte
bool vm_cloning(int); void vm_forget(int);
enum { PREP_ZERO=1,PREP_CLONE,PREP_IMPORT=100 };                    // vmcfg.prep: Platte leeren, ab PREP_CLONE: Platte von VM prep-PREP_CLONE kopieren

// ---- move.c : VMs von einem anderen KernVisor-Host übernehmen
enum { MV_NONE,MV_PROBE,MV_LOGIN,MV_IN,MV_LIST,MV_READY,MV_DOWN,MV_WAITOFF,MV_OFF,MV_COPY,MV_FILL,MV_CHECK,MV_DEL,MV_START };   // PROBE: Fingerabdruck holen, LOGIN: wartet auf Anmeldung, READY: Liste liegt vor
const char *mv_open(const char*ip),*mv_login(const char*user,const char*pw),*mv_get(u32 i,const char*name,bool del,bool live); void mv_end(void),mv_tick(u64 t); u32 mv_json(char*o,u32 cap);

// ---- suspend.c : VM anhalten und an derselben Stelle fortsetzen
struct sussig{u32 cpu[10];u32 khz,format,vmsz,len;};                      // passt ein festgehaltener Zustand zu diesem Host? len: seine Größe in MiB
void sus_sig(int vm,struct sussig*); bool sus_fits(const struct sussig*); u32 sus_id(void),sus_vid(int vm); bool sus_same(u32 id),sus_vsame(int vm,u32 id);      // same: Kennung dieses Standes oder eines älteren, der noch lesbar ist
bool bal_on(int vm),bal_rep(int vm); u32 bal_mb(int vm); u32 sus_bits(const u8*b,u32 k); const char*snap_ram(int vm,const char*name),*snap_err(int vm); int snap_pct(int vm); void snap_stop(void);      // Snapshot mit Arbeitsspeicher anlegen; Fortschritt oder -1; warum der letzte nicht entstand
void alarm_tick(u64 t); int alarm_count(void); bool alarm_get(int n,int*sev,int*vm,const char**text,u32*since);   // laufend geprüfte Alarme (Datenspeicher, Wartung, VM-Fehler, Snapshot)
 void net_hello(int vm);
const char*trk_begin(int vm); void trk_stop(int vm); u32 trk_collect(bool dev); const u8*trk_next(u64*a); int mv_hold(int vm); void mv_unhold(int vm),vm_ran(int vm),mv_go(int vm),bk_go(void); bool mv_held(int vm),bk_live(void);      // Umzug im laufenden Betrieb, siehe suspend.c
const u8*mv_head(int vm,u32*len); const char*mv_recv(int vm),*mv_check(int vm); bool mv_put(int vm,u64 a,const u8*d); void bk_import_undo(void); bool bk_ready(void);
enum { SUS_NO,SUS_HELD,SUS_SAVE,SUS_LOAD };                                 // angehalten, wird gerade angehalten, wird gerade fortgesetzt
int sus_state(int vm); int sus_pct(int vm); bool sus_saving(void); bool sus_tick(void); void sus_cancel(int vm);
const char *vm_suspend(int vm,bool resume),*sus_discard(int vm),*vm_held(int vm);   // resume: beim nächsten Start des Hosts fortsetzen. vm_held: Grund, warum sich die VM gerade nicht ändern lässt, sonst 0

// ---- tpm.c : virtuelles TPM je VM
bool tpm_tick(void),tpm_busy(int vm); bool tpm_wipe(u64 lba); void tpm_forget(int vm),tpm_erase(int vm); u32 tpm_id(void); void flash_recover(void);
const char *vm_setfw(int vm,u32 to);                                         // Bit 0 TPM, Bit 1 Secure Boot

// ---- snap.c
#define MAXSNAP 64
struct snap { u8 used,vm,job,byplan; u32 time,seq; u64 start,sect; char name[36]; } PACKED;   // job 1: zurücksetzen, 2: löschen
extern struct snap snaps[MAXSNAP];
u64 snap_size(u64 disk); void snap_load(bool fresh); int snap_newest(int vm,u32 below); bool vdisk_write(int dsk,u64 lba,u32 n,void*buf);
const char *snap_new(int vm,const char*name),*snap_add(int vm,const char*name,const struct susp*),*snap_room(int vm),*snap_revert(int vm,int s,bool mem),*snap_delete(int vm,int s); void snap_forget(int vm); int snap_job(int dsk); bool snap_tick(void); void snap_plan(void); u32 snap_mem(int s); bool snap_owns(u32 mib);      // MB Arbeitsspeicher in diesem Snapshot oder 0; gehört diese Stelle einem Snapshot?
const char *snap_setplan(int vm,u32 days,u32 hour,u32 min,u32 keep);

// ---- hw.c : gemeinsame Schicht für VT-x und AMD-V
enum { X_INTR,X_IRQWIN,X_IO,X_CPUID,X_MSR_R,X_MSR_W,X_HLT,X_NPF,X_SHUTDOWN,X_XSETBV,X_UD,X_CR0,X_CR4,X_CR8,X_FAIL,X_NONE };
enum { RAX,RCX,RDX,RBX,RSP,RBP,RSI,RDI,R8,R9,R10,R11,R12,R13,R14,R15 };
struct vmexit { int kind; u64 raw,qual; u16 port; u8 size,asz; bool in,str,rep,dec; u64 gla; u64 gpa; u64 val; };
struct vcpu {
  u64 r[16];
  u8 fx[512] __attribute__((aligned(16)));
  u64 dr[4],dr6,cr2; u64 msr[8];
  void *hw,*npt; u64 npt_pa; int id; int cpu; bool launched; bool reinject; u32 reinj_info,reinj_err,reinj_len;
  u64 tsco;                                       // Zeitzähler des Gasts minus Zeitzähler des Prozessors
};
struct hwops { const char *name; bool (*init)(const char**why); bool (*cpu)(void); void (*create)(struct vcpu*,u32 entry,u32 rsi,bool real);
  void (*load)(struct vcpu*); void (*unload)(struct vcpu*);
  void (*run)(struct vcpu*,struct vmexit*); bool (*can_inject)(struct vcpu*); void (*inject)(struct vcpu*,u8 vec);
  void (*window)(struct vcpu*); void (*skip)(struct vcpu*,struct vmexit*); void (*ud)(struct vcpu*,int vec);
  u64 (*get_efer)(struct vcpu*); void (*set_efer)(struct vcpu*,u64); u64 (*get_pat)(struct vcpu*); void (*set_pat)(struct vcpu*,u64);
  bool (*if_set)(struct vcpu*); u64 (*rip)(struct vcpu*);
  u64 (*reg)(struct vcpu*,int what); void (*pf)(struct vcpu*,u64 addr,u32 err); void (*flush)(struct vcpu*);
  void (*set_rip)(struct vcpu*,u64); void (*set_fl)(struct vcpu*,u64); u8 (*get_tpr)(struct vcpu*); void (*set_tpr)(struct vcpu*,u8);   // TPR: obere vier Bits, wie CR8
  void (*tprwin)(struct vcpu*,u8 prio);            // Ausstieg, sobald der Gast Interrupts dieser Klasse zulässt
  void (*state)(struct vcpu*,u64*buf,bool load); };  // Prozessorzustand festhalten oder nach create wieder einsetzen, höchstens HWSTATE Bytes
#define HWSTATE 4096u
enum { GR_CR0,GR_CR3,GR_CR4,GR_RFLAGS,GR_MODE,GR_SEG=8 };   // GR_SEG+n: Basis von ES,CS,SS,DS,FS,GS. GR_MODE: 2, 4 oder 8 Bytes je Adresse
#define GUEST_PT 0x2000ul            // Startseitentabellen im Gastspeicher
extern struct hwops vmx_ops,svm_ops,*hw; extern const char *hw_why;
void hw_init(void);

// ---- vm.c
enum { VM_OFF,VM_RUN,VM_HALTED,VM_ERROR,VM_SAVE,VM_LOAD };
struct vm;
extern struct vm *vms[MAXVM];
int vm_state(int); u32 vm_runs(int); const char *vm_err(int); struct term *vm_term(int); u32 vm_load_pct(int); u64 vm_uptime(int);
const char *vm_start(int idx);       // NULL = ok, sonst Fehlertext
void autostart_begin(void);          // beginnt den Auto-Start der VMs in der eingestellten Reihenfolge
void vm_stop(int idx); const char *vm_shutdown(int idx); bool vm_going_down(int);   // hart aus / Gast um Herunterfahren bitten
enum { HE_NONE,HE_OFF,HE_REBOOT }; void host_end(int op,bool hold); int host_ending(void); void host_end_now(void);  // Host beenden, vorher VMs herunterfahren oder anhalten (hold)
int vm_running(void); void vm_input(int idx,const char*,int n);
void vm_tick(void);                  // eine Scheduler-Runde
bool vm_guest_present(void); bool vm_has_screen(int); void vm_screen(int); void vm_scancode(int,u8 code,bool ext,bool up); void vm_media(int); void vm_mouse(int,int dx,int dy,int btn,int wheel); void vm_send(int src,const u8*,u32);
enum { VW_NONE,VW_TEXT,VW_GFX }; int vm_view(int,u16*cell,int*cx,int*cy,u32*w,u32*h); void vm_row(int,u32 y,u32*out);
u64 vm_traffic(int,bool tx);
u32 vm_ip4(int);
const char*vm_host(int);
struct load { u64 busy,rd,wr,rx,tx; u32 mem,cpus; };                        // laufende Zähler: Rechenzeit in Mikrosekunden, Bytes. mem: belegte MB, bei einer VM 0 = aus
void vm_load(int i,struct load*);                                           // i=MAXVM: alle VMs zusammen, mem und cpus vom Host

// ---- stats.c : Verlauf der Auslastung
struct sample { u32 cpu,rd,wr,rx,tx,mem; };                                 // cpu in Promille, dann Bytes je Sekunde
void stats_reset(int vm); void stats_tick(u64 now); u32 stats_get(int vm,int range,u32*o);

void ui_main(void);
