// Sicherung: eine VM als Datei ausgeben und aus einer solchen Datei wiederherstellen.
// Datei: Kopf (512 Byte), dann Stücke aus einem 24 Byte langen Vorsatz und bis zu 128 KB Inhalt. Leere Blöcke der Festplatte fehlen.
// Die Blöcke einer zweiten Festplatte zählen hinter denen der ersten weiter (Dateiversion 2, sonst 1).
// Umzug im Betrieb (Dateiversion 3, nur zwischen zwei Hosts): Die VM rechnet weiter, geänderte Blöcke folgen in weiteren Durchgängen. Dann hält sie an,
// und nach den letzten Blöcken kommt ihr festgehaltener Zustand. Danach bleibt sie hier angehalten, bis der andere Host sie löscht oder die Übernahme scheitert.
// Jedes Stück hat eine Prüfsumme, das letzte nennt die Zahl der Datenblöcke. So fällt jede Lücke und jede Veränderung auf.
#include "kv.h"
#define BS 256u                                    // Sektoren je Block
#define BB (BS*512)
#define NVLEN(f) (FWT(f)?0x100000u:0x84000u)       // Variablen der UEFI-Firmware, mit TPM der ganze Bereich
#define MAXBITS (FRAME*8)                          // größte Festplatte: 2 TB
enum{R_DATA=1,R_SKIP,R_NV,R_END,R_STATE};
struct bhead{char magic[8];u32 crc,version;u64 disk;u32 mem_mb,flags;char name[32];u8 fw,nic2;u64 disk2;struct sussig sig;u8 mem;u8 pad[437-sizeof(struct sussig)];}PACKED;   // nic2: hat eine zweite Netzwerkkarte
struct brec{u32 kind,n;u64 a;u32 crc,hcrc;}PACKED;
_Static_assert(sizeof(struct bhead)==512&&sizeof(struct brec)==24,"backup");
static u8 blk[BB] __attribute__((aligned(4096)));
static u64 blocks(u64 sect){return (sect+BS-1)/BS;}
static u64 total(int i){return blocks(store.vm[i].disk_sect)+blocks(store.dsk[i].disk_sect);}
static u32 seg(int i,u64 p,u64*lba){                // Lage und Länge des Blocks p in Sektoren
  struct vmcfg*c=&store.vm[i];u64 n=blocks(c->disk_sect);if(p>=n){p-=n;c=&store.dsk[i];}*lba=store_lba+c->disk_start+p*BS;return MIN((u64)BS,c->disk_sect-p*BS);}
static bool zero(const void*p,u32 n){const u64*q=p;for(u32 i=0;i<n/8;i++)if(q[i])return false;return true;}
// ---- Sichern
enum{E_FIRST,E_MORE,E_HOLD,E_LAST,E_MGMT,E_MEM,M_RAM,M_DISK,M_NEXT,M_HOLD,M_END};      // erster Durchgang, geänderte Blöcke, warten bis die VM angehalten ist, letzte Blöcke, Zustand
static struct{bool on,head,end,live,mem,held,go,off,ova,cow;const char*why;int vm,ph,pass;u64 pos,cnt,beat;u32 nv,left,k;u8*map;}ex={.vm=-1};      // map: geänderte Blöcke, später die Verwaltung des Zustands
static u64 back[MAXVM];                            // eine für den Umzug angehaltene VM läuft hier von selbst weiter, wenn sie bis dahin niemand übernommen hat
void bk_dirty(int d,u64 lba,u32 n){                // nach dem Schreiben aufrufen
  int i=d%MAXVM;if(!ex.on||!ex.live||ex.vm!=i||ex.ph==E_MGMT||ex.ph==E_MEM||!n)return;u64 o=d>=MAXVM?blocks(store.vm[i].disk_sect):0;for(u64 k=lba/BS;k<=(lba+n-1)/BS;k++)__atomic_or_fetch(&ex.map[(o+k)/8],(u8)(1<<((o+k)%8)),__ATOMIC_SEQ_CST);}
