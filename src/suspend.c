// VM anhalten und an derselben Stelle fortsetzen. Arbeitsspeicher, Prozessoren und Geräte wandern in einen eigenen Bereich des Datenspeichers.
// Aufbau: 2 MB Verwaltung (Kopf, Belegung, struct vm, Gerätepuffer, Prozessoren), danach je 2 MB Arbeitsspeicher, Bildspeicher und Firmware. Leere Blöcke fehlen.
// Der Stand gilt erst mit dem Eintrag im Verwaltungsblock (store.sus) und verfällt, bevor die VM wieder rechnet: Danach passt er nicht mehr zu ihrer Festplatte.
#include "vmdev.h"
#define FORMAT 2u                                  // bei jeder Änderung an struct vm oder den Gerätepuffern erhöhen
#define FS (FRAME/SECT)
#define CB 65536u                                  // Blockgröße, für die sich der Host merkt, ob sie leer ist
struct shead{char magic[8];u32 crc,format,len,vmsz;u32 cpu[10];u64 khz,now,tsc;u32 nfr,nf;};
enum{J_NO,J_WAIT,J_SAVE,J_LOAD,J_MOVE,J_RECV};      // MOVE: für einen Umzug im Arbeitsspeicher angehalten, RECV: der Zustand kommt gerade von einem anderen Host
static struct{u8 op,ok;u32 k;u8*b;}jb[MAXVM];
static void drop(int i){if(jb[i].b)frame_free((u64)jb[i].b);memset(&jb[i],0,sizeof jb[i]);}
static struct{bool on,hold;int vm,rn;u32 last,cnt;u64 t;struct susp at;u32*bm;char name[33];}Z;static const char*zerr[MAXVM];static u64 zerrt[MAXVM];      // ein Snapshot mit Arbeitsspeicher entsteht gerade
int sus_state(int i){int o=jb[i].op;return Z.on&&Z.vm==i?SUS_NO:o==J_LOAD||o==J_RECV?SUS_LOAD:o?SUS_SAVE:store.sus[i].ok?SUS_HELD:SUS_NO;}
bool sus_saving(void){for(int i=0;i<MAXVM;i++)if(jb[i].op==J_WAIT||jb[i].op==J_SAVE||jb[i].op==J_MOVE)return true;return false;}
const char*vm_held(int i){int s=sus_state(i);return Z.on&&Z.vm==i?"Der Arbeitsspeicher dieser VM wird gerade für einen Snapshot festgehalten.":s==SUS_SAVE?"Diese VM wird gerade angehalten.":s==SUS_LOAD?"Diese VM wird gerade fortgesetzt.":s?"Diese VM ist angehalten. Setze sie zuerst fort oder verwirf ihren Zustand.":0;}
static u32 fmt(int i){u8 f=store.vm[i].fw;return FORMAT|(FWK(f)&&FWT(f)?tpm_id()<<8:0);}      // Ein laufendes TPM passt nur zu genau demselben Programmstand
static u32 frames(struct vm*v){return v->nfr+(v->fw?9+v->uefi:0);}
static u64*frame(struct vm*v,u32 k){if(k<v->nfr)return &v->fr[k];k-=v->nfr;return k<8?&v->vram[k]:k==8?&v->rom:&v->rom2;}
int sus_pct(int i){struct vm*v=vms[i];return jb[i].op&&v&&v->nfr?(int)(jb[i].k*100ul/frames(v)):0;}
static void cpusig(u32*o){                         // nur auf einem gleichen Prozessor rechnet ein Gast richtig weiter
  u32 r[4];cpuid(0,0,r);u32 mx=r[0];o[0]=r[1];o[1]=r[2];cpuid(1,0,r);o[2]=r[0];o[3]=r[2]&0x42D82203;o[4]=r[3];o[5]=o[6]=0;if(mx>=7){cpuid(7,0,r);o[5]=r[1];}
  cpuid(0x80000001,0,r);o[7]=r[2];o[8]=r[3]&~(1u<<11);o[9]=hw==&svm_ops;}
