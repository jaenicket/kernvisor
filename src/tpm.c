// Virtuelles TPM 2.0 je VM. Gerechnet wird mit der Referenz der Trusted Computing Group (Ordner tpm), hier liegen das Gerät mit CRB-Schnittstelle, die Zeiteinteilung und der dauerhafte Speicher.
// Die Referenz kennt nur ein TPM. Alle ihre Variablen liegen deshalb in einem eigenen Abschnitt des Kernels (_tpms bis _tpme), und jede VM hat davon eine Kopie, die für einen Befehl eingesetzt wird.
// Ein Befehl kann Sekunden dauern, etwa ein neuer RSA-Schlüssel. Er rechnet in Scheiben von 4 ms, ohne die große Sperre zu halten. So kommen alle VMs weiter dran.
// Die Referenz liest auch Daten, die von außen stammen, etwa den Speicher eines TPM aus einer Sicherungsdatei. Sie läuft deshalb in Ring 3 mit eigenen Seitentabellen: Sie sieht nur ihre Variablen, ihren Stapel,
// den Briefkasten kv_box und den Programmtext. Verlässt sie diesen Bereich, bricht der Kernel den Befehl ab, und nur das TPM dieser VM meldet einen Fehler.
#include "vmdev.h"
#include "tpm/kvtpm.h"
#define BASE 0xFED40000ul
#define BUF KV_CMDSIZE                             // liegt hinter den Registern
#define SLOT(k) (0x90000u+(k)*0x10000u)            // zwei Kopien des dauerhaften Speichers hinter den UEFI-Einstellungen
#define STACK 128                                  // Seiten
#define LIMIT 600000000ul                          // µs Rechenzeit, danach gilt ein Befehl als hängengeblieben
struct tpmst{u8 on,granted,idle,err,start,power,canc,dead;u32 seq;u8 buf[BUF];u8 nv[KV_NVSIZE];bool nvok;u8 img[] __attribute__((aligned(64)));};
struct nvh{char magic[8];u32 crc,seq,len;u8 pad[492];}PACKED;
static struct tpmst*tp[MAXVM];
extern u8 _tpms[],_tpme[],_gates[],_gatee[],_kstart[],_krodata[];static u8*tmpl;struct kv_box kv_box;
#define IMG ((u32)(_tpme-_tpms))
static struct{int vm,last;bool power,bad;volatile bool out;u32 gen,ask;u64 end,used;void*back;u8*st;struct frame f;u8 fx[512] __attribute__((aligned(16)));}J={.vm=-1};
static u8 fx0[512] __attribute__((aligned(16)));    // Rechenregister im Grundzustand

// ---- Ring 3
static u64*bt;                                     // Seitentabellen des TPM. Alle Adressen sind dieselben wie im Kernel, der Rest fehlt
void box_go(void**save,struct frame*f,u64 cr3),box_back(void*save) __attribute__((noreturn));
static void map(const void*p,u64 n,u32 fl){
  for(u64 a=(u64)p&~(PAGE-1);a<(u64)p+n;a+=PAGE){u64*l=bt;for(int s=39;s>12;s-=9){u64*e=&l[a>>s&511];if(!*e)*e=(u64)palloc(1)|7;l=(u64*)(*e&~0xFFFul);}l[a>>12&511]=a|fl;}}
static void box_init(void){
  tmpl=palloc((IMG+PAGE-1)/PAGE);memcpy(tmpl,_tpms,IMG);J.st=palloc(STACK);bt=palloc(1);*(u16*)fx0=0x37F;*(u32*)(fx0+24)=0x1F80;
  map(_kstart,_tpms-_kstart,5);map(_tpms,IMG,7);map(J.st,STACK*PAGE,7);map(&kv_box,sizeof kv_box,7);          // 5: nur lesen, 7: auch schreiben
  map(_gates,_gatee-_gates,3);for(int i=0;i<ncpu;i++)map((u8*)cpu_ist(i)-16384,16384,3);}                   // 3: nur für den Kernel, damit Interrupts ankommen
void tpm_trap(struct frame*f){                     // aus isr(): Takt, Auftrag an den Kernel oder verbotener Zugriff
  if(f->vec==32&&now_us()<J.end)return;
  J.ask=f->vec==0x80?f->rdi:0;J.bad=f->vec<32;J.f=*f;asm volatile("fxsave64 %0":"=m"(J.fx));box_back(J.back);}
static void slice(void){
  struct frame*g=(struct frame*)(gate_stk+GATESTK)-1;*g=J.f;g->cs=0x223;g->ss=0x21B;g->rfl=(g->rfl&0xCD5)|0x202;
  kv_box.ms=now_us()/1000+1;asm volatile("fxrstor64 %0"::"m"(J.fx));box_go(&J.back,g,(u64)bt);asm volatile("fxrstor64 %0"::"m"(fx0));}