// Sicherung bei laufender VM: Die Datei zeigt den Augenblick, in dem sie begonnen hat. Will die VM einen Block ändern, der noch nicht in der Datei steht, wandert sein alter Inhalt
// vorher in freie Bereiche des Datenspeichers. Sie kommen bei Bedarf dazu und sind nach der Sicherung wieder frei. Nach einem Neustart weiß niemand mehr von ihnen.
#define PCS 131072u                                // Sektoren je Bereich: 64 MB
#define MAXPC 256
#define HB 18
static struct hent{u32 b,s;}*ht;static u32*fs,nfs,npc;static u64 pc[MAXPC];      // ht: Block -> Platz, fs: freie Plätze
static u32 hx(u32 b){return b*2654435761u>>(32-HB);}
static u32 hfind(u32 b){u32 k=hx(b);while(ht[k].b!=~0u&&ht[k].b!=b)k=(k+1)&((1u<<HB)-1);return k;}
static void hdel(u32 k){u32 m=(1u<<HB)-1,j=k;for(;;){j=(j+1)&m;if(ht[j].b==~0u)break;u32 h=hx(ht[j].b);if(((j-h)&m)>=((j-k)&m)){ht[k]=ht[j];k=j;}}ht[k].b=~0u;}
static u64 slotlba(u32 s){return store_lba+pc[s/(PCS/BS)]+(u64)(s%(PCS/BS))*BS;}
u64 bk_area(u64 at,u64 n){for(u32 k=0;k<npc;k++)if(at<pc[k]+PCS&&at+n>pc[k])return pc[k]+PCS;return 0;}u64 bk_room(void){return (u64)npc*PCS;}
void bk_keep(int d,u64 lba,u32 n){                  // vor dem Schreiben aufrufen
  static u8 kb[BB] __attribute__((aligned(4096)));int i=d%MAXVM;if(!ex.on||!ex.cow||ex.vm!=i||ex.why||!n)return;u64 o=d>=MAXVM?blocks(store.vm[i].disk_sect):0;
  for(u64 k=lba/BS;k<=(lba+n-1)/BS;k++){u64 p=o+k,l;if(p<ex.pos||(ex.map[p/8]>>(p%8)&1))continue;
    if(!nfs){if(npc==MAXPC||!store_alloc(PCS,&pc[npc])){ex.why="Die VM hat während der Sicherung mehr geändert, als im Datenspeicher nebenbei Platz hat.";return;}
      npc++;for(u32 s=0;s<PCS/BS;s++)fs[nfs++]=npc*(PCS/BS)-1-s;}
    u32 s=fs[nfs-1],m=seg(i,p,&l);if(!blk_rw(store_blk,l,m,kb,false)||!blk_rw(store_blk,slotlba(s),m,kb,true)){ex.why="Der Datenspeicher meldet einen Fehler.";return;}
    nfs--;u32 h=hfind(p);ht[h].b=p;ht[h].s=s;ex.map[p/8]|=1<<(p%8);}}
static bool old(u64 p,u32 m,u64 l){                 // Inhalt des Blocks zu Beginn der Sicherung nach blk
  if(!ex.cow||!(ex.map[p/8]>>(p%8)&1))return blk_rw(store_blk,l,m,blk,false);u32 h=hfind(p),s=ht[h].s;if(!blk_rw(store_blk,slotlba(s),m,blk,false))return false;hdel(h);fs[nfs++]=s;return true;}
static u32 dirty(void){u32 n=0;const u64*q=(u64*)ex.map;for(u64 i=0;i<(total(ex.vm)+63)/64;i++)for(u64 x=q[i];x;x&=x-1)n++;return n;}
static u32 rec(u8*o,u32 kind,u64 a,const void*d,u32 n){if(n)memcpy(o+24,d,n);struct brec r={kind,n,a,n?crc32(o+24,n):0,0};r.hcrc=crc32(&r,20);memcpy(o,&r,24);return 24+n;}      // erst kopieren: Arbeitsspeicher einer laufenden VM kann sich dabei ändern
static struct{bool on,ended,live,ova;int vm,state;struct bhead h;u64 pos,fill,cnt,nb;u8*bits;int dev;u32 st,have,need;struct brec r;u8 d[BB] __attribute__((aligned(4096)));}im={.vm=-1};
const char*bk_busy(int i){return ex.on&&ex.vm==i?"Diese VM wird gerade gesichert.":im.on&&im.vm==i?"Diese VM wird gerade wiederhergestellt.":0;}
const char*bk_nostart(int i){return ex.on&&ex.cow?im.on&&im.vm==i?bk_busy(i):0:bk_busy(i);}      // Sicherungen vertragen sich mit Einschalten, Ausschalten und Anhalten
const char*bk_can_export(int i){
  if(ex.on)return "Es wird gerade schon eine VM gesichert.";if(vm_prep(i)>=0)return "Die Festplatte wird gerade noch bearbeitet.";if(back[i])return "Diese VM zieht gerade um.";
  if(vm_cloning(i))return "Diese VM wird gerade geklont.";if(total(i)>MAXBITS)return "Die Festplatten dieser VM sind größer als 2 TB.";return bk_busy(i);}