static bool zero(const u64*p){for(u32 i=0;i<CB/8;i+=4)if(p[i]|p[i+1]|p[i+2]|p[i+3])return false;return true;}
void sus_sig(int i,struct sussig*s){memset(s,0,sizeof*s);cpusig(s->cpu);s->khz=tsc_khz;s->format=fmt(i);s->vmsz=sizeof(struct vm);u8 f=store.vm[i].fw;s->len=(1+store.vm[i].mem_mb/2+(f?9+!!FWE(f):0))*(FRAME>>20);}
static bool vmsz_ok(u32 z){return z==sizeof(struct vm)||z==VMSZ_OLD;}
bool sus_fits(const struct sussig*s){struct sussig m;sus_sig(0,&m);return !memcmp(m.cpu,s->cpu,sizeof m.cpu)&&(s->format&255)==FORMAT&&(!(s->format>>8)||s->format>>8==tpm_id())&&vmsz_ok(s->vmsz)&&s->khz<=m.khz+m.khz/50&&s->khz>=m.khz-m.khz/50;}
static u32 idz(u32 z){struct sussig m;sus_sig(0,&m);m.khz=m.len=0;m.format=FORMAT;m.vmsz=z;return crc32(&m,sizeof m);}
u32 sus_id(void){return idz(sizeof(struct vm));}bool sus_same(u32 i){return i==sus_id()||i==idz(VMSZ_OLD);}bool sus_vsame(int v,u32 i){return sus_same(i^fmt(v)>>8);}
u32 sus_vid(int i){return sus_id()^fmt(i)>>8;}
// ---- Verwaltungsteil packen und auspacken
static u32*bits(u8*b){return (u32*)(b+sizeof(struct shead));}
u32 sus_bits(const u8*b,u32 k){return ((const u32*)(b+sizeof(struct shead)))[k];}      // belegte Blöcke zu je 64 KB im Speicherstück k
static bool runs(struct vcpu*c,struct vc*p){return c->hw&&!p->wait&&!p->boot;}      // die anderen richtet create vor dem ersten Befehl ein
static u32 pack(struct vm*v,u8*b,bool ld){
  u32 n=ALIGN_UP(sizeof(struct shead)+frames(v)*4,64);static struct vm o;
  if(!ld)memcpy(b+n,v,sizeof*v);
  else{memcpy(&o,v,sizeof o);u32 z=((struct shead*)b)->vmsz;memcpy(v,b+n,z);memset((u8*)v+z,0,sizeof*v-z);                         // Zeiger, Speicherlagen und laufende Zähler gehören zum Host und bleiben
#define K(f) v->f=o.f
    K(cur);K(gen);K(npt);K(trk);K(idx);K(state);K(fr);K(nfr);K(owned);K(rom);K(rom2);K(junk);memcpy(v->vram,o.vram,sizeof o.vram);K(ide.buf);K(ata.buf);K(cd);K(term.ctx);K(term.reply);
    K(nrx);K(ntx);K(drd);K(dwr);K(cbusy);K(busy);K(winbusy);K(pct);K(capt);K(capus);
    for(int k=0;k<2;k++){K(d[k].buf);K(d[k].lba);K(n[k].e1k);}
    for(int k=0;k<MAXVC;k++){struct vc*p=&v->vc[k],*q=&o.vc[k];p->v=q->v;p->cpu=0;p->out=false;p->vrt=q->vrt;p->seen=q->seen;p->c.hw=q->c.hw;p->c.npt=q->c.npt;p->c.npt_pa=q->c.npt_pa;p->c.id=q->c.id;p->c.cpu=q->c.cpu;}
    v->pause=false;}
  n+=ALIGN_UP(ld?((struct shead*)b)->vmsz:sizeof*v,64);
  void*p[8];u32 l[8];int m=pc_parts(v,p,l);for(int k=0;k<m;k++){if(ld)memcpy(p[k],b+n,l[k]);else memcpy(b+n,p[k],l[k]);n+=ALIGN_UP(l[k],64);}
  for(int k=0;k<v->nv;k++,n+=HWSTATE)if(!ld&&runs(&v->vc[k].c,&v->vc[k]))hw->state(&v->vc[k].c,(u64*)(b+n),false);      // eingesetzt wird erst kurz vor dem Weiterrechnen
  return n;}
static void cpus_in(struct vm*v,u8*b,u32 end){     // create leert die Register, deshalb danach alles aus struct vm noch einmal
  u8*s=b+end-v->nv*HWSTATE;struct vm*o=(void*)(b+ALIGN_UP(sizeof(struct shead)+frames(v)*4,64));
  for(int k=0;k<v->nv;k++){struct vcpu*c=&v->vc[k].c,*q=&o->vc[k].c;if(o->vc[k].wait||o->vc[k].boot)continue;
    hw->create(c,0,0,true);hw->state(c,(u64*)(s+k*HWSTATE),true);memcpy(c->r,q->r,sizeof c->r);memcpy(c->msr,q->msr,sizeof c->msr);
    c->dr6=q->dr6;c->cr2=q->cr2;c->reinject=q->reinject;c->reinj_info=q->reinj_info;c->reinj_err=q->reinj_err;c->reinj_len=q->reinj_len;}}