// ---- Dauerhafter Speicher
static u64 lba(int i){return store_blk&&store.nv[i]?store_lba+(u64)store.nv[i]*2048:0;}
static u8 sb[512+KV_NVSIZE] __attribute__((aligned(4096)));
static u32 sum(void){struct nvh*h=(void*)sb;u32 o=h->crc;h->crc=0;u32 c=crc32(sb,sizeof sb);h->crc=o;return c;}
static void nv_load(int i){struct tpmst*t=tp[i];struct nvh*h=(void*)sb;u64 l=lba(i);if(!store_blk)return;t->nvok=false;t->seq=0;if(!l)return;bool any=false;
  for(int k=0;k<2;k++)if(blk_rw(store_blk,l+SLOT(k)/SECT,sizeof sb/SECT,sb,false)&&!memcmp(h->magic,"KVTPM001",8)){any=true;if(h->len==KV_NVSIZE&&h->crc==sum()&&(!t->nvok||h->seq>t->seq)){t->nvok=true;t->seq=h->seq;memcpy(t->nv,sb+512,KV_NVSIZE);}}
  if(any&&!t->nvok)kprintf("VM %d: Der Speicher ihres TPM ist beschädigt, es wird neu angelegt\n",i+1);}
static void nv_save(int i){struct tpmst*t=tp[i];struct nvh*h=(void*)sb;u64 l=lba(i);if(!l)return;
  memset(sb,0,512);memcpy(h->magic,"KVTPM001",8);h->seq=++t->seq;h->len=KV_NVSIZE;memcpy(sb+512,t->nv,KV_NVSIZE);h->crc=sum();
  if(!blk_rw(store_blk,l+SLOT(t->seq&1)/SECT,sizeof sb/SECT,sb,true)||!blk_flush(store_blk))kprintf("VM %d: Der Speicher ihres TPM konnte nicht gesichert werden\n",i+1);}
bool tpm_wipe(u64 l){memset(sb,0,sizeof sb);bool ok=true;for(int k=0;k<2;k++)ok&=blk_rw(store_blk,l+SLOT(k)/SECT,sizeof sb/SECT,sb,true);return ok&&blk_flush(store_blk);}      // l: Anfang des Bereichs mit den UEFI-Einstellungen
void tpm_forget(int i){if(tp[i]){tp[i]->nvok=false;memset(tp[i]->nv,0,KV_NVSIZE);memset(tp[i]->img,0,IMG);}}
void tpm_erase(int i){tpm_forget(i);if(lba(i))tpm_wipe(lba(i));}

// ---- Zeiteinteilung. Auf dem Stapel bleiben Schlüssel zurück, er wird deshalb vor jedem Wechsel der VM geleert.
u32 tpm_id(void){static u32 c;if(!c){c=crc32(_kstart,_krodata-_kstart)&0xFFFFFF;c+=!c;}return c;}      // Ein laufendes TPM lässt sich nur in genau diesem Programmstand fortsetzen
bool tpm_busy(int i){return tp[i]&&tp[i]->on&&(tp[i]->start||tp[i]->power||J.vm==i);}
void tpm_stop(int i){if(J.vm==i){while(J.out)cpu_relax();J.gen++;J.vm=-1;}if(tp[i])tp[i]->on=tp[i]->start=tp[i]->power=0;}      // wie ein Stromausfall mitten im Befehl
void tpm_reset(struct vm*v,bool fresh){int i=v->idx;tpm_stop(i);if(!v->uefi||!FWT(store.vm[i].fw))return;
  if(!tmpl)box_init();
  if(!tp[i])tp[i]=palloc((sizeof(struct tpmst)+IMG+PAGE-1)/PAGE);struct tpmst*t=tp[i];
  if(fresh)nv_load(i);t->granted=t->err=t->canc=t->dead=0;t->idle=1;memset(t->buf,0,BUF);t->power=t->on=1;}
void*tpm_mem(struct vm*v,u32*n){int i=v->idx;if(!v->uefi||!FWT(store.vm[i].fw))return 0;
  if(!tmpl)box_init();
  if(!tp[i])tp[i]=palloc((sizeof(struct tpmst)+IMG+PAGE-1)/PAGE);*n=sizeof(struct tpmst)+IMG;return tp[i];}
void tpm_resumed(struct vm*v){int i=v->idx;struct tpmst*t=tp[i];if(!t||!t->on||!FWT(store.vm[i].fw))return;      // der festgehaltene Zustand gilt, auch auf der Platte. Die Nummer muss über beiden Kopien liegen
  u32 s=t->seq;struct nvh*h=(void*)sb;u64 l=lba(i);for(int k=0;l&&k<2;k++)if(blk_rw(store_blk,l+SLOT(k)/SECT,sizeof sb/SECT,sb,false)&&!memcmp(h->magic,"KVTPM001",8)&&h->crc==sum())s=MAX(s,h->seq);t->seq=s;nv_save(i);}