bool bk_free(void){return !ex.on;}int bk_done(void){return ex.on&&total(ex.vm)?(int)(ex.pos*100/total(ex.vm)):0;}const char*bk_why(void){return ex.why?ex.why:"Der Datenspeicher meldet einen Lesefehler.";}
const char*bk_export(int i,bool live){
  if(!live){const char*e=bk_can_export(i);if(e)return e;}
  else{int h=sus_state(i);if(ex.on)return "Es wird gerade schon eine VM gesichert.";if(vm_state(i)!=VM_RUN&&h!=SUS_HELD)return "Die VM läuft gerade nicht.";if(h>SUS_HELD)return vm_held(i);if(vm_going_down(i))return "Die VM fährt gerade herunter.";
    if(vm_prep(i)>=0)return "Die Festplatte wird gerade noch bearbeitet.";if(bk_busy(i))return bk_busy(i);if(vm_cloning(i))return "Diese VM wird gerade geklont.";struct sussig g;sus_sig(i,&g);u64 at;
    (void)at;
    if(total(i)>MAXBITS)return "Die Festplatten dieser VM sind größer als 2 TB.";}
  u8*m=(u8*)frame_alloc();if(!m)return "Es ist nicht genug Arbeitsspeicher frei.";memset(m,0,FRAME);
  if(!live){ht=(void*)frame_alloc();fs=ht?(void*)frame_alloc():0;if(!fs){frame_free((u64)m);if(ht)frame_free((u64)ht);ht=0;return "Es ist nicht genug Arbeitsspeicher frei.";}memset(ht,0xFF,FRAME);nfs=npc=0;}
  memset(&ex,0,sizeof ex);ex.map=m;ex.live=live;ex.cow=!live;ex.mem=live&&sus_state(i)!=SUS_HELD;ex.vm=i;ex.nv=FWE(store.vm[i].fw)&&store.nv[i]?0:NVLEN(store.vm[i].fw);ex.on=ex.head=true;back[i]=0;kprintf("VM %d: %s begonnen\n",i+1,live?"Umzug":"Sicherung");return 0;}
const char*bk_lock(int i){const char*e=vm_state(i)==VM_RUN?"Bitte die VM zuerst ausschalten.":vm_held(i)?vm_held(i):bk_can_export(i);if(e)return e;memset(&ex,0,sizeof ex);ex.vm=i;ex.ova=ex.on=true;back[i]=0;kprintf("VM %d: Export als OVA begonnen\n",i+1);return 0;}      // für ova.c: Die VM bleibt aus, bis bk_export_end kommt
void bk_export_end(bool ok){if(!ex.on)return;ex.on=false;if(ex.ova)ova_free();if(ex.map)frame_free((u64)ex.map);ex.map=0;if(ex.cow){frame_free((u64)ht);frame_free((u64)fs);ht=0;fs=0;nfs=npc=0;}if(ex.mem){if(ok&&ex.held)back[ex.vm]=now_us()+60000000;else{mv_unhold(ex.vm);trk_stop(ex.vm);}}
  kprintf("VM %d: %s %s\n",ex.vm+1,ex.ova?"Export als OVA":ex.live?"Übertragung für den Umzug":"Sicherung",ok?"fertig":"abgebrochen");}
static void homing(void){static u64 nx;u64 t=now_us();if(t<nx)return;nx=t+500000;
  for(int i=0;i<MAXVM;i++)if(back[i]&&!bk_busy(i)){if(!mv_held(i)){back[i]=0;continue;}if(t<back[i]&&!host_ending())continue;back[i]=0;mv_unhold(i);kprintf("VM %d: Umzug nicht abgeschlossen, sie läuft hier weiter\n",i+1);}}