// Zeit überspringen: Für den Gast vergeht zwischen Anhalten und Fortsetzen keine
static void revive(struct vm*v,struct shead*h){u64 d=now_us()-h->now,z=h->tsc-rdtsc();
#define S(x) do{if(x)(x)=(x)>h->now?(x)+d:now_us();}while(0)       // Abgelaufenes ist jetzt fällig: Nach einem Neustart zählt die Uhr des Hosts wieder von vorn
  for(int i=0;i<3;i++){v->pit[i].start+=d;S(v->pit[i].next);}v->t0+=d;S(v->tnext);S(v->rtcn);S(v->downt);
  for(int i=0;i<v->nv;i++){struct lapic*a=&v->vc[i].la;if(a->start)a->start+=d;S(a->next);v->vc[i].c.tsco=z;}
  v->pause=false;v->state=VM_RUN;for(int i=0;i<v->nv;i++)kick(&v->vc[i]);}
// ---- Anhalten
const char*vm_suspend(int i,bool resume){struct vm*v=vms[i];
  if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(vm_held(i))return vm_held(i);if(vm_state(i)!=VM_RUN)return "Die VM läuft gerade nicht.";
  if(v->downt)return "Die VM fährt gerade herunter.";
  u64 at,n=(1ul+frames(v))*FS;if(!store_alloc(n,&at))return "Dafür ist nicht genug Platz frei. Der Datenspeicher nimmt den ganzen Arbeitsspeicher der VM auf.";
  u8*b=(u8*)frame_alloc();if(!b)return "Es ist nicht genug Arbeitsspeicher frei.";
  store.sus[i]=(struct susp){at/2048,n/2048,0,{0}};drop(i);jb[i].b=b;jb[i].ok=resume?2:1;jb[i].op=J_WAIT;v->pause=true;for(int k=0;k<v->nv;k++)if(v->vc[k].cpu)kick(&v->vc[k]);return 0;}
static void undo(int i){memset(&store.sus[i],0,sizeof store.sus[i]);drop(i);}
static bool io(u64 lba,u32 n,void*b,bool wr){if(ncpu>1)unlock(&kl);bool ok=blk_rw(store_blk,lba,n,b,wr);if(ncpu>1)lock(&kl);return ok;}
static u8*bounce(void){static u8*b;if(!b)b=palloc(FRAME/PAGE);return b;}      // für Stücke, die nicht am Stück liegen. Nur Kern 1 benutzt ihn
static bool page(int i,struct vm*v,u32 k,bool wr){u32*m=&bits(jb[i].b)[k];if(wr&&k<v->nfr&&shared(v,k)){*m=0;return true;}if(!wr&&!*m)return true;
  bool g=k<v->nfr&&(!wr||!whole(v,k));u8*f=g?bounce():(u8*)*frame(v,k);u64 l=store_lba+store.sus[i].at*2048ul+(1ul+k)*FS;
  if(g){if(wr)fr_get(v,k,0,FRAME,f);else memset(f,0,FRAME);}
  if(wr){*m=0;for(u32 c=0;c<FRAME/CB;c++)if(!zero((u64*)(f+c*CB)))*m|=1u<<c;}u32 w=*m;
  for(u32 c=0;c<32;){if(!(w>>c&1)){c++;continue;}u32 e=c;while(e<32&&(w>>e&1))e++;if(!io(l+c*(CB/SECT),(e-c)*(CB/SECT),f+c*CB,wr))return false;c=e;}
  return wr||!g||(vm_state(i)==VM_LOAD&&fr_put(v,k,0,FRAME,f));}