static void refuse(struct tpmst*t){static const u8 fail[10]={0x80,1,0,0,0,10,0,0,1,1};memset(t->buf,0,BUF);memcpy(t->buf,fail,10);t->start=t->canc=0;}      // TPM_RC_FAILURE
bool tpm_tick(void){static int c;if(J.out||(!cpu_id()&&ncpu>1))return false;                 // Kern 1 bedient Netzwerk und Oberfläche
  if(J.vm<0){int i=0,k=0;for(;k<MAXVM;k++){i=c++%MAXVM;if(tp[i]&&tp[i]->on&&(tp[i]->power||tp[i]->start))break;}if(k==MAXVM)return false;
    struct tpmst*t=tp[i];J.vm=i;J.power=t->power;J.used=0;if(J.power||J.last!=i)memset(J.st,0,STACK*PAGE);J.last=i;memcpy(_tpms,J.power?tmpl:t->img,IMG);memset(&kv_box,0,sizeof kv_box);kv_box.power=J.power;
    if(J.power){kv_box.nvok=t->nvok;memcpy(kv_box.nv,t->nv,KV_NVSIZE);}
    else{memcpy(kv_box.cmd,t->buf,BUF);u32 n=__builtin_bswap32(*(u32*)(t->buf+2));kv_box.n=n<10?10:n>BUF?BUF:n;kv_box.canc=t->canc;}
    memset(&J.f,0,sizeof J.f);J.f.rip=(u64)kv_box_main;J.f.rsp=(u64)J.st+STACK*PAGE-8;memcpy(J.fx,fx0,512);}
  u32 g=J.gen;u64 t0=now_us();J.end=t0+4000;J.out=true;
  if(ncpu>1)unlock(&kl);
  slice();u64 d=now_us()-t0;barrier();J.out=false;
  if(ncpu>1)lock(&kl);
  if(J.gen!=g)return true;                         // die VM wurde inzwischen ausgeschaltet oder neu gestartet
  if((J.used+=d)>LIMIT)J.bad=true;
  if(!J.bad){if(J.ask==KV_RND)rnd_bytes(kv_box.rnd,sizeof kv_box.rnd);if(J.ask!=KV_DONE)return true;}
  int i=J.vm;struct tpmst*t=tp[i];J.vm=-1;
  if(J.bad){                                       // Der Zustand vor dem Befehl gilt weiter, auch auf der Platte
    if(!t->err)kprintf("VM %d: Ihr TPM wurde angehalten, denn sein Inhalt ist beschädigt (Ausnahme %lu bei %lx)\n",i+1,J.f.vec,J.f.rip);
    t->err=1;if(J.power)t->power=0,t->dead=1;else refuse(t);return true;}
  if(kv_box.fail)kprintf("VM %d: Ihr TPM meldet einen inneren Fehler\n",i+1);
  if(kv_nv_changed||(J.power&&!t->nvok)){kv_nv_changed=0;memcpy(t->nv,kv_nv,KV_NVSIZE);t->nvok=true;nv_save(i);}
  memcpy(t->img,_tpms,IMG);u32 n=kv_box.res;
  if(J.power){t->power=0;t->err=!n;return true;}
  memset(t->buf,0,BUF);memcpy(t->buf,kv_box.rsp,MIN(n,BUF));t->start=t->canc=0;return true;}

// ---- Register nach dem PC-Client-Profil: „Command Response Buffer“, nur Lokalität 0
bool tpm_page(struct vm*v,u64 g){struct tpmst*t=tp[v->idx];return t&&t->on&&g>>12==BASE>>12;}
static u32 rd(struct tpmst*t,u32 o){switch(o){
  case 0x00:return 0x80|(t->granted?2:0);          // LOC_STATE: gültig, Lokalität vergeben
  case 0x0C:return t->granted;                     // LOC_STS
  case 0x30:return 1|1<<4|3<<11|1<<14|1<<17|1<<24; // INTF_ID: CRB
  case 0x34:return 0x00011234;
  case 0x40:return 0;case 0x44:return (t->err?1:0)|(t->idle?2:0);case 0x48:return t->canc;case 0x4C:return t->start;
  case 0x58:case 0x64:return BUF;case 0x5C:case 0x68:return BASE+0x80;}return 0;}
void tpm_io(struct vm*v,u64 g,int sz,u64*x,bool wr){struct tpmst*t=tp[v->idx];u32 o=g&0xFFF;
  if(o>=0x80){u32 k=o-0x80;if(k+sz>BUF){if(!wr)*x=~0ul;return;}if(!wr){*x=0;memcpy(x,t->buf+k,sz);}else if(!t->start&&t->granted&&!t->idle)memcpy(t->buf+k,x,sz);return;}
  if(!wr){*x=rd(t,o&~3u)>>(o&3)*8;return;}
  if(o&3)return;u32 q=*x;switch(o){
  case 0x08:if(q&1)t->granted=1;if(q&2&&!t->start)t->granted=0;break;
  case 0x40:if(t->start||!t->granted)break;if(q&1)t->idle=0;if(q&2)t->idle=1;break;
  case 0x48:t->canc=q&1;if(J.vm==v->idx&&!J.power)kv_box.canc=q&1;break;
  case 0x4C:if((q&1)&&!t->start&&t->granted&&!t->idle){if(t->dead){refuse(t);break;}t->start=1;for(int i=1;i<ncpu;i++)if(cpus[i].idle){cpus[i].idle=0;smp_wake(i);break;}}break;}}