// Laufende VM: erst die Festplatte, dann der Arbeitsspeicher, danach in immer kürzeren Runden nur noch Geändertes. Für die letzte Runde steht sie still.
static i32 next_mem(u8*o,u32 cap){
  u32 n=0;int i=ex.vm;u64 tot=total(i),l,a;
  for(int w=0,z=0;z<4096&&w<16&&n+2*(BB+24)<=cap;z++){
    if(!ex.held&&!ex.off&&vm_state(i)!=VM_RUN&&ex.ph!=M_HOLD){ex.off=true;if(ex.ph!=E_FIRST){ex.pos=0;ex.ph=M_DISK;}}      // inzwischen ausgeschaltet: Es bleibt nur die Festplatte
    switch(ex.ph){
    case E_FIRST:case M_DISK:
      if(ex.pos<tot){u64 p=ex.pos;u8 q=1<<(p%8);bool all=ex.ph==E_FIRST;if(!all&&!(p%64)&&!((u64*)ex.map)[p/64]){ex.pos+=64;z--;continue;}
        ex.pos++;if(!all&&!(ex.map[p/8]&q))continue;__atomic_and_fetch(&ex.map[p/8],(u8)~q,__ATOMIC_SEQ_CST);u32 m=seg(i,p,&l);if(!blk_rw(store_blk,l,m,blk,false))return -1;w++;
        if(!all||!zero(blk,m*512)){n+=rec(o+n,R_DATA,p,blk,m*512);ex.cnt++;}continue;}
      ex.pos=0;if(ex.ph==E_FIRST&&!ex.off){if(trk_begin(i))return -1;ex.ph=M_RAM;n+=rec(o+n,R_SKIP,tot,0,0);w++;}else ex.ph=ex.held||ex.off?M_END:M_NEXT;continue;
    case M_RAM:{const u8*d=ex.off?0:trk_next(&a);if(d){n+=rec(o+n,R_STATE,a,d,BB);ex.cnt++;w++;}else{ex.pos=0;ex.ph=M_DISK;}continue;}
    case M_NEXT:{u32 d=dirty(),r=trk_collect(false);bool few=d<=64&&r<=128;ex.pass++;
      if(ex.go&&(few||ex.pass>15||(ex.pass>3&&d+r>ex.left/4*3))&&!vm_going_down(i)){ex.ph=M_HOLD;continue;}ex.left=d+r;
      if(!few||now_us()>=ex.beat){ex.beat=now_us()+200000;ex.pass-=few;ex.pos=0;ex.ph=M_RAM;if(!n&&!d&&!r)return rec(o,R_SKIP,tot,0,0);continue;}return n?(i32)n:-2;}
    case M_HOLD:{int h=mv_hold(i);if(!h)return n?(i32)n:-2;if(h<0){ex.off=true;ex.pos=0;ex.ph=M_DISK;continue;}ex.held=true;trk_collect(true);ex.pos=0;ex.ph=M_RAM;continue;}
    default:                                         // M_END
      if(ex.nv<NVLEN(store.vm[ex.vm].fw)){u32 m=MIN(BB,NVLEN(store.vm[ex.vm].fw)-ex.nv);if(!blk_rw(store_blk,store_lba+(u64)store.nv[i]*2048+ex.nv/512,m/512,blk,false))return -1;n+=rec(o+n,R_NV,ex.nv/BB,blk,m);ex.nv+=m;w++;continue;}
      if(ex.held){u32 len;const u8*b=mv_head(i,&len);if(ex.k*BB<len){n+=rec(o+n,R_STATE,ex.k,b+ex.k*BB,BB);ex.k++;ex.cnt++;w++;continue;}}
      n+=rec(o+n,R_END,ex.cnt,0,0);ex.end=true;return n;}}
  if(!n)n=rec(o,R_SKIP,ex.ph==E_FIRST?ex.pos:tot,0,0);return n;}