static bool save(int i,struct vm*v){struct shead*h=(void*)jb[i].b;
  if(jb[i].op==J_WAIT){
    if(v->state!=VM_RUN){undo(i);v->pause=false;return true;}                  // inzwischen ausgeschaltet
    if(vm_used(v))return true;
    v->state=VM_SAVE;h->now=now_us();h->tsc=rdtsc()+v->vc[0].c.tsco;memcpy(h->magic,"KVSUSP01",8);h->format=fmt(i);h->vmsz=sizeof*v;h->khz=tsc_khz;h->nfr=v->nfr;h->nf=frames(v);cpusig(h->cpu);
    h->len=pack(v,jb[i].b,false);jb[i].op=J_SAVE;return true;}
  for(int z=0,w=0;jb[i].k<h->nf&&z<32&&w<2;z++){if(!page(i,v,jb[i].k,true))goto bad;if(bits(jb[i].b)[jb[i].k++])w++;}
  if(jb[i].k<h->nf)return true;
  h->crc=0;h->crc=crc32(h,h->len);if(!io(store_lba+store.sus[i].at*2048ul,ALIGN_UP(h->len,SECT)/SECT,h,true)||!blk_flush(store_blk))goto bad;
  store.sus[i].ok=jb[i].ok;if(!store_save()){store.sus[i].ok=0;goto bad;}
  drop(i);v->state=VM_OFF;v->pause=false;vm_release(v);kprintf("VM %d (%s) angehalten\n",i+1,store.vm[i].name);return true;
bad:kprintf("VM %d läuft weiter, ihr Zustand konnte nicht gespeichert werden\n",i+1);revive(v,h);undo(i);return true;}
// ---- Fortsetzen
static const char*devmem(struct vm*v){if(v->fw)for(u32 k=v->nfr;k<frames(v);k++){u64*f=frame(v,k);if(!*f&&!(*f=frame_alloc()))return "Es ist nicht genug Arbeitsspeicher frei.";}return 0;}
const char*sus_begin(struct vm*v){int i=v->idx;struct susp*s=&store.sus[i];const char*e=vm_prepare(v);if(e)return e;
  e=devmem(v);
  u8*b=e?0:(u8*)frame_alloc();if(!b){vm_release(v);return "Es ist nicht genug Arbeitsspeicher frei.";}struct shead*h=(void*)b;drop(i);jb[i].b=b;
  u32 sg[10];cpusig(sg);u64 l=store_lba+s->at*2048ul;
  if(!blk_rw(store_blk,l,8,b,false))e="Der Datenspeicher meldet einen Lesefehler.";
  else if(memcmp(h->magic,"KVSUSP01",8)||h->len>FRAME||h->len<4096)e="Der festgehaltene Zustand ist beschädigt. Verwirf ihn, dann startet die VM neu.";
  else if(h->format!=fmt(i)||!vmsz_ok(h->vmsz))e="Diese VM wurde mit einer anderen KernVisor-Version angehalten. Verwirf ihren Zustand, dann startet sie neu.";
  else if(memcmp(sg,h->cpu,sizeof sg)||h->khz>tsc_khz+tsc_khz/50||h->khz<tsc_khz-tsc_khz/50)e="Diese VM wurde auf einem anderen Prozessor angehalten. Verwirf ihren Zustand, dann startet sie neu.";
  else if(!blk_rw(store_blk,l,ALIGN_UP(h->len,SECT)/SECT,b,false))e="Der Datenspeicher meldet einen Lesefehler.";
  else{u32 c=h->crc;h->crc=0;if(crc32(h,h->len)!=c||h->nfr!=v->nfr||h->nf!=frames(v)||s->len!=(1+h->nf)*(FRAME>>20))e="Der festgehaltene Zustand ist beschädigt. Verwirf ihn, dann startet die VM neu.";}
  if(e){drop(i);vm_release(v);return e;}
  v->state=VM_LOAD;v->err[0]=0;jb[i].op=J_LOAD;return 0;}
static void resume(int i,struct vm*v);
static bool load(int i,struct vm*v){struct shead*h=(void*)jb[i].b;
  for(int z=0,w=0;jb[i].k<h->nf&&z<256&&w<2;z++){u32 k=jb[i].k;if(!page(i,v,k,false)){kprintf("VM %d: Der festgehaltene Zustand ist nicht lesbar\n",i+1);goto bad;}if(bits(jb[i].b)[k])w++;jb[i].k++;}
  if(jb[i].k<h->nf)return true;
  struct susp s=store.sus[i];memset(&store.sus[i],0,sizeof s);if(!store_save()){store.sus[i]=s;goto bad;}      // ab jetzt gilt nur noch der Arbeitsspeicher
  resume(i,v);return true;
bad:drop(i);v->state=VM_OFF;vm_release(v);return true;}
static void resume(int i,struct vm*v){struct shead*h=(void*)jb[i].b;
  u32 n=pack(v,jb[i].b,true);v->dev=store.vm[i].disk_sect?store_blk:0;for(int k=0;k<2;k++){struct vmcfg*c=dcfg(i+k*MAXVM);if(v->d[k].sect)v->d[k].lba=store_lba+c->disk_start;}
  u64 ol=v->cdlba,os=v->cdsect;bool ua=v->ide.ua;if(v->fw){pc_media(v);if(v->cdlba==ol&&v->cdsect==os)v->ide.ua=ua;}
  pc_remap(v);cpus_in(v,jb[i].b,n);tpm_resumed(v);v->woke=true;revive(v,h);drop(i);net_hello(i);kprintf("VM %d (%s) fortgesetzt\n",i+1,store.vm[i].name);}
void sus_cancel(int i){int o=jb[i].op;if(!o)return;if(o==J_LOAD||o==J_MOVE||o==J_RECV)drop(i);else undo(i);if(vms[i])vms[i]->pause=false;}      // beim Laden bleibt der festgehaltene Zustand erhalten
const char*sus_discard(int i){if(sus_state(i)!=SUS_HELD)return vm_held(i)?vm_held(i):"Diese VM ist nicht angehalten.";if(bk_nostart(i))return bk_nostart(i);struct susp o=store.sus[i];
  memset(&store.sus[i],0,sizeof o);if(!store_save()){store.sus[i]=o;return "Speichern fehlgeschlagen.";}kprintf("VM %d: festgehaltener Zustand verworfen\n",i+1);return 0;}
static bool selftest(void),snapram(void);
bool sus_tick(void){static int c;if(selftest()||snapram())return true;for(int k=0;k<MAXVM;k++){int i=c++%MAXVM;if(jb[i].op&&jb[i].op<J_MOVE)return jb[i].op==J_LOAD?load(i,vms[i]):save(i,vms[i]);}return false;}
// ---- Umzug mit Arbeitsspeicher: Während die VM rechnet, sind ihre Seiten schreibgeschützt. Der erste Schreibzugriff auf ein Stück von 128 KB merkt es vor und gibt es frei.
#define MB128 0x20000u
#define PER (FRAME/MB128)
static struct{struct vm*v;u64 p[64];int np;u32 nf,k;bool first;u16*dm,*sd;u32*cr;}T;
static u64*leaf(u32 j){return (u64*)(T.p[1+j/512]+(u64)(j%512)*PAGE);}
static u64 ro(void){return hw==&svm_ops?5:0x35;}
void trk_mark(struct vm*v,u64 off,u64 n){if(T.v!=v||!n)return;for(u64 c=off/MB128;c<=(off+n-1)/MB128;c++)T.dm[c/PER]|=1<<(c%PER);}
u64*trk_leaf(struct vm*v,u32 j){return v->trk&&T.v==v?leaf(j):0;}      // feine Einblendung während des Umzugs, sonst 0
bool trk_fault(struct vm*v,u64 g){if(T.v!=v)return false;if(g>=1ul<<32){g-=1ul<<32;if(g>=v->hi)return false;g+=v->mem;}else if(g>=v->mem)return false;
  u32 j=g/FRAME,p=g%FRAME/PAGE,c=p/32;u64*t=leaf(j);if(t[p]&2){v->cur->flush=true;return true;}
  if(!own(v,j,p)){v->state=VM_ERROR;snprintf(v->err,80,"Kein Arbeitsspeicher für eine neue Gastseite");return true;}
  T.dm[j]|=1<<c;for(u32 i=c*32;i<c*32+32;i++)if(page_at(v,j,i)-mem_zero()>=FRAME)t[i]|=2;return true;}
void trk_end(struct vm*v){if(!v->trk)return;v->trk=false;if(T.v!=v)return;
  if(v->nfr){for(u32 j=0;j<v->nfr;j++)fr_map(v,j);npt_flush(v);vm_wait_out(v);}
  for(int i=0;i<T.np;i++)frame_free(T.p[i]);memset(&T,0,sizeof T);}
const char*trk_begin(int i){struct vm*v=vms[i];if(T.v)return "Der Arbeitsspeicher einer anderen VM wird gerade übertragen. Bitte versuche es gleich noch einmal.";memset(&T,0,sizeof T);
  for(T.np=0;T.np<1+(int)((v->nfr+511)/512);T.np++)if(!(T.p[T.np]=frame_alloc())){for(int k=0;k<T.np;k++)frame_free(T.p[k]);T.np=0;return "Es ist nicht genug Arbeitsspeicher frei.";}
  T.nf=frames(v);T.dm=(u16*)T.p[0];T.sd=T.dm+T.nf;T.cr=(u32*)ALIGN_UP((u64)(T.sd+T.nf),8);T.v=v;T.first=true;memset(T.sd,0xFF,T.nf*2);
  for(u32 j=0;j<v->nfr;j++){u64*t=leaf(j);for(u32 c=0;c<512;c++)t[c]=page_at(v,j,c)|ro();}
  v->trk=true;for(u32 j=0;j<v->nfr;j++)fr_map(v,j);npt_flush(v);vm_wait_out(v);return 0;}