void bk_go(void){ex.go=true;}bool bk_live(void){return ex.on&&ex.live;}      // der andere Host hat die Festplatte bereit, die Pause darf kommen
static i32 next_live(u8*o,u32 cap){                // nach dem Kopf. -2: gerade nichts zu senden
  u32 n=0;int i=ex.vm;u64 tot=total(i),l;
  for(int w=0,z=0;z<4096&&w<16&&n+2*(BB+24)<=cap;z++)switch(ex.ph){
    case E_FIRST:case E_MORE:case E_LAST:
      if(ex.pos<tot){u64 p=ex.pos;u8 q=1<<(p%8);bool all=ex.ph==E_FIRST;if(!all&&!(p%64)&&!((u64*)ex.map)[p/64]){ex.pos+=64;z--;continue;}
        ex.pos++;if(!all&&!(ex.map[p/8]&q))continue;__atomic_and_fetch(&ex.map[p/8],(u8)~q,__ATOMIC_SEQ_CST);u32 m=seg(i,p,&l);if(!blk_rw(store_blk,l,m,blk,false))return -1;w++;      // erst streichen, dann lesen
        if(!all||!zero(blk,m*512)){n+=rec(o+n,R_DATA,p,blk,m*512);ex.cnt++;}continue;}
      if(ex.ph==E_LAST){if(ex.nv<NVLEN(store.vm[ex.vm].fw)){u32 m=MIN(BB,NVLEN(store.vm[ex.vm].fw)-ex.nv);if(!blk_rw(store_blk,store_lba+(u64)store.nv[i]*2048+ex.nv/512,m/512,blk,false))return -1;n+=rec(o+n,R_NV,ex.nv/BB,blk,m);ex.nv+=m;w++;continue;}
        if(sus_state(i)!=SUS_HELD)goto end;ex.ph=E_MGMT;ex.k=0;if(!blk_rw(store_blk,store_lba+store.sus[i].at*2048ul,FRAME/512,ex.map,false))return -1;continue;}
      ex.pos=0;{u32 d=dirty();bool go=d<=64||(ex.pass&&d>ex.left/2)||++ex.pass>8;if(ex.ph==E_FIRST)go=d<=64;ex.left=d;ex.ph=go?E_HOLD:E_MORE;}continue;
    default:return -1;
    case E_HOLD:{int h=sus_state(i);                // läuft noch: anhalten
      if(h==SUS_HELD){ex.pos=0;ex.ph=E_LAST;continue;}
      if(n)return n;if(now_us()<ex.beat)return -2;ex.beat=now_us()+1000000;return rec(o,R_SKIP,tot,0,0);}
    case E_MGMT:n+=rec(o+n,R_STATE,ex.k,ex.map+ex.k*BB,BB);ex.cnt++;w++;if(++ex.k==FRAME/BB)ex.ph=E_MEM;continue;
    case E_MEM:{u32 f=ex.k/(FRAME/BB)-1,j=ex.k%(FRAME/BB);if((ex.k+1)*(BB>>10)>store.sus[i].len*1024u)goto end;u32 m=sus_bits(ex.map,f)>>(j*2)&3;ex.k++;if(!m)continue;
      if(!blk_rw(store_blk,store_lba+store.sus[i].at*2048ul+(ex.k-1)*BS,BS,blk,false))return -1;if(m!=3)memset(blk+(m==1?BB/2:0),0,BB/2);n+=rec(o+n,R_STATE,ex.k-1,blk,BB);ex.cnt++;w++;continue;}}
  if(!n)n=rec(o,R_SKIP,ex.ph==E_FIRST?ex.pos:tot,0,0);return n;
end:n+=rec(o+n,R_END,ex.cnt,0,0);ex.end=true;return n;}
i32 bk_next(u8*o,u32 cap){                          // nächster Teil der Datei, 0 am Ende, -1 bei einem Lesefehler
  if(!ex.on||ex.end)return 0;if(ex.ova)return ova_next(o,cap);struct vmcfg*c=&store.vm[ex.vm];u32 n=0;
  if(ex.head){static struct bhead h;memset(&h,0,sizeof h);memcpy(h.magic,"KVBACKUP",8);h.disk=c->disk_sect;h.disk2=store.dsk[ex.vm].disk_sect;h.nic2=store.nic2[ex.vm].on;h.version=(c->fw&12)?4:ex.live?3:h.disk2||h.nic2?2:1;if(ex.live){h.mem=ex.mem;struct sussig g;sus_sig(ex.vm,&g);h.sig=g;}h.mem_mb=c->mem_mb;h.fw=c->fw;memcpy(h.name,c->name,32);h.crc=crc32(&h,sizeof h);memcpy(o,&h,sizeof h);n=sizeof h;ex.head=false;}
  if(ex.live)return n?(i32)n:ex.mem?next_mem(o,cap):next_live(o,cap);
  if(ex.why)return -1;
  for(int k=0;k<8&&n+2*(BB+24)<=cap;k++){
    if(ex.nv<NVLEN(store.vm[ex.vm].fw)){u32 m=MIN(BB,NVLEN(store.vm[ex.vm].fw)-ex.nv);if(!blk_rw(store_blk,store_lba+(u64)store.nv[ex.vm]*2048+ex.nv/512,m/512,blk,false))return -1;n+=rec(o+n,R_NV,ex.nv/BB,blk,m);ex.nv+=m;continue;}
    if(ex.pos>=total(ex.vm)){n+=rec(o+n,R_END,ex.cnt,0,0);ex.end=true;return n;}
    u64 l;u32 m=seg(ex.vm,ex.pos,&l);if(!old(ex.pos,m,l))return -1;
    if(!zero(blk,m*512)){n+=rec(o+n,R_DATA,ex.pos,blk,m*512);ex.cnt++;}ex.pos++;}
  if(!n)n=rec(o,R_SKIP,ex.pos,0,0);return n;}        // lange leere Bereiche: Lebenszeichen mit dem Fortschritt