u32 trk_collect(bool dev){struct vm*v=T.v;if(!v)return 0;u32 n=0;T.k=0;T.first=false;      // Gesammeltes wird Sendeliste, die Seiten sind danach wieder geschützt. dev: auch Bild- und Firmwarespeicher vergleichen
  for(u32 j=0;j<v->nfr;j++){u32 m=T.dm[j];if(!m)continue;T.dm[j]=0;T.sd[j]|=m;u64*t=leaf(j);for(u32 c=0;c<PER;c++)if(m>>c&1){n++;for(int q=0;q<32;q++)t[c*32+q]&=~2ul;}}
  if(n){npt_flush(v);vm_wait_out(v);}
  if(dev)for(u32 k=v->nfr;k<T.nf;k++)for(u32 c=0;c<PER;c++){u32 x=crc32((u8*)*frame(v,k)+c*MB128,MB128),*o=&T.cr[(k-v->nfr)*PER+c];if(x!=*o){*o=x;T.sd[k]|=1<<c;n++;}}
  return n;}
const u8*trk_next(u64*a){struct vm*v=T.v;if(!v)return 0;                       // nächstes Stück der Sendeliste und seine Nummer. Im ersten Durchgang fehlen leere
  for(;T.k<T.nf*PER;T.k++){u32 k=T.k/PER,c=T.k%PER;if(!T.sd[k]){T.k|=PER-1;continue;}if(!(T.sd[k]>>c&1))continue;T.sd[k]&=~(1<<c);static u8 cp[MB128] __attribute__((aligned(64)));bool in=k<v->nfr;u8*p=in&&!whole(v,k)?cp:(u8*)*frame(v,k)+c*MB128;if(p==cp)fr_get(v,k,c*MB128,MB128,cp);
    if(!in){memcpy(cp,p,MB128);p=cp;T.cr[(k-v->nfr)*PER+c]=crc32(p,MB128);}      // die Prüfsumme gehört genau zum Gesendeten
    if(T.first&&zero((u64*)p)&&zero((u64*)(p+CB)))continue;*a=PER+T.k++;return p;}
  return 0;}
int mv_hold(int i){struct vm*v=vms[i];              // 1: steht still, 0: gleich, -1: läuft nicht mehr
  if(jb[i].op==J_MOVE&&v->state==VM_SAVE)return 1;if(vm_state(i)!=VM_RUN){sus_cancel(i);return -1;}
  if(!jb[i].op){u8*b=(u8*)frame_alloc();if(!b)return -1;drop(i);jb[i].b=b;jb[i].op=J_MOVE;v->pause=true;for(int k=0;k<v->nv;k++)if(v->vc[k].cpu)kick(&v->vc[k]);}
  if(vm_used(v))return 0;
  struct shead*h=(void*)jb[i].b;v->state=VM_SAVE;h->now=now_us();h->tsc=rdtsc()+v->vc[0].c.tsco;memcpy(h->magic,"KVSUSP01",8);h->format=fmt(i);h->vmsz=sizeof*v;h->khz=tsc_khz;h->nfr=v->nfr;h->nf=frames(v);cpusig(h->cpu);
  h->len=pack(v,jb[i].b,false);h->crc=0;h->crc=crc32(h,h->len);return 1;}
const u8*mv_head(int i,u32*len){*len=((struct shead*)jb[i].b)->len;return jb[i].b;}
void mv_unhold(int i){if(jb[i].op!=J_MOVE)return;struct vm*v=vms[i];if(v->state==VM_SAVE){vm_ran(i);revive(v,(void*)jb[i].b);}else v->pause=false;drop(i);trk_end(v);}
bool mv_held(int i){return jb[i].op==J_MOVE&&vms[i]->state==VM_SAVE;}
// ---- Empfang auf dem neuen Host, direkt in den Arbeitsspeicher
const char*mv_recv(int i){struct vm*v=vm_get(i);if(!hw)return "Dieser Rechner bietet keine Virtualisierung.";const char*e=vm_prepare(v);if(!e)e=devmem(v);u8*b=e?0:(u8*)frame_alloc();if(!b){vm_release(v);return e?e:"Es ist nicht genug Arbeitsspeicher frei.";}
  drop(i);jb[i].b=b;jb[i].op=J_RECV;v->state=VM_LOAD;v->err[0]=0;vm_ran(i);return 0;}
bool mv_put(int i,u64 a,const u8*d){struct vm*v=vms[i];if(jb[i].op!=J_RECV||a>=(1ul+frames(v))*PER)return false;
  if(a>=PER){u32 j=a/PER-1;if(j<v->nfr)return fr_put(v,j,a%PER*MB128,MB128,d);}
  memcpy(a<PER?jb[i].b+a*MB128:(u8*)*frame(v,a/PER-1)+a%PER*MB128,d,MB128);return true;}
const char*mv_check(int i){struct vm*v=vms[i];struct shead*h=(void*)jb[i].b;struct sussig g;sus_sig(i,&g);u32 sg[10];cpusig(sg);if(jb[i].op!=J_RECV||memcmp(h->magic,"KVSUSP01",8)||h->len>FRAME||h->len<4096)return "Der Zustand der VM ist beschädigt.";
  u32 c=h->crc;h->crc=0;return crc32(h,h->len)!=c||h->format!=fmt(i)||!vmsz_ok(h->vmsz)||h->nfr!=v->nfr||h->nf!=frames(v)||memcmp(sg,h->cpu,sizeof sg)?"Der Zustand der VM ist beschädigt.":0;}
void mv_go(int i){if(jb[i].op==J_RECV)resume(i,vms[i]);}
void trk_stop(int i){if(vms[i])trk_end(vms[i]);}
// ---- Snapshot mit Arbeitsspeicher. Die VM rechnet weiter, während ihr Speicher in den Datenspeicher wandert. Für die letzten Änderungen, die Verwaltung und den Eintrag der Festplatten steht sie kurz still,
// deshalb gehören Festplatten und Arbeitsspeicher zu genau demselben Augenblick. Geht unterwegs etwas schief, entsteht kein Snapshot, und die VM läuft weiter.
const char*snap_ram(int i,const char*name){struct vm*v=vms[i];const char*e;
  if(!store_blk||!store.vm[i].disk_sect)return "Diese VM hat keine Festplatte.";if(vm_held(i))return vm_held(i);if(vm_state(i)!=VM_RUN)return "Der Arbeitsspeicher lässt sich nur bei einer laufenden VM festhalten.";
  if(Z.on)return "Gerade entsteht schon ein anderer Snapshot mit Arbeitsspeicher.";if(vm_going_down(i))return "Die VM fährt gerade herunter.";if(vm_prep(i)>=0)return "Die Festplatte wird gerade noch bearbeitet.";
  if(bk_nostart(i))return bk_nostart(i);if(vm_cloning(i))return "Diese VM wird gerade geklont.";if(host_ending())return "Der Host wird gerade beendet.";
  u64 at,n=(1ul+frames(v))*FS;if(!store_alloc(n,&at))return "Dafür ist nicht genug Platz frei. Ein Snapshot reserviert so viel Platz wie die Festplatten und der Arbeitsspeicher der VM.";
  store.sus[i]=(struct susp){at/2048,n/2048,0,{0}};                          // merkt den Platz nur vor, gültig wird er erst mit der Snapshot-Tabelle
  e=snap_room(i);u32*b=e?0:(u32*)frame_alloc();if(!e&&!b)e="Es ist nicht genug Arbeitsspeicher frei.";if(!e)e=trk_begin(i);
  if(e){if(b)frame_free((u64)b);memset(&store.sus[i],0,sizeof store.sus[i]);return e;}
  memset(b,0,FRAME);memset(&Z,0,sizeof Z);Z.at=store.sus[i];Z.vm=i;Z.bm=b;strlcpy(Z.name,name,sizeof Z.name);Z.on=true;zerr[i]=0;return 0;}