// ---- Wiederherstellen. Ausgelassene Blöcke werden im Hintergrund geleert, damit dort nichts Altes stehen bleibt.
int bk_state(void){return im.on||im.ended?im.state:0;}
static void im_free(void){if(im.bits)frame_free((u64)im.bits);im.bits=0;im.on=false;}
void bk_import_abort(const char*why){if(!im.on||im.ended)return;int i=im.vm;im_free();
  if(i>=0){vm_stop(i);vm_forget(i);store_save();}kprintf("Wiederherstellung beendet: %s\n",why);}
void bk_import_undo(void){if(im.vm<0)return;im.ended=false;if(im.on){bk_import_abort("Übernahme abgebrochen");return;}vm_stop(im.vm);vm_delete(im.vm);}      // auch nach der Übertragung noch möglich
bool bk_ready(void){return im.on&&!im.ended&&im.vm>=0&&im.pos>=im.nb&&im.fill>=im.nb;}
void bk_dev(int dev){im.dev=dev;}                    // Geräteart für eine VM aus einer OVA, 0: passend zur Datei
const char*bk_import(const char*name,bool live){
  if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher für VMs.";if(im.on)return im.ended?"Die vorige Wiederherstellung wird noch abgeschlossen.":"Es wird gerade schon eine VM wiederhergestellt.";
  memset(&im,0,__builtin_offsetof(__typeof__(im),d));im.on=true;im.live=live;im.vm=-1;im.need=sizeof im.h;strlcpy(im.h.name,name,20);return 0;}
static const char*im_head(void){static char nm[20];strlcpy(nm,im.h.name,20);struct bhead*h=&im.h;memcpy(h,im.d,sizeof*h);u32 c=h->crc;h->crc=0;
  if(memcmp(h->magic,"KVBACKUP",8))return "Diese Datei ist keine KernVisor-Sicherung.";
  if(h->version<1||h->version>4||(h->version<4&&(h->version==3)!=im.live))return "Diese Sicherung stammt aus einer neueren Version von KernVisor.";if(crc32(h,sizeof*h)!=c)return "Die Sicherung ist beschädigt.";
  if(FWK(h->fw)>FW_AHCI||(!FWK(h->fw)&&h->fw)||(!FWE(h->fw)&&(h->fw&12)))return "Die Sicherung ist beschädigt.";if(h->disk2&&(!h->disk||h->version<2))return "Die Sicherung ist beschädigt.";
  if(h->disk>MAXBITS*(u64)BS||h->disk2>MAXBITS*(u64)BS||blocks(h->disk)+blocks(h->disk2)>MAXBITS)return "Die Festplatten in dieser Sicherung sind größer als 2 TB.";
  if(im.live){struct sussig hs=h->sig;if(!sus_fits(&hs))return "Die beiden Rechner haben verschiedene Prozessoren oder KernVisor-Versionen. Schalte die VM zum Umziehen dort aus.";if(NVC(h->fw)>ncpu)return "Dieser Host hat weniger Prozessorkerne als die VM.";
    if(h->mem_mb*0x100000ul+80ul*FRAME>mem_free())return "Auf diesem Host ist nicht genug Arbeitsspeicher frei.";if(!h->mem_mb||h->mem_mb>MAXMEM)return "Die Sicherung ist beschädigt.";}
  if(h->disk){im.bits=(u8*)frame_alloc();if(!im.bits)return "Es ist nicht genug Arbeitsspeicher frei.";memset(im.bits,0,FRAME);}
  struct vmcfg v;memset(&v,0,sizeof v);strlcpy(v.name,nm,20);v.mem_mb=h->mem_mb;v.disk_sect=h->disk;v.fw=h->fw;v.prep=h->disk?PREP_IMPORT:0;if(NVC(v.fw)>ncpu)v.fw=(v.fw&0x8F)|(ncpu-1)<<4;
  const char*e=0;im.nb=blocks(h->disk)+blocks(h->disk2);im.vm=vm_create(&v,&e);if(im.vm<0)return e;
  if(h->disk2&&(e=disk2_add(im.vm,h->disk2,PREP_IMPORT)))return e;if(h->nic2&&h->version>1&&(e=vm_nic2(im.vm,true,0)))return e;
  if(im.live){struct sussig g;u64 at;sus_sig(im.vm,&g);if(g.len!=h->sig.len)return "Die Sicherung ist beschädigt.";if(h->mem)return mv_recv(im.vm);if(!store_alloc(g.len*2048ul,&at))return "Im Datenspeicher ist nicht genug Platz. Er nimmt beim Umziehen kurz den Arbeitsspeicher der VM auf.";store.sus[im.vm]=(struct susp){at/2048,g.len,0,{0}};}
  return 0;}
// für ova.c: eine VM zum Füllen anlegen, ihre Blöcke schreiben und schon geschriebene wieder lesen
const char*bk_make(struct vmcfg*v,u64 disk2,bool nic2){
  if(blocks(v->disk_sect)+blocks(disk2)>MAXBITS)return "Die Festplatten in dieser Datei sind zusammen größer als 2 TB.";
  if(v->disk_sect){im.bits=(u8*)frame_alloc();if(!im.bits)return "Es ist nicht genug Arbeitsspeicher frei.";memset(im.bits,0,FRAME);v->prep=PREP_IMPORT;}
  const char*e=0;im.nb=blocks(v->disk_sect)+blocks(disk2);im.vm=vm_create(v,&e);if(im.vm<0)return e;
  if(disk2&&(e=disk2_add(im.vm,disk2,PREP_IMPORT)))return e;return nic2?vm_nic2(im.vm,true,0):0;}
bool bk_put(u64 p,const u8*b){u64 l;u32 m=seg(im.vm,p,&l);im.bits[p/8]|=1<<(p%8);im.pos=MAX(im.pos,p+1);return blk_rw(store_blk,l,m,(void*)b,true);}
bool bk_get(u64 p,u8*b){memset(b,0,BB);if(!(im.bits[p/8]>>(p%8)&1))return true;u64 l;u32 m=seg(im.vm,p,&l);return blk_rw(store_blk,l,m,b,false);}
static const char*im_rec(void){struct brec*r=&im.r;
  if(r->kind==R_NV){u64 at;if(!store.nv[im.vm]){if(!store_alloc(2048,&at))return "Im Datenspeicher ist nicht genug Platz.";store.nv[im.vm]=at/2048;}
    return blk_rw(store_blk,store_lba+(u64)store.nv[im.vm]*2048+r->a*BS,r->n/512,im.d,true)?0:"Der Datenspeicher meldet einen Schreibfehler.";}
  if(r->kind==R_STATE&&im.h.mem){im.cnt++;if(r->a<FRAME/BB)im.state=1;else if(!im.state)im.state=3;return mv_put(im.vm,r->a,im.d)?0:"Die Sicherung ist beschädigt.";}
  if(r->kind==R_STATE){im.cnt++;im.state=1;return blk_rw(store_blk,store_lba+store.sus[im.vm].at*2048ul+r->a*BS,BS,im.d,true)?0:"Der Datenspeicher meldet einen Schreibfehler.";}
  im.bits[r->a/8]|=1<<(r->a%8);im.pos=MAX(im.pos,r->a+1);im.cnt++;u64 l;seg(im.vm,r->a,&l);return blk_rw(store_blk,l,r->n/512,im.d,true)?0:"Der Datenspeicher meldet einen Schreibfehler.";}