int snap_pct(int i){if(!Z.on||Z.vm!=i||!vms[i])return -1;return Z.rn?99:(int)MIN(99ul,T.k*100ul/(frames(vms[i])*PER));}
const char*snap_err(int i){return zerr[i]&&now_us()<zerrt[i]?zerr[i]:"";}
static bool sn_put(u64 a,const u8*d){u32 k=a/PER-1,s=a%PER*2,m=(zero((const u64*)d)?0:1)|(zero((const u64*)(d+CB))?0:2);Z.bm[k]=(Z.bm[k]&~(3u<<s))|m<<s;return !m||io(store_lba+Z.at.at*2048ul+a*(MB128/SECT),MB128/SECT,(void*)d,true);}
static void sn_end(const char*e){int i=Z.vm;zerr[i]=e;zerrt[i]=now_us()+600000000;memset(&store.sus[i],0,sizeof store.sus[i]);if(vms[i]){if(jb[i].op==J_MOVE)mv_unhold(i);else trk_end(vms[i]);}frame_free((u64)Z.bm);Z.on=false;if(e)kprintf("VM %d: kein Snapshot angelegt. %s\n",i+1,e);}
void snap_stop(void){if(Z.on)sn_end("Der Host wird beendet.");}
static const char*sn_fin(void){int i=Z.vm;struct shead*h=(void*)jb[i].b;memcpy(bits(jb[i].b),Z.bm,h->nf*4);h->crc=0;h->crc=crc32(h,h->len);
  if(!io(store_lba+Z.at.at*2048ul,ALIGN_UP(h->len,SECT)/SECT,h,true)||!blk_flush(store_blk))return "Der Datenspeicher meldet einen Schreibfehler.";return snap_add(i,Z.name,&Z.at);}
static bool snapram(void){if(!Z.on)return false;int i=Z.vm;struct vm*v=vms[i];u64 a;const u8*d;
  if(!v||T.v!=v||(!mv_held(i)&&vm_state(i)!=VM_RUN)){sn_end("Die VM wurde inzwischen ausgeschaltet.");return true;}if(host_ending()){sn_end("Der Host wird beendet.");return true;}
  if(Z.hold&&!mv_held(i)){int h=mv_hold(i);if(h<0)sn_end("Die VM wurde inzwischen ausgeschaltet.");else if(h){Z.t=now_us();trk_collect(true);}return true;}
  for(int n=0;n<8;n++){if((d=trk_next(&a))){if(!sn_put(a,d)){sn_end("Der Datenspeicher meldet einen Schreibfehler.");return true;}if(T.v!=v)return true;Z.cnt++;continue;}
    if(Z.hold){sn_end(sn_fin());if(!zerr[i])kprintf("VM %d: Arbeitsspeicher in %u Stücken gesichert, Pause %lu ms\n",i+1,Z.cnt,(now_us()-Z.t)/1000);return true;}
    u32 r=trk_collect(false);Z.hold=r<=64||++Z.rn>8||(Z.rn>2&&r>Z.last/4*3);Z.rn+=!Z.rn;Z.last=r;return true;}
  return true;}
// ---- Nur mit dem Startwort trktest: Umzug in einen zweiten Speicherbereich, danach muss jedes Byte übereinstimmen
static bool selftest(void){static int on=-1,ph;static u64 nx,*sh;static u32 rn,cn,tot;struct vm*v=vms[0];u64 a;const u8*d;if(on<0)on=strstr(boot.cmdline,"trktest")!=0;if(!on)return false;
  if(!ph){if(vm_state(0)!=VM_RUN||now_us()<nx||now_us()-v->t0<5000000)return false;if(!sh){sh=(u64*)frame_alloc();for(u32 k=0;k<frames(v);k++)sh[k]=frame_alloc();}else for(u32 k=0;k<frames(v);k++)memset((void*)sh[k],0,FRAME);
    const char*e=trk_begin(0);if(e){kprintf("Speicherprüfung: %s\n",e);on=0;return false;}ph=1;rn=cn=0;return true;}
  if(vm_state(0)!=VM_RUN&&!mv_held(0)&&ph!=2){ph=0;trk_stop(0);return false;}
  if(ph==2){int h=mv_hold(0);if(h<0){ph=0;return false;}if(h){trk_collect(true);ph=3;}return true;}
  for(int i=0;i<16;i++){if(!(d=trk_next(&a))){
      if(ph==1){if(++rn>6)ph=2;else trk_collect(false);return true;}
      u32 bad=0;for(u32 k=0;k<frames(v);k++)if(memcmp((void*)sh[k],k<v->nfr?(fr_get(v,k,0,FRAME,bounce()),(void*)bounce()):(void*)*frame(v,k),FRAME))bad++;tot++;
      mv_unhold(0);kprintf("Speicherprüfung %u: %u Runden, %u Stücke, %u Abweichungen\n",tot,rn,cn,bad);ph=0;nx=now_us()+2000000;return true;}
    memcpy((u8*)sh[a/PER-1]+a%PER*MB128,d,MB128);cn++;}
  return true;}