const char*bk_import_data(const u8*d,u32 n){         // beliebig große Stücke der Datei in der richtigen Reihenfolge
  const char*bad="Die Sicherung ist beschädigt.",*e;
  if(im.ova)return ova_data(d,n);
  while(n){if(im.st==3)return bad;u8*to=im.st==1?(u8*)&im.r:im.d;u32 k=MIN(n,im.need-im.have);memcpy(to+im.have,d,k);im.have+=k;d+=k;n-=k;if(im.have<im.need)return 0;im.have=0;
    if(im.st==0){if(!im.live&&memcmp(im.d,"KVBACKUP",8)&&!memcmp(im.d+257,"ustar",5)){im.ova=true;ova_reset(im.h.name,im.dev);if((e=ova_data(im.d,512)))return e;return n?ova_data(d,n):0;}
      if((e=im_head()))return e;im.st=1;im.need=24;continue;}
    struct brec*r=&im.r;
    if(im.st==2){if(crc32(im.d,r->n)!=r->crc)return bad;if((e=im_rec()))return e;im.st=1;im.need=24;continue;}
    if(crc32(r,20)!=r->hcrc)return bad;u64 l;
    if(r->kind==R_DATA){if((r->a<im.pos&&!im.live)||(im.state&&!im.h.mem)||r->a>=im.nb||r->n!=seg(im.vm,r->a,&l)*512)return bad;im.st=2;im.need=r->n;}
    else if(r->kind==R_NV){if(!FWE(im.h.fw)||r->a*BB>=NVLEN(im.h.fw)||r->a>7||r->n!=MIN(BB,NVLEN(im.h.fw)-(u32)r->a*BB))return bad;im.st=2;im.need=r->n;}
    else if(r->kind==R_STATE){if(!im.live||r->n!=BB||(!im.h.mem&&(r->a>=store.sus[im.vm].len*8ul||(!im.state&&r->a))))return bad;im.st=2;im.need=r->n;}      // zuerst die Verwaltung
    else if(r->kind==R_SKIP){if(r->n||r->a<im.pos||r->a>im.nb)return bad;im.pos=r->a;}
    else if(r->kind==R_END){if(r->n||r->a!=im.cnt)return bad;im.pos=im.nb;im.st=3;}
    else return bad;}
  return 0;}
const char*bk_import_end(void){                      // alle Bytes sind da
  if(im.ova){const char*e=ova_end();if(e)return e;im.pos=im.nb;}else if(im.st!=3)return "Die Sicherung ist unvollständig.";if(im.live&&im.h.mem){if(im.state==1){const char*e=mv_check(im.vm);if(e)return e;im.state=2;}else{vm_stop(im.vm);im.state=0;}}else if(im.live){if(im.state){store.sus[im.vm].ok=1;im.state=2;}else memset(&store.sus[im.vm],0,sizeof store.sus[0]);}if(!blk_flush(store_blk)||!store_save())return "Der Datenspeicher meldet einen Schreibfehler.";
  kprintf("VM %d (%s) aus einer %s übernommen\n",im.vm+1,store.vm[im.vm].name,im.ova?"OVA-Datei":"Sicherung");im.ended=true;if(!im.nb)im_free();return 0;}
int bk_vm(void){return im.vm;}
int bk_got(void){return im.on&&im.nb?(int)((im.ended?im.fill:im.pos)*100/im.nb):0;}                  // Fortschritt der Übertragung
int bk_pct(void){return im.nb?(int)(im.fill*100/im.nb):0;}
bool bk_tick(void){                                  // ein Schritt Hintergrundarbeit
  homing();if(ova_tick())return true;
  if(!im.on||im.vm<0||!im.nb)return false;static u8 z[BB] __attribute__((aligned(4096)));int w=0;
  for(int k=0;k<4096&&w<8&&im.fill<im.pos;k++,im.fill++){if(im.bits[im.fill/8]>>(im.fill%8)&1)continue;w++;u64 l;u32 m=seg(im.vm,im.fill,&l);
    if(!blk_rw(store_blk,l,m,z,true)){kprintf("VM %d: Festplatte konnte nicht vorbereitet werden\n",im.vm+1);im.ended=false;bk_import_abort("Schreibfehler");return true;}}
  if(im.ended&&im.fill>=im.nb){int i=im.vm;blk_flush(store_blk);im_free();store.vm[i].prep=store.dsk[i].prep=0;store_save();vm_prep_done(i);return true;}
  return w>0;}
