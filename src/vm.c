// Virtuelle Maschinen: Speicher, Geräte, Linux-Start, Scheduler
#include "vmdev.h"
struct vm*vms[MAXVM];
static u32 modk=~0u,modi=~0u;
u32 mod_find(const char*n){for(int i=0;i<boot.nmod;i++)if(!strcmp(boot.mod[i].name,n))return i;return ~0u;}
bool vm_guest_present(void){modk=mod_find("guest-kernel");modi=mod_find("guest-initrd");return modk!=~0u&&modi!=~0u;}
void vm_media(int i){if(vms[i]&&vms[i]->fw)pc_media(vms[i]);}
bool gpa_read(struct vcpu*c,u64 a,void*b,u32 n){return gcopy(vms[c->id/MAXVC],a,b,n,false);}
void npt_map(struct vm*v,u64 g,u64 h){v->npt[1024+g/FRAME]=h?h|(hw==&svm_ops?0x87:0xB7):0;}
// ---- Speicher-Überbelegung: Noch unberührte Gastseiten teilen sich eine gemeinsame, nur lesbare Null-Seite. Erst der erste Schreibzugriff belegt eigene Seiten zu 4 KiB.
//      Ist ein Stück von 2 MiB halb voll, wird daraus ein ganzer Rahmen, das spart dem Prozessor Übersetzungen. Leere Seiten holt reclaim_tick zurück.
static u64 gzero;                                   // die gemeinsame Null-Seite (2 MiB), einmal belegt, nie beschrieben
static u16*fcn[MAXVM];                              // eigene Seiten je Stück, solange es aus einzelnen Seiten besteht
#define PA(e) ((e)&0xFFFFFFFFFF000ul)
static inline bool isz(u64 a){return (a&~(FRAME-1))==gzero;}
static inline u64 fl(bool big,bool w){return (hw==&svm_ops?5:0x35)|(big?0x80:0)|(w?2:0);}
static inline bool split(u64 f){return f&1;}
static inline u64*tab(u64 f){return (u64*)(f&~1ul);}
u64 mem_zero(void){if(!gzero){gzero=frame_alloc();}return gzero;}   // frame_alloc liefert sie genullt
bool shared(struct vm*v,u32 j){return v->fr[j]==gzero;}
u64 whole(struct vm*v,u32 j){return split(v->fr[j])?0:v->fr[j];}
u64 page_at(struct vm*v,u32 j,u32 c){u64 f=v->fr[j];return split(f)?PA(tab(f)[c]):f+c*PAGE;}
static inline u64*nptp(struct vm*v,u32 j){return &v->npt[1024+(j<1536?j:j+512)];}
void fr_map(struct vm*v,u32 j){u64 f=v->fr[j],*t=trk_leaf(v,j);*nptp(v,j)=t?(u64)t|7:split(f)?(u64)tab(f)|7:f|fl(true,f!=gzero);}
// Bevor sich eine Zuordnung ändert, verlässt jeder Kern den Gast und verwirft vor dem Weiterrechnen alte Übersetzungen. Sonst läse er noch die alte Seite.
static void quiet(struct vm*v){npt_flush(v);vm_wait_out(v);}void vm_quiet(struct vm*v){quiet(v);}
static bool tight(void){return mem_pages()<mem_total()/PAGE/4;}
static bool reclaim(struct vm*v,u32 j,bool hard);
static bool rescue(void){                           // Der Speicher ist aus: alle VMs nach leeren Seiten absuchen
  static u64 nx;u64 t=now_us(),b=mem_pages();if(t<nx)return false;
  for(int i=0;i<MAXVM;i++)for(u32 j=0;vms[i]&&vm_state(i)==VM_RUN&&j<vms[i]->nfr;j++)reclaim(vms[i],j,true);
  u64 n=now_us();nx=n+MAX(1000000ul,(n-t)*10);return mem_pages()>b;}
static void fr_drop(struct vm*v,u32 j){u64 f=v->fr[j];if(f==gzero)return;
  if(split(f)){u64*t=tab(f);for(int c=0;c<512;c++)if(!isz(PA(t[c])))page_free(PA(t[c]));page_free((u64)t);v->owned-=MIN(v->owned,(u32)fcn[v->idx][j]);}
  else{frame_free(f);v->owned-=MIN(v->owned,512u);}
  fcn[v->idx][j]=0;v->fr[j]=gzero;}
// Das ganze Stück j auf einen Rahmen legen. Nur, wenn reichlich Speicher da ist; sonst bleibt es bei einzelnen Seiten
static bool join(struct vm*v,u32 j){
  u32 n=shared(v,j)?0:fcn[v->idx][j];if(v->trk||tight()||mem_frames()<64||!mem_may_grow(v,512-n))return false;u64 f=frame_alloc();if(!f)return false;
  quiet(v);if(n)for(int c=0;c<512;c++){u64 a=page_at(v,j,c);if(!isz(a))memcpy((u8*)f+c*PAGE,(void*)a,PAGE);}
  fr_drop(v,j);v->fr[j]=f;v->owned+=512;fr_map(v,j);return true;}
// Gastseite c im Stück j bei Bedarf eigens belegen und beschreibbar einblenden. 0 nur bei echtem Speichermangel.
u64 own(struct vm*v,u32 j,u32 c){
  u64 a=page_at(v,j,c);if(!isz(a))return a;
  if(!mem_may_grow(v,1)&&!(rescue()&&mem_may_grow(v,1)))return 0;      // die Obergrenze oder die Zusagen der anderen VMs stehen entgegen
  if(shared(v,j)){u64*t=(u64*)page_alloc();if(!t)return 0;for(int k=0;k<512;k++)t[k]=(gzero+k*PAGE)|fl(false,false);v->fr[j]=(u64)t|1;fcn[v->idx][j]=0;}
  u64*t=tab(v->fr[j]),*l=trk_leaf(v,j);u32 b=c,e=c+1;for(u32 q=16;q<=(v->b.num?16u:128u)&&!tight()&&mem_may_grow(v,q);q*=2){b=c&~(q-1);e=b+q;if(q>=fcn[v->idx][j])break;}   // gleich die Nachbarn mitnehmen, umso mehr, je voller das Stück schon ist: Das spart Ausstiege
  quiet(v);
  for(u32 k=b;k<e;k++)if(isz(PA(t[k]))){u64 p=page_alloc();if(!p){if(k<=c&&isz(PA(t[c]))){fr_map(v,j);return 0;}break;}
    t[k]=p|fl(false,true);if(l)l[k]=p|fl(false,false);v->owned++;fcn[v->idx][j]++;}
  fr_map(v,j);if(fcn[v->idx][j]>=256&&!v->b.num)join(v,j);
  return page_at(v,j,c);}
// Stück j wieder freigeben und auf die gemeinsame Null-Seite zeigen lassen (nur lesbar einblenden)
void reshare(struct vm*v,u32 j){if(shared(v,j))return;quiet(v);fr_drop(v,j);u64*l=trk_leaf(v,j);if(l)for(int c=0;c<512;c++)l[c]=(gzero+c*PAGE)|fl(false,false);fr_map(v,j);}
void fr_get(struct vm*v,u32 j,u32 off,u32 n,void*o){u8*p=o;if(whole(v,j)){memcpy(p,(u8*)whole(v,j)+off,n);return;}
  while(n){u32 k=MIN(n,(u32)PAGE-off%(u32)PAGE);memcpy(p,(u8*)page_at(v,j,off/PAGE)+off%PAGE,k);p+=k;off+=k;n-=k;}}
static bool pzero(const void*b){const u64*p=b;for(u32 i=0;i<PAGE/8;i+=4)if(p[i]|p[i+1]|p[i+2]|p[i+3])return false;return true;}
bool fr_put(struct vm*v,u32 j,u32 off,u32 n,const void*o){   // ganze Seiten hineinschreiben, leere bleiben ohne eigenen Speicher
  const u8*p=o;if(n==FRAME&&shared(v,j)){u32 z=0;for(int c=0;c<512;c++)z+=pzero(p+c*PAGE);if(z<=64)join(v,j);}
  for(;n;n-=PAGE,off+=PAGE,p+=PAGE){u64 a=page_at(v,j,off/PAGE);if(isz(a)){if(pzero(p))continue;if(!(a=own(v,j,off/PAGE)))return false;}memcpy((void*)a,p,PAGE);}
  return true;}
// Leere Seiten im Stück j zurückholen, während die VM rechnet. Erst zählen, dann den Gast kurz festhalten und noch einmal prüfen.
static bool reclaim(struct vm*v,u32 j,bool hard){
  if(v->trk||v->pause||shared(v,j))return false;u64 f=v->fr[j];bool s=split(f);u32 z=0,min=s?(hard?1:16):(hard?16:320);
  for(int c=0;c<512;c++){u64 a=page_at(v,j,c);z+=!isz(a)&&pzero((void*)a);}
  if(z<min)return false;
  u64*t=s?tab(f):0;quiet(v);
  if(!s){u32 q=0;for(int c=0;c<512;c++)q+=pzero((u8*)f+c*PAGE);if(q==512){fr_drop(v,j);fr_map(v,j);return true;}
    if(q<min||!(t=(u64*)page_alloc()))return false;for(int c=0;c<512;c++)t[c]=(f+c*PAGE)|fl(false,true);v->fr[j]=(u64)t|1;fcn[v->idx][j]=512;}
  for(int c=0;c<512;c++){u64 a=PA(t[c]);if(isz(a)||!pzero((void*)a))continue;t[c]=(gzero+c*PAGE)|fl(false,false);page_free(a);v->owned--;fcn[v->idx][j]--;}
  if(!fcn[v->idx][j])fr_drop(v,j);
  fr_map(v,j);return true;}
// Der Gast braucht den Inhalt der n Seiten ab c nicht mehr. Vorher vm_quiet. Liefert, wie viele Seiten frei wurden.
u32 fr_give(struct vm*v,u32 j,u32 c,u32 n){
  if(shared(v,j)||v->trk)return 0;u32 b=v->owned;u64 f=v->fr[j];
  if(!c&&n==512)fr_drop(v,j);
  else{if(!split(f)){u64*t=(u64*)page_alloc();if(!t)return 0;for(int k=0;k<512;k++)t[k]=(f+k*PAGE)|fl(false,true);v->fr[j]=(u64)t|1;fcn[v->idx][j]=512;}
    u64*t=tab(v->fr[j]);for(u32 k=c;k<c+n;k++){u64 a=PA(t[k]);if(isz(a))continue;t[k]=(gzero+k*PAGE)|fl(false,false);page_free(a);v->owned--;fcn[v->idx][j]--;}
    if(!fcn[v->idx][j])fr_drop(v,j);}
  fr_map(v,j);return b-v->owned;}
static void reclaim_tick(u64 t){                    // reihum, eine Runde dauert mindestens 20 s, bei knappem Speicher geht es schneller
  static u64 nx;static int i;static u32 j;if(t<nx||!gzero)return;bool h=tight();u32 all=1;for(int k=0;k<MAXVM;k++)if(vm_state(k)==VM_RUN)all+=vms[k]->nfr;nx=t+(h?2000:MAX(16000u,20000000u/all));
  for(int n=0;n<=MAXVM;n++){struct vm*v=vms[i];if(v&&v->state==VM_RUN&&j<v->nfr){reclaim(v,j++,h);return;}i=(i+1)%MAXVM;j=0;}}
u64 vm_own_mb(int i){struct vm*v=vms[i];return v?((u64)v->owned+255)/256:0;}   // tatsächlich belegter Speicher einer VM
u64 mem_committed(void){u64 m=0;for(int i=0;i<MAXVM;i++)if(vm_state(i)==VM_RUN||vm_state(i)==VM_SAVE||vm_state(i)==VM_LOAD||vm_state(i)==VM_HALTED)m+=store.vm[i].mem_mb;return m;}   // zugesagter Speicher aller laufenden VMs
static inline bool mem_live(int i){return vm_state(i)==VM_RUN||vm_state(i)==VM_SAVE||vm_state(i)==VM_LOAD||vm_state(i)==VM_HALTED;}
static inline u32 r_pages(int i){return storex.memr[i].reserve*256u;}   // garantierte Seiten
static inline u32 l_pages(int i){return storex.memr[i].limit*256u;}     // Obergrenze in Seiten, 0 = ohne
// ---- Ressourcenpools: Die Gruppe einer VM ist zugleich ihr Pool. Seine Reservierung bleibt für die Gruppe frei, auch wenn dort gerade nichts läuft.
static int pool_find(const char*n){if(n[0])for(int p=0;p<MAXPOOL;p++)if(!strcmp(storex.pool[p].name,n))return p;return -1;}
static inline u32 vm_owned(int k){return vms[k]?vms[k]->owned:0;}
// Seiten, die für noch offene Zusagen frei bleiben müssen. ex: diese VM belegt gleich n weitere Seiten (-1 = keine)
static u64 open_claims(int ex,u32 n){
  u64 need=0,sh[MAXPOOL]={0},own[MAXPOOL]={0};
  for(int k=0;k<MAXVM;k++){int p=pool_find(storex.vmgroup[k]);u32 o=vm_owned(k),r=k!=ex&&mem_live(k)?r_pages(k):0,s=r>o?r-o:0;
    if(p<0)need+=s;else{sh[p]+=s;own[p]+=o+(k==ex?n:0);}}
  for(int p=0;p<MAXPOOL;p++)if(storex.pool[p].name[0]){u64 r=storex.pool[p].reserve*256ul,s=r>own[p]?r-own[p]:0;need+=MAX(s,sh[p]);}
  return need+need/256;}                             // samt Platz für die Seitentabellen
// Summe aller Zusagen in Seiten, als liefe die VM add schon mit (-1 = keine)
static u64 all_claims(int add){
  u64 sum=0,in[MAXPOOL]={0};
  for(int k=0;k<MAXVM;k++)if(k==add||mem_live(k)){int p=pool_find(storex.vmgroup[k]);if(p<0)sum+=r_pages(k);else in[p]+=r_pages(k);}
  for(int p=0;p<MAXPOOL;p++)if(storex.pool[p].name[0])sum+=MAX((u64)storex.pool[p].reserve*256,in[p]);
  return sum;}
static u64 pool_zu(const char*n,int ex){u64 m=0;for(int k=0;k<MAXVM;k++)if(k!=ex&&vm_state(k)!=VM_OFF&&!strcmp(storex.vmgroup[k],n))m+=store.vm[k].mem_mb;return m;}
void pool_sum(const char*n,u64*used,u64*zu){*zu=pool_zu(n,-1);*used=0;for(int k=0;k<MAXVM;k++)if(!strcmp(storex.vmgroup[k],n))*used+=vm_owned(k);*used=(*used+255)/256;}
static const char*pool_full(int i,const char*n){              // passt die eingeschaltete VM i noch in den Pool n?
  static char t[200];int p=pool_find(n);if(p<0||!storex.pool[p].limit)return 0;u64 z=pool_zu(n,i);if(z+store.vm[i].mem_mb<=storex.pool[p].limit)return 0;
  snprintf(t,sizeof t,"Der Pool %s ist auf %u MB begrenzt. Eingeschaltet sind dort %lu MB, diese VM braucht %u MB.",n,storex.pool[p].limit,z,store.vm[i].mem_mb);return t;}
const char*pool_set(const char*n,u32 res,u32 lim){
  static char t[160];res&=~1u;lim&=~1u;if(!n[0])return "Bitte eine Gruppe angeben.";
  if(res>MAXVM*MAXMEM||lim>MAXVM*MAXMEM)return "Dieser Wert ist zu groß.";
  if(lim&&res>lim)return "Die Reservierung darf die Obergrenze nicht übersteigen.";
  u64 z=pool_zu(n,-1);if(lim&&z>lim){snprintf(t,sizeof t,"Die eingeschalteten VMs dieser Gruppe haben zusammen schon %lu MB.",z);return t;}
  int p=pool_find(n);if(p<0){if(!res&&!lim)return 0;for(p=0;p<MAXPOOL&&storex.pool[p].name[0];p++);if(p==MAXPOOL)return "Es sind bereits 8 Pools angelegt.";}
  struct pool o=storex.pool[p];u64 before=open_claims(-1,0);memset(&storex.pool[p],0,sizeof o);if(res||lim){strlcpy(storex.pool[p].name,n,24);storex.pool[p].reserve=res;storex.pool[p].limit=lim;}
  const char*e=0;u64 all=mem_total()/PAGE,now=open_claims(-1,0);
  if(res>o.reserve&&(all_claims(-1)+48*512>all||(now>before&&now>mem_pages())))e="So viel Arbeitsspeicher kann der Host zurzeit nicht zusätzlich freihalten.";
  else if(!storex_save())e="Speichern fehlgeschlagen.";
  if(e)storex.pool[p]=o;else kprintf("Pool %s: Reservierung %u MB, Obergrenze %u MB\n",n,res,lim);return e;}
const char*pool_join(int i,const char*n){                     // Gruppe einer VM ändern
  char o[24];const char*e=0;memcpy(o,storex.vmgroup[i],24);if(!strcmp(o,n))return 0;
  if(vm_state(i)!=VM_OFF&&(e=pool_full(i,n)))return e;
  u64 before=open_claims(-1,0);memset(storex.vmgroup[i],0,24);strlcpy(storex.vmgroup[i],n,24);u64 now=open_claims(-1,0);
  if(now>before&&now>mem_pages())e="Der Host könnte die Reservierung des bisherigen Pools dann nicht mehr einhalten. Schalte die VM zuerst aus.";
  else if(!storex_save())e="Speichern fehlgeschlagen.";
  if(e)memcpy(storex.vmgroup[i],o,24);return e;}
// Darf die VM gerade n weitere Seiten belegen? Zusagen der anderen VMs bleiben stets gedeckt.
bool mem_may_grow(struct vm*v,u32 n){
  int i=v->idx;u32 lim=l_pages(i);
  if(v->owned+n<=r_pages(i))return true;                             // noch innerhalb der eigenen Zusage
  if(lim&&v->owned+n>lim)return false;                               // die Obergrenze ist erreicht
  return mem_pages()>=open_claims(i,n)+n+1;}                         // nur belegen, wenn danach alle Zusagen noch gedeckt sind
int vm_state(int i){return vms[i]?vms[i]->state:VM_OFF;}const char*vm_err(int i){return vms[i]?vms[i]->err:"";}
struct term*vm_term(int i){return vms[i]?&vms[i]->term:0;}u32 vm_load_pct(int i){return vm_state(i)==VM_RUN?vms[i]->pct:0;}
u64 vm_uptime(int i){return vm_state(i)==VM_RUN?(now_us()-vms[i]->t0)/1000000:0;}
#define FAIL(v,...) do{(v)->state=VM_ERROR;snprintf((v)->err,80,__VA_ARGS__);kprintf("VM %d: %s\n",(v)->idx+1,(v)->err);}while(0)

// ---- Zugriff auf Gastspeicher, stets mit Grenzprüfung
bool gcopy(struct vm*v,u64 gpa,void*b,u64 n,bool wr){
  if(gpa>=0xFFC00000&&gpa<1ul<<32&&v->uefi&&v->rom2){               // Programmcode der UEFI-Firmware, 4 MB unterhalb von 4 GB
    if(n>(1ul<<32)-gpa)return false;for(u8*p=b;n;n--,gpa++,p++){u8*h=(u8*)(gpa<0xFFE00000?v->rom2:v->rom)+gpa%FRAME;if(!wr)*p=*h;}return true;}
  if(gpa>=1ul<<32){gpa-=1ul<<32;if(gpa>v->hi||n>v->hi-gpa)return false;gpa+=v->mem;}else if(gpa>v->mem||n>v->mem-gpa)return false;u8*p=b;
  while(n){u32 j=gpa/FRAME;u64 o=gpa%FRAME,k=MIN(n,FRAME-o);if(wr&&k==FRAME&&shared(v,j))join(v,j);
    u64 f=whole(v,j);if(!f||(wr&&f==gzero)){k=MIN(k,PAGE-o%PAGE);f=wr?own(v,j,o/PAGE):page_at(v,j,o/PAGE);if(!f)return false;f+=o%PAGE;}else f+=o;
    if(wr){memcpy((void*)f,p,k);if(v->trk)trk_mark(v,gpa,k);}else memcpy(p,(void*)f,k);p+=k;gpa+=k;n-=k;}return true;}
// Ein virtueller Prozessor hat Arbeit: den Kern unterbrechen, der ihn gerade rechnen lässt, oder einen schlafenden wecken
void kick(struct vc*p){if(ncpu<2)return;int me=cpu_id();if(p->cpu){if(p->out&&p->cpu-1!=me)smp_wake(p->cpu-1);return;}
  if(p->v->state==VM_RUN)for(int i=1;i<ncpu;i++)if(cpus[i].idle){cpus[i].idle=0;smp_wake(i);return;}}
// Speicheraufteilung geändert: jeder Prozessor der VM verwirft alte Übersetzungen
void npt_flush(struct vm*v){for(int i=0;i<v->nv;i++){v->vc[i].flush=true;if(v->vc[i].out)kick(&v->vc[i]);}}
static void step_out(struct vc*p){p->out=true;unlock(&kl);}static void step_in(struct vc*p){p->out=false;lock(&kl);p->v->cur=p;}
// Alle anderen Kerne aus dieser VM holen. Danach warten sie auf die Sperre, sehen das neue gen und lassen die VM los.
static void halt_all(struct vm*v){v->gen++;int me=cpu_id()+1;for(int i=0;i<MAXVC;i++){struct vc*p=&v->vc[i];if(p->cpu&&p->cpu!=me&&p->out)smp_wake(p->cpu-1);}
  for(int i=0;i<MAXVC;i++){struct vc*p=&v->vc[i];if(p->cpu&&p->cpu!=me)while(p->out)cpu_relax();}}
bool vm_used(struct vm*v){for(int i=0;i<MAXVC;i++)if(v->vc[i].cpu)return true;return tpm_busy(v->idx);}
// Virtuelle Festplatte. Ohne Snapshot arbeiten die anderen Kerne währenddessen weiter. Bei mehreren Prozessoren in der VM nur, wenn die Warteschlange (busy) sie auseinanderhält.
static bool may_out(struct vm*v,int k){return ncpu>1&&v->cur->cpu==cpu_id()+1&&(v->nv==1||v->d[k].busy);}
bool disk_rw(struct vm*v,int k,u64 l,u32 n,void*b,bool wr){
  *(wr?&v->dwr:&v->drd)+=n*512ul;if(wr)bk_keep(v->idx+k*MAXVM,l,n);
  if(wr&&snap_newest(v->idx,~0u)>=0){bool ok=vdisk_write(v->idx+k*MAXVM,l,n,b);bk_dirty(v->idx+k*MAXVM,l,n);return ok;}
  bool o=may_out(v,k);struct vc*p=v->cur;struct blk*d=v->dev;u64 r=l;l+=v->d[k].lba;if(o)step_out(p);bool ok=blk_rw(d,l,n,b,wr);if(o)step_in(p);if(wr)bk_dirty(v->idx+k*MAXVM,r,n);return ok;}
bool disk_flush(struct vm*v,int k){bool o=may_out(v,k);struct vc*p=v->cur;struct blk*d=v->dev;if(o)step_out(p);bool ok=blk_flush(d);if(o)step_in(p);return ok;}
// ---- PIC
void line(struct vm*v,int irq,bool on){struct pic*p=&v->pic[irq>>3];u8 b=1<<(irq&7);
  if(p->elcr&b){if(on)p->irr|=b;else p->irr&=~b;}else if(on&&!(p->lines&b))p->irr|=b;if(on)p->lines|=b;else p->lines&=~b;if(v->fw)io_line(v,irq,on);if(on&&(!v->fw||la_extint(v)))kick(&v->vc[0]);}
void pline(struct vm*v,int d,bool on){if(on)v->plev|=1<<d;else v->plev&=~(1<<d);int q=pcfg(v,d)[0x3C]&15;for(int i=0;i<=P_BAL;i++)if((v->plev>>i&1)&&(pcfg(v,i)[0x3C]&15)==q)on=true;line(v,q,on);}
static int pp(struct pic*p){u8 r=p->irr&~p->imr;for(int i=0;i<8;i++){if(p->isr>>i&1)return -1;if(r>>i&1)return i;}return -1;}
static int pic_pend(struct vm*v){
  int s=pp(&v->pic[1]);struct pic m=v->pic[0];if(s>=0){m.irr|=4;}else m.irr&=~4;
  if(s>=0&&(m.isr&4)){m.isr&=~4;}                       // höherer Interrupt am Slave
  int i=pp(&m);return i==2?8+s:i;}
static u8 pic_ack(struct vm*v,int irq){struct pic*m=&v->pic[0],*s=&v->pic[1];
  if(irq>=8){u8 b=1<<(irq-8);if(!(s->elcr&b))s->irr&=~b;if(!s->aeoi)s->isr|=b;if(!m->aeoi)m->isr|=4;return s->base+irq-8;}
  u8 b=1<<irq;if(!(m->elcr&b))m->irr&=~b;if(!m->aeoi)m->isr|=b;return m->base+irq;}
static void pic_w(struct pic*p,int a,u8 x){
  if(!a){if(x&0x10){p->init=true;p->icw=1;p->icw4=x&1;p->imr=p->isr=p->irr=0;p->rdisr=false;}
    else if(x&8){if(x&2)p->rdisr=x&1;}
    else{int c=x>>5;if(c==1||c==5){for(int i=0;i<8;i++)if(p->isr>>i&1){p->isr&=~(1<<i);break;}}else if(c==3||c==7)p->isr&=~(1<<(x&7));}}
  else if(p->init){if(p->icw==1){p->base=x&0xF8;p->icw=2;}else if(p->icw==2){p->icw=3;if(!p->icw4)p->init=false;}else{p->aeoi=x>>1&1;p->init=false;}}
  else p->imr=x;}
// ---- PIT
#define PHZ 1193182ul
static u64 us2t(u64 us){return us/1000000*PHZ+us%1000000*PHZ/1000000;}
static u16 pit_cnt(struct pitc*c){u64 d=us2t(now_us()-c->start);u32 r=c->reload?c->reload:65536;
  if(c->mode==2||c->mode==3){u32 m=d%r;return c->mode==3?r-(m*2)%r:r-m;}return d>=r?(u64)(u16)(0-(u16)(d-r)):r-d;}
static void pit_start(struct pitc*c){c->start=now_us();c->armed=true;u32 r=c->reload?c->reload:65536;c->next=c->start+r*1000000ul/PHZ+1;}
static void pit_w(struct vm*v,int p,u8 x){
  if(p==3){int n=x>>6;if(n==3){for(int i=0;i<3;i++)if(x>>(i+1)&1&&!(x&0x20)){v->pit[i].latch=pit_cnt(&v->pit[i]);v->pit[i].latched=true;v->pit[i].rphase=false;}return;}
    struct pitc*c=&v->pit[n];int rw=x>>4&3;if(!rw){c->latch=pit_cnt(c);c->latched=true;c->rphase=false;return;}
    c->rw=rw;c->mode=x>>1&7;if(c->mode>5)c->mode&=3;c->wphase=c->rphase=false;c->armed=false;c->latched=false;return;}
  struct pitc*c=&v->pit[p];
  if(c->rw==1)c->reload=x;else if(c->rw==2)c->reload=x<<8;else if(!c->wphase){c->wlo=x;c->wphase=true;return;}else{c->reload=c->wlo|x<<8;c->wphase=false;}
  pit_start(c);}
static u8 pit_r(struct vm*v,int p){struct pitc*c=&v->pit[p];if(p==3)return 0xFF;u16 n=c->latched?c->latch:pit_cnt(c);
  if(c->rw==1){c->latched=false;return n;}if(c->rw==2){c->latched=false;return n>>8;}
  c->rphase=!c->rphase;if(c->rphase)return n;c->latched=false;return n>>8;}
// Wird die VM vom Host aufgehalten, sind danach mehrere Takte fällig. Ein Interrupt, der noch wartet, nimmt keinen zweiten auf. Deshalb bleibt c->next
// stehen, bis der Gast den vorigen Takt abgeholt hat, und die übrigen folgen nacheinander (höchstens PCATCH). Die ersten zehn kommen sofort, danach
// bekommt der Gast nach jedem Takt mindestens so viel Zeit für sich, wie er für dessen Bearbeitung gebraucht hat.
#define PCATCH 2000000ul
static struct{u64 fired,ready,dur;u32 tok;}pcat[MAXVM];       // dur: Dauer der Bearbeitung. Stand die VM währenddessen still, wächst der Wert nur auf das Doppelte
static int pit_busy(struct vm*v){                       // -1: niemand nimmt den Takt an, sonst Bit 0: wartet noch, Bit 1: wird gerade bearbeitet
  int r=-1;if((!v->fw||la_extint(v))&&!(v->pic[0].imr&1))r=(v->pic[0].irr&1)|(v->pic[0].isr&1)<<1;
  u64 e=v->ioa.rte[2];if(v->fw&&!(e>>16&1)&&(e>>8&7)<2){if(r<0)r=0;u32 k=(e&0xFF)>>5,b=1u<<(e&31);
    for(int i=0;i<v->nv;i++){struct lapic*a=&v->vc[i].la;if(a->irr[k]&b)r|=1;if(a->isr[k]&b)r|=2;}}
  return r;}
static void pit_tick(struct vm*v,u64 t){struct pitc*c=&v->pit[0];if(!c->armed||t<c->next)return;
  if(c->mode!=2&&c->mode!=3){line(v,0,true);line(v,0,false);c->armed=false;return;}
  u64 per=(c->reload?c->reload:65536)*1000000ul/PHZ;if(!per)per=1;typeof(&pcat[0])k=&pcat[v->idx];int z=pit_busy(v);
  if(z<0){line(v,0,true);line(v,0,false);c->next+=per;if(c->next<t)c->next=t+per;return;}
  if(c->next+PCATCH<t)c->next=t-PCATCH;if(!z&&k->ready<k->fired){k->ready=t;k->dur=MIN(t-k->fired,k->dur*2+50);}
  if(z&1)return;
  if(t-c->next>per){                                    // im Rückstand
    if(z)return;if(k->tok)k->tok--;else if(t<k->ready+k->dur)return;}
  else k->tok=10;
  k->fired=t;c->next+=per;line(v,0,true);line(v,0,false);}
// ---- UART 16550
static void uart_irq(struct vm*v){bool on=((v->ier&1)&&v->rh!=v->rt)||((v->ier&2)&&v->thre);line(v,4,on);}
static u8 uart_r(struct vm*v,int r){u8 x=0;switch(r){
  case 0:if(v->lcr&0x80)return v->dll;if(v->rh!=v->rt)x=v->rx[v->rt++%2048];uart_irq(v);return x;
  case 1:return v->lcr&0x80?v->dlm:v->ier;
  case 2:{u8 f=v->fcr&1?0xC0:0;if((v->ier&1)&&v->rh!=v->rt)return f|4;if((v->ier&2)&&v->thre){v->thre=false;uart_irq(v);return f|2;}return f|1;}
  case 3:return v->lcr;case 4:return v->mcr;case 5:return 0x60|(v->rh!=v->rt);
  case 6:return v->mcr&0x10?((v->mcr&1)<<5|(v->mcr&2)<<3|(v->mcr&4)<<4|(v->mcr&8)<<4):0xB0;default:return v->scr;}}
static void uart_w(struct vm*v,int r,u8 x){switch(r){
  case 0:if(v->lcr&0x80){v->dll=x;return;}if(v->mcr&0x10){if(v->rh-v->rt<2048)v->rx[v->rh++%2048]=x;}else term_putc(&v->term,x);v->thre=true;uart_irq(v);return;
  case 1:if(v->lcr&0x80){v->dlm=x;return;}if((x&2)&&!(v->ier&2))v->thre=true;v->ier=x&15;uart_irq(v);return;
  case 2:v->fcr=x;if(x&2)v->rt=v->rh;return;case 3:v->lcr=x;return;case 4:v->mcr=x&0x1F;return;case 7:v->scr=x;return;}}
void vm_input(int i,const char*s,int n){struct vm*v=vms[i];if(!vm_takes(v))return;while(n--)if(v->rh-v->rt<2048)v->rx[v->rh++%2048]=*s++;uart_irq(v);v->vc[0].idle=false;kick(&v->vc[0]);}
static void t_reply(void*c,const char*s){struct vm*v=c;while(*s)if(v->rh-v->rt<2048)v->rx[v->rh++%2048]=*s++;uart_irq(v);}
// ---- virtio-blk (PCI, Legacy-Schnittstelle)
#define QN 128
static void vq_do(struct vm*v,int k,u32 g){struct vdsk*z=&v->d[k];
  if(!z->qpfn||!(z->st&4))return;u64 q=(u64)z->qpfn<<12,av=q+QN*16,us=ALIGN_UP(av+4+2*QN+2,4096);u16 idx;
  if(!gcopy(v,av+2,&idx,2,false))return;
  u8*buf=z->buf;bool any=false;int guard=0;
  while(z->qlast!=idx&&guard++<QN){
    u16 h;if(!gcopy(v,av+4+2*(z->qlast%QN),&h,2,false))return;
    struct{u64 a;u32 l;u16 f,n;}PACKED d;struct{u32 t,r;u64 s;}PACKED rq;u32 done=0;u8 st=0;u16 i=h;
    if(i>=QN||!gcopy(v,q+i*16,&d,16,false)||d.l<16||!gcopy(v,d.a,&rq,16,false))return;
    u64 s=rq.s;u64 sta=0;
    for(int m=0;m<QN&&(d.f&1);m++){i=d.n;if(i>=QN||!gcopy(v,q+i*16,&d,16,false))return;
      if(!(d.f&1)){sta=d.a;break;}
      if(rq.t==8){char id[20]="kernvisor-disk";if(k)id[14]='2';gcopy(v,d.a,id,MIN(d.l,20u),true);done+=20;continue;}
      if(rq.t>1){st=2;continue;}
      bool w=rq.t==1;if((d.l&511)||s>z->sect||d.l/512>z->sect-s||w==!!(d.f&2)){st=1;continue;}
      for(u32 o=0;o<d.l&&!st;){u32 n=MIN(d.l-o,65536u);
        if(w&&!gcopy(v,d.a+o,buf,n,false))st=1;
        if(!st&&!disk_rw(v,k,s,n/512,buf,w))st=1;
        if(v->gen!=g)return;             // inzwischen ausgeschaltet
        if(!st&&!w&&!gcopy(v,d.a+o,buf,n,true))st=1;
        s+=n/512;o+=n;}
      if(!w)done+=d.l;}
    if(rq.t==4){if(!disk_flush(v,k))st=1;if(v->gen!=g)return;}
    if(sta)gcopy(v,sta,&st,1,true);
    struct{u32 i,l;}PACKED u={h,done+1};u16 ui;if(!gcopy(v,us+2,&ui,2,false))return;
    gcopy(v,us+4+8*(ui%QN),&u,8,true);ui++;mb();gcopy(v,us+2,&ui,2,true);z->qlast++;any=true;
    gcopy(v,av+2,&idx,2,false);}
  if(any){z->isr|=1;pline(v,P_DSK(k),true);}}
static void vq_run(struct vm*v,int k){struct vdsk*z=&v->d[k];                  // Während ein Prozessor liest oder schreibt, melden andere neue Aufträge nur an
  if(!z->buf)z->buf=palloc(16);if(z->busy){z->again=true;return;}u32 g=v->gen;z->busy=true;
  do{z->again=false;vq_do(v,k,g);}while(v->gen==g&&z->again);if(v->gen==g)z->busy=false;}
static u32 vb_r(struct vm*v,int k,int o,int sz){struct vdsk*z=&v->d[k];
  if(o>=0x14){u8 c[64]={0};*(u64*)c=z->sect;*(u32*)(c+12)=QN-2;u32 x=0;if(o-0x14+sz<=64)memcpy(&x,c+o-0x14,sz);return x;}
  switch(o){case 0:return 1<<9|1<<2;case 4:return z->feat;case 8:return z->qpfn;case 0xC:return QN;case 0x12:return z->st;
    case 0x13:{u8 x=z->isr;z->isr=0;pline(v,P_DSK(k),false);return x;}}return 0;}
static void vb_w(struct vm*v,int k,int o,u32 x){struct vdsk*z=&v->d[k];switch(o){case 4:z->feat=x;break;case 8:z->qpfn=x;z->qlast=0;break;case 0x10:vq_run(v,k);break;
  case 0x12:z->st=x;if(!x){z->qpfn=0;z->qlast=0;z->isr=0;pline(v,P_DSK(k),false);}break;}}
// ---- Portzugriffe
static int virtio(struct vm*v,u16 p,u32*b){          // virtio-Gerät an diesem Port: 0 und 1 Festplatten, 2 und 3 Netzwerkkarten, 4 Ballon, -1 keines
  static const u8 dv[]={P_VBLK,P_VBLK2,P_NET,P_NET2,P_BAL};if(v->fw==FW_COMPAT||v->fw==FW_AHCI||p<0x1000)return -1;
  for(int i=0;i<5;i++){u8*c=pcfg(v,dv[i]);*b=*(u16*)(c+0x10)&0xFF80;if((c[4]&1)&&p>=*b&&p<*b+128u&&(i==4?v->b.on:i<2?v->d[i].sect!=0:v->n[i-2].on))return i;}return -1;}
static u32 io_in(struct vm*v,u16 p,int sz){
  if(p>=0x3F8&&p<0x400)return uart_r(v,p&7);
  u32 b,q;int k=virtio(v,p,&b);if(k==4)return bal_r(v,p-b,sz);if(k>=0)return k<2?vb_r(v,k,p-b,sz):vnet_r(v,k-2,p-b,sz);
  if(pc_in(v,p,sz,&q))return q;
  switch(p){
  case 0x20:case 0xA0:{struct pic*c=&v->pic[p>>7];return c->rdisr?c->isr:c->irr;}case 0x21:case 0xA1:return v->pic[p>>7].imr;
  case 0x40:case 0x41:case 0x42:case 0x43:return pit_r(v,p&3);
  case 0x61:{struct pitc*c=&v->pit[2];bool o=c->armed&&us2t(now_us()-c->start)>=(c->reload?c->reload:65536u);return (v->p61&15)|(o?0x20:0)|((now_us()/15&1)<<4);}
  case 0x71:{u8 r=v->cmos&0x7F;if(r>0x0D&&r!=0x32)return 0;if(r==0x0D)return 0x80;if(r==0x0C)return 0;outb(0x70,r);return inb(0x71);}
  case 0x4D0:case 0x4D1:return v->pic[p&1].elcr;
  case 0x512:if(v->fw)return 0;if(v->downt)return 'Q';if(v->woke){v->woke=false;return 'R';}return 0;      // Bitte an das mitgelieferte Linux: herunterfahren oder die Uhr stellen
  case 0x92:return 2;}
  return ~0u;}
static void io_out(struct vm*v,u16 p,u32 x,int sz){
  if(p>=0x3F8&&p<0x400){uart_w(v,p&7,x);return;}
  u32 b;int k=virtio(v,p,&b);if(k==4){bal_w(v,p-b,x,sz);return;}if(k>=0){if(k<2)vb_w(v,k,p-b,x);else vnet_w(v,k-2,p-b,x);return;}
  if(pc_out(v,p,x,sz))return;
  switch(p){case 0x20:case 0xA0:pic_w(&v->pic[p>>7],0,x);break;case 0x21:case 0xA1:pic_w(&v->pic[p>>7],1,x);break;
  case 0x40:case 0x41:case 0x42:case 0x43:pit_w(v,p&3,x);break;
  case 0x61:if((x&1)&&!(v->p61&1)&&v->pit[2].armed)pit_start(&v->pit[2]);v->p61=x;break;
  case 0x70:v->cmos=x;break;case 0x4D0:case 0x4D1:v->pic[p&1].elcr=x;break;
  case 0xCF9:if(x&4)v->wantreset=true;break;case 0x64:if((x&0xFF)==0xFE)v->wantreset=true;break;
  case 0x510:if(!v->fw&&(x&0xFF)=='S')v->state=VM_OFF;break;}}
// ---- CPUID und MSR: nur freigegebene Funktionen werden gezeigt
static void do_cpuid(struct vm*v){u32 nv=v->nv,n=v->cur->n,sh=0;while(1u<<sh<nv)sh++;struct vcpu*c=&v->cur->c;u32 l=c->r[RAX],s=c->r[RCX],r[4]={0};
  const u32 D1=0x0F8BA97F&~0u&~(1u<<9|1u<<7|1u<<12|1u<<14|1u<<21|1u<<22|1u<<27|1u<<28|1u<<29|1u<<31);
  static u32 mx,mxe;if(!mx){cpuid(0,0,r);mx=MIN(r[0],0xDu);cpuid(0x80000000,0,r);mxe=MIN(r[0],0x80000008u);}
  memset(r,0,16);
  if(l==0x15&&s==0){u32 m=v->uefi?1000:25;r[0]=m*1000;r[1]=tsc_khz;r[2]=m*1000000;}
  else if(l==0x40000000){r[0]=0x40000001;memcpy(r+1,"KernVisorKV ",12);}
  else if(l<=mx||(l>=0x80000000&&l<=mxe)){cpuid(l,s,r);switch(l){
    case 0:r[0]=mx>=0xD?0x15:mx;break;
    case 1:r[1]=(r[1]&0xFF00)|nv<<16|n<<24;r[2]=(r[2]&0x42D82203)|1u<<31;r[2]&=~(1u<<12);r[3]&=D1;if(v->fw){r[2]|=1<<24;r[3]|=1<<9|1<<12;}if(nv>1)r[3]|=1<<28;break;
    case 4:if(r[0]&31)r[0]=(r[0]&0x3FFF)|(nv-1)<<26|((r[0]>>5&7)==3?(nv-1)<<14:0);break;
    case 0xB:memset(r,0,16);if(nv>1){r[2]=(s&255)|(s<2?(s+1)<<8:0);r[3]=n;if(s<2){r[0]=s?sh:0;r[1]=s?nv:1;}}break;      // Aufbau: ein Sockel mit nv Kernen
    case 7:if(s){memset(r,0,16);}else{r[0]=0;r[1]&=1|1<<3|1<<7|1<<8|1<<9|1<<18|1<<19|1<<20|1<<23|1<<29;r[2]=r[3]=0;}break;
    case 6:memset(r,0,16);if(v->fw)r[0]=4;break;                    // Zeitgeber des APIC läuft immer weiter
    case 5:case 0xA:case 0xD:case 9:case 0xC:memset(r,0,16);break;
    case 0x80000000:r[0]=mxe;break;
    case 0x80000001:r[1]=0;r[2]=(cpu_is_amd&&nv>1?2:0)|(r[2]&(1|1<<5|1<<6|1<<7|1<<8));r[3]&=1<<11|1<<20|1<<22|1<<26|1<<29|(cpu_is_amd?0x0183F17Fu&D1:0);if(v->fw&&cpu_is_amd)r[3]|=1<<9|1<<12;break;
    case 0x80000007:r[0]=r[1]=r[2]=0;r[3]&=1<<8;break;
    case 0x80000008:r[1]=r[3]=0;r[2]=cpu_is_amd&&nv>1?(nv-1)|sh<<12:0;break;}}
  c->r[RAX]=r[0];c->r[RBX]=r[1];c->r[RCX]=r[2];c->r[RDX]=r[3];}
static int mtrr(u32 m){return m>=0x200&&m<0x210?(int)m-0x200:m==0x250?16:m==0x258||m==0x259?(int)m-0x258+17:m>=0x268&&m<0x270?(int)m-0x268+19:m==0x2FF?27:-1;}
static void do_msr(struct vm*v,bool wr){struct vcpu*c=&v->cur->c;u32 m=c->r[RCX];u64 x=(u32)c->r[RAX]|c->r[RDX]<<32;
  if(wr){if(m==0xC0000080)hw->set_efer(c,x);if(m==0x277)hw->set_pat(c,x);if(v->fw){if(m==0x1B)v->cur->la.on=x>>11&1;else if(m==0x6E0)la_deadline(v,true,x);else{int k=mtrr(m);if(k>=0)v->mtrr[k]=x;}}return;}
  switch(m){case 0xC0000080:x=hw->get_efer(c);break;case 0x277:x=hw->get_pat(c);break;case 0x1B:x=0xFEE00000|(v->cur->n?0:0x100)|(v->cur->la.on?0x800:0);break;case 0x6E0:x=la_deadline(v,false,0);break;case 0xFE:x=0x508;break;case 0x1A0:x=1;break;
    case 0x10:x=rdtsc()+c->tsco;break;case 0xC0010015:x=1<<24;break;case 0xC0011029:x=2;break;default:x=0;if(v->fw&&mtrr(m)>=0)x=v->mtrr[mtrr(m)];}
  c->r[RAX]=(u32)x;c->r[RDX]=x>>32;}

// ---- Start eines Linux-Gastes nach dem 64-Bit-Bootprotokoll
void vm_release(struct vm*v){trk_end(v);tpm_stop(v->idx);flash_end(v,false);pc_release(v);for(u32 i=0;i<v->nfr;i++)fr_drop(v,i);v->nfr=0;v->owned=0;v->mem=v->hi=0;}
static const char*setup(struct vm*v){
  struct vmcfg*cf=&store.vm[v->idx];
  memset(v->pic,0,sizeof v->pic);memset(v->pit,0,sizeof v->pit);v->pic[0].imr=v->pic[1].imr=0xFF;v->pic[1].elcr=0x0C;
  v->ier=v->lcr=v->mcr=v->fcr=0;v->thre=false;v->rh=v->rt=0;v->plev=0;
  for(int k=0;k<2;k++){struct vmcfg*c=k?&store.dsk[v->idx]:cf;struct vdsk*z=&v->d[k];u8*b=z->buf;memset(z,0,sizeof*z);z->buf=b;if(k&&!c->used)continue;z->lba=store_lba+c->disk_start;z->sect=c->disk_sect;}
  v->woke=false;v->ip4=0;v->host[0]=0;v->n[0].on=true;v->n[1].on=store.nic2[v->idx].on;vnet_reset(v,0);vnet_reset(v,1);v->wantreset=false;v->err[0]=0;v->busy=v->winbusy=0;v->pct=0;
  v->dev=cf->disk_sect?store_blk:0;
  if(!v->fresh)for(u32 i=0;i<(v->fw?MIN(v->nfr,1u):v->nfr);i++){reshare(v,i);if(v->trk)trk_mark(v,i*FRAME,FRAME);}   // Beim ersten Start sind die Seiten schon leer. Beim Neustart behält der Speicher wie bei echten Rechnern seinen Inhalt, nur der Anfang wird geleert (und dabei wieder freigegeben).
  bool first=v->fresh;v->fresh=false;
  for(int i=0;i<MAXVC;i++){struct vc*p=&v->vc[i];p->idle=p->halt=p->flush=false;p->wait=i>0;p->boot=0;}npt_flush(v);       // die anderen Prozessoren startet das Gastsystem selbst
  if(v->vbar)for(int i=0;i<8;i++)npt_map(v,v->vbar+i*FRAME,0);
  la_reset(v);pc_reset(v);
  if(v->fw){u32 m=mod_find(v->uefi?"guest-uefi":"guest-bios");if(m==~0u)return "Auf dem Startmedium fehlt die Gast-Firmware.";
    const char*e=pc_setup(v,(u8*)boot.mod[m].start,boot.mod[m].end-boot.mod[m].start);if(e)return e;
    tpm_reset(v,first);v->vc[0].boot=2;v->t0=now_us();v->state=VM_RUN;return 0;}
  if(!vm_guest_present())return "Auf dem Startmedium fehlt das mitgelieferte Gastsystem.";
  u8*k=(u8*)boot.mod[modk].start;u64 kl=boot.mod[modk].end-boot.mod[modk].start,il=boot.mod[modi].end-boot.mod[modi].start;
  if(kl<0x1000||memcmp(k+0x202,"HdrS",4)||*(u16*)(k+0x206)<0x20C||!(k[0x236]&1))return "Das Gastsystem ist kein gültiger Linux-Kernel.";
  if(v->mem<64ul<<20)return "Der VM fehlt Arbeitsspeicher (mindestens 64 MB).";
  int ss=k[0x1F1]?k[0x1F1]:4;u64 off=(ss+1)*512;
  static u8 zp[4096];memset(zp,0,4096);memcpy(zp+0x1F1,k+0x1F1,MIN(0x202+k[0x201]-0x1F1,0x290-0x1F1));
  u64 ia=(MIN(v->mem,0x38000000ul)-il)&~0xFFFul;
  zp[0x210]=0xFF;zp[0x211]|=0x80;*(u16*)(zp+0x224)=0xFE00;*(u32*)(zp+0x228)=0x20000;*(u32*)(zp+0x218)=ia;*(u32*)(zp+0x21C)=il;
  struct{u64 a,l;u32 t;}PACKED e[4]={{0,0x9FC00,1},{0xF0000,0x10000,2},{0x100000,v->mem-0x100000,1},{1ul<<32,v->hi,1}};zp[0x1E8]=v->hi?4:3;memcpy(zp+0x2D0,e,80);
  char cl[512];snprintf(cl,sizeof cl,"console=ttyS0,115200 tsc=reliable tsc_early_khz=%lu reboot=p,force panic=5 page_reporting.page_reporting_order=5 kv.name=%s kv.layout=%s",tsc_khz,cf->name,kbd_layout?"us":"de");
  u64 gdt[4]={0,0,0x00AF9B000000FFFF,0x00CF93000000FFFF};
  static u64 pt[6*512];memset(pt,0,sizeof pt);pt[0]=GUEST_PT+PAGE+3;for(int g=0;g<4;g++)pt[512+g]=GUEST_PT+(2+g)*PAGE+3;for(u64 j=0;j<2048;j++)pt[1024+j]=j*FRAME|0x83;
  gcopy(v,GUEST_PT,pt,sizeof pt,true);gcopy(v,0x1000,gdt,32,true);gcopy(v,0x20000,cl,strlen(cl)+1,true);gcopy(v,0x10000,zp,4096,true);
  if(!gcopy(v,0x100000,k+off,kl-off,true)||!gcopy(v,ia,(void*)boot.mod[modi].start,il,true))return "Das Gastsystem passt nicht in den Arbeitsspeicher.";
  v->cfg[P_VBLK][4]=v->cfg[P_VBLK2][4]=v->cfg[P_NET][4]=v->cfg[P_NET2][4]=v->b.cfg[4]=1;v->entry=0x100200;v->esi=0x10000;v->vc[0].boot=1;
  v->t0=now_us();v->state=VM_RUN;return 0;}
static u32 runs[MAXVM];u32 vm_runs(int i){static u32 r;while(!r)rnd_bytes(&r,4);return r+runs[i];}      // ändert sich mit jedem Start der VM und des Hosts
struct vm*vm_get(int i){struct vm*v=vms[i];if(!v){v=palloc((sizeof*v+PAGE-1)/PAGE);v->idx=i;for(int k=0;k<MAXVC;k++){v->vc[k].v=v;v->vc[k].n=k;v->vc[k].c.id=i*MAXVC+k;}v->cur=v->vc;v->nv=1;v->fr=palloc(MAXMEM/2*8/PAGE+1);fcn[i]=palloc(MAXMEM/2*2/PAGE+1);vms[i]=v;}return v;}
void vm_ran(int i){runs[i]++;}
void vm_wait_out(struct vm*v){int me=cpu_id()+1;for(int i=0;i<MAXVC;i++){struct vc*p=&v->vc[i];if(p->cpu&&p->cpu!=me)while(p->out)cpu_relax();}}      // alle Kerne haben den Gast verlassen und warten auf die Sperre
const char*vm_start(int i){
  struct vmcfg*cf=&store.vm[i];if(!hw)return hw_why;
  struct vm*v=vm_get(i);
  if(v->state==VM_RUN||v->state>=VM_SAVE)return 0;if(vm_used(v))return "Die VM schaltet sich gerade noch aus. Bitte gleich noch einmal versuchen.";if(host_ending())return "Der Host wird gerade beendet.";
  if(storex.maint)return "Der Host ist im Wartungsmodus. Beende ihn zuerst, um VMs zu starten.";
  if(vm_prep(i)>=0){vm_prep_start(i);return "Die Festplatte wird noch vorbereitet. Danach startet die VM von selbst.";}
  if(vm_cloning(i))return "Diese VM wird gerade geklont.";
  if(bk_nostart(i))return bk_nostart(i);
  if(NVC(cf->fw)>ncpu)return "Der Host hat weniger Prozessorkerne als diese VM. Bitte die Zahl der Prozessoren verringern.";
  runs[i]++;if(store.sus[i].ok)return sus_begin(v);
  const char*er=vm_prepare(v);if(er)return er;er=setup(v);if(er){vm_release(v);return er;}
  kprintf("VM %d (%s) gestartet: %u MB RAM\n",i+1,cf->name,cf->mem_mb);return 0;}
const char*vm_prepare(struct vm*v){struct vmcfg*cf=&store.vm[v->idx];vm_release(v);u32 n=cf->mem_mb/2;
  if(!mem_zero()||mem_frames()<48)return "Es ist nicht genug Arbeitsspeicher frei.";       // Überbelegung: nur eine kleine Reserve verlangen, der Rest kommt bei Bedarf
  const char*pe=pool_full(v->idx,storex.vmgroup[v->idx]);if(pe)return pe;
  u64 rsv=all_claims(v->idx);                         // alle Zusagen müssen zugleich erfüllbar bleiben
  if(rsv+48*512>mem_total()/PAGE)return "Die garantierten Speichermengen der VMs und Pools übersteigen den Arbeitsspeicher des Hosts.";
  for(;v->nfr<n;v->nfr++)v->fr[v->nfr]=gzero;      // alle Gastseiten zeigen zunächst auf die gemeinsame Null-Seite
  v->mem=MIN(n,1536u)*FRAME;v->hi=n*FRAME-v->mem;v->fw=FWK(cf->fw);v->uefi=v->fw&&FWE(cf->fw);v->nv=v->fw?NVC(cf->fw):1;v->vbar=0;v->fresh=true;
  // Zweite Adressumsetzung: ausschließlich eigener Speicher ist sichtbar
  if(!v->npt)v->npt=palloc(66);u64*t=v->npt;memset(t,0,66*PAGE);v->pause=false;for(int k=0;k<MAXVC;k++){v->vc[k].c.npt_pa=(u64)t;v->vc[k].c.tsco=0;}
  t[0]=(u64)(t+512)|7;for(int g=0;g<64;g++)t[512+g]=(u64)(t+1024+g*512)|7;
  for(u32 j=0;j<n;j++)fr_map(v,j);                 // geteilte Null-Seiten nur lesbar
  v->term.ctx=v;v->term.reply=t_reply;term_reset(&v->term);return 0;}
void vm_stop(int i){struct vm*v=vms[i];if(!v)return;sus_cancel(i);v->state=VM_OFF;
  halt_all(v);      // erst wenn alle anderen Kerne den Gast verlassen haben, darf der Speicher weg
  flash_end(v,true);vm_release(v);if(v->dev)blk_flush(v->dev);kprintf("VM %d ausgeschaltet\n",i+1);}

// ---- Übersetzung linearer Gastadressen und Zeichenketten-E/A
bool xlate(struct vm*v,u64 a,bool wr,u64*g){
  u64 c0=hw->reg(&v->cur->c,GR_CR0),c4=hw->reg(&v->cur->c,GR_CR4),t=hw->reg(&v->cur->c,GR_CR3),e=0;bool lma=hw->get_efer(&v->cur->c)>>10&1;
  if(!(c0>>31&1)){*g=(u32)a;return true;}
  if(!(c4>>5&1)){u32 x=0;if(!gcopy(v,(t&0xFFFFF000)+(a>>22&1023)*4,&x,4,false)||!(x&1))return false;
    if((x&0x80)&&(c4>>4&1)){*g=(x&0xFFC00000)|(a&0x3FFFFF);return true;}
    if(!gcopy(v,(x&0xFFFFF000)+(a>>12&1023)*4,&x,4,false)||!(x&1)||(wr&&!(x&2)))return false;*g=(x&0xFFFFF000)|(a&4095);return true;}
  int s=39;if(!lma){if(!gcopy(v,(t&0xFFFFFFE0)+(a>>30&3)*8,&e,8,false)||!(e&1))return false;t=e;s=21;}
  for(;;s-=9){if(!gcopy(v,(t&0xFFFFFFFFFF000ul)+(a>>s&511)*8,&e,8,false)||!(e&1)||(wr&&!(e&2)))return false;
    if(s==12||(s<=30&&(e&0x80))){u64 m=(1ul<<s)-1;*g=(e&0xFFFFFFFFFF000ul&~m)|(a&m);return true;}t=e;}}
static void strio(struct vm*v,struct vmexit*x){
  struct vcpu*c=&v->cur->c;
  if(hw==&svm_ops){int sg=x->gla;u64 cs=x->asz==8?0:hw->reg(c,GR_SEG+1),ip=hw->rip(c);
    if(x->dec)for(int i=0;i<14;i++){u64 g;u8 b;if(!xlate(v,cs+ip+i,false,&g)||!gcopy(v,g,&b,1,false))break;
      if(!x->in&&(b==0x26||b==0x2E||b==0x36||b==0x3E))sg=b>>3&3;else if(!x->in&&(b==0x64||b==0x65))sg=b-0x60;
      else if(b==0x67&&!(x->qual>>7&7))x->asz=x->asz==4?2:4;else if(b!=0x26&&b!=0x2E&&b!=0x36&&b!=0x3E&&b!=0x64&&b!=0x65&&b!=0x66&&b!=0xF2&&b!=0xF3&&b!=0x67&&(b&0xF0)!=0x40)break;}
    bool l=(hw->get_efer(c)>>10&1)&&x->asz==8;u64 q=c->r[x->in?RDI:RSI];if(x->asz!=8)q&=(1ul<<x->asz*8)-1;
    x->gla=q+(l&&sg<4?0:hw->reg(c,GR_SEG+sg));if(!l)x->gla=(u32)x->gla;}
  u64 m=x->asz==8?~0ul:(1ul<<x->asz*8)-1;u64 n=x->rep?c->r[RCX]&m:1;bool df=hw->reg(c,GR_RFLAGS)>>10&1;u64 a=x->gla;u32 cnt=0;int ri=x->in?RDI:RSI;
  
  if(x->in&&x->port==0x170&&v->fw&&!df&&x->size>1){u64 g;               // CD-Daten blockweise statt wortweise
    while(cnt<n&&cnt<65536/2&&(x->asz!=2||!cnt)){if(!xlate(v,a,true,&g))break;u32 k=MIN((n-cnt)*x->size,4096-(a&4095));if(x->asz==2)k=MIN((u64)k,0x10000-(c->r[ri]&0xFFFF));k-=k%x->size;
      if(!k)break;k=pc_cdread(v,g,k);if(!k)break;cnt+=k/x->size;a+=k;}
    if(cnt)goto out;}
  if(x->port==0x1F0&&v->fw==FW_COMPAT&&!df&&x->size>1&&x->asz!=2){u64 g;      // ebenso die Festplatte
    while(cnt<n&&cnt<65536/2){if(!xlate(v,a,x->in,&g))break;u32 k=MIN((n-cnt)*x->size,4096-(a&4095));k-=k%x->size;if(!k)break;k=pc_hdrw(v,g,k,!x->in);if(!k)break;cnt+=k/x->size;a+=k;}
    if(cnt)goto out;}
  while(cnt<n&&cnt<4096){u8 b[4];u64 g[4];
    for(int i=0;i<x->size;i++){if((i==0||!((a+i)&4095))){if(!xlate(v,a+i,x->in,&g[i])){if(cnt)goto out;hw->pf(c,a+i,x->in?2:0);return;}}else g[i]=g[i-1]+1;}
    if(x->in){u32 r=io_in(v,x->port,x->size);memcpy(b,&r,4);for(int i=0;i<x->size;i++)gcopy(v,g[i],b+i,1,true);}
    else{u32 r=0;for(int i=0;i<x->size;i++){b[i]=0xFF;gcopy(v,g[i],b+i,1,false);}memcpy(&r,b,x->size);io_out(v,x->port,r,x->size);}
    cnt++;a+=df?-(u64)x->size:x->size;if(x->asz==4)a=(u32)a;if(x->asz==2&&!((c->r[ri]+cnt*x->size)&0xFFFF))break;}
out:{u64 d=(u64)cnt*x->size,q=df?c->r[ri]-d:c->r[ri]+d;c->r[ri]=x->asz==4?(u32)q:(c->r[ri]&~m)|(q&m);
  if(x->rep){u64 k=c->r[RCX]-cnt;c->r[RCX]=x->asz==4?(u32)k:(c->r[RCX]&~m)|(k&m);}}
  if(cnt>=n)hw->skip(c,x);}
static void handle(struct vm*v,struct vmexit*x){struct vcpu*c=&v->cur->c;switch(x->kind){
  case X_INTR:if(ncpu<2)net_poll();break;case X_IRQWIN:case X_NONE:break;
  case X_CPUID:do_cpuid(v);hw->skip(c,x);break;
  case X_MSR_R:do_msr(v,false);hw->skip(c,x);break;case X_MSR_W:do_msr(v,true);hw->skip(c,x);break;
  case X_HLT:hw->skip(c,x);if(hw->if_set(c)){v->cur->idle=true;break;}
    v->cur->halt=true;{bool all=true;for(int i=0;i<v->nv;i++)all&=v->vc[i].halt||v->vc[i].wait;if(all){v->state=VM_HALTED;snprintf(v->err,80,"Das Gastsystem hat sich angehalten.");}}break;
  case X_IO:if(x->str){strio(v,x);break;}
    if(x->in){u32 r=io_in(v,x->port,x->size);if(x->size==4)c->r[RAX]=r;else{u64 m=x->size==1?0xFF:0xFFFF;c->r[RAX]=(c->r[RAX]&~m)|(r&m);}}
    else io_out(v,x->port,x->size==4?(u32)c->r[RAX]:x->size==2?(u16)c->r[RAX]:(u8)c->r[RAX],x->size);
    hw->skip(c,x);break;
  case X_CR8:if(!cr8_write(v))FAIL(v,"Unbekannter Zugriff auf CR8 (RIP %lx)",hw->rip(c));break;
  case X_XSETBV:case X_UD:hw->ud(c,x->val==13?13:6);break;
  case X_SHUTDOWN:v->wantreset=true;kprintf("VM %d: Neustart nach dreifachem Fehler (RIP %lx)\n",v->idx+1,hw->rip(c));break;
  case X_NPF:if(v->trk&&trk_fault(v,x->gpa))break;
    {u64 g=x->gpa;if(g<v->mem||(g>=(1ul<<32)&&g<(1ul<<32)+v->hi)){   // Schreibzugriff auf eine noch geteilte Gastseite: eigene Kopie anlegen
      u32 j=g<(1ul<<32)?g/FRAME:(g-(1ul<<32)+v->mem)/FRAME;
      if(!own(v,j,g%FRAME/PAGE)){FAIL(v,"Kein freier Arbeitsspeicher für eine neue Gastseite (RIP %lx)",hw->rip(c));break;}
      v->cur->flush=true;break;}}
    if(v->fw&&x->gpa>=v->mem&&mmio_page(v,x->gpa)){if(!mmio(v,x->gpa))FAIL(v,"Unbekannter Befehl beim Gerätezugriff auf %lx (RIP %lx)",x->gpa,hw->rip(c));break;}
    if(v->fw&&x->gpa>=v->mem&&x->gpa<1ul<<32){          // leerer Adressbereich liest sich wie auf echter Hardware als FF
      if(!v->junk&&(v->junk=frame_alloc()))memset((void*)v->junk,0xFF,FRAME);if(v->junk){npt_map(v,x->gpa&~(FRAME-1),v->junk);npt_flush(v);break;}}
    FAIL(v,"Zugriff außerhalb des Speichers: %lx (RIP %lx)",x->gpa,hw->rip(c));break;
  default:FAIL(v,"Unerwarteter Ausstieg %lx/%lx (RIP %lx)",x->raw,x->qual,hw->rip(c));}}
// Nächster Interrupt: 0..255 vom APIC, 256+Nummer vom PIC, sonst -1. win: Klasse, die der Gast gerade noch sperrt
static int next_irq(struct vm*v,int*win){*win=0;if(!v->fw)return pic_pend(v)<0?-1:256+pic_pend(v);
  int q=!v->cur->n&&la_extint(v)?pic_pend(v):-1;return q>=0?256+q:la_pend(v,win);}
static bool slice(struct vc*p){int win;struct vm*v=p->v;v->cur=p;u32 g=v->gen;
  struct vcpu*c=&p->c;u64 t=now_us(),end=t+4000;pit_tick(v,t);pm_tick(v,t);
  if(v->fw){la_tick(v,t);rtc_tick(v,t);k_tick(v,t);}if(p->idle&&next_irq(v,&win)<0)return false;
  if(p->boot){int b=p->boot;p->boot=0;hw->create(c,b==2?0xFFF0:b==3?0:v->entry,b==2?0xF000u:b==3?(u32)p->sipi<<8:v->esi,b>1);
    memset(c->fx,0,512);*(u16*)c->fx=0x37F;*(u32*)(c->fx+24)=0x1F80;memset(c->dr,0,32);}
  struct cpu*me=&cpus[cpu_id()];if(me->last!=c){me->last=c;static int ib=-1;if(ib<0){u32 r[4];ib=0;cpuid(0,0,r);if(cpu_is_amd){cpuid(0x80000008,0,r);ib=r[1]>>12&1;}else if(r[0]>=7){cpuid(7,0,r);ib=r[3]>>26&1;}}if(ib)wrmsr(0x49,1);}
  asm volatile("fxrstor64 %0"::"m"(c->fx));WRITE_DR(0,c->dr[0]);WRITE_DR(1,c->dr[1]);WRITE_DR(2,c->dr[2]);WRITE_DR(3,c->dr[3]);hw->load(c);
  while(v->state==VM_RUN&&!v->pause&&!v->wantreset&&!p->wait&&!p->halt&&!p->boot){
    u64 n=now_us();if(n>=end)break;pit_tick(v,n);if(v->fw){la_tick(v,n);k_tick(v,n);if(v->cram[11]&0x70)rtc_tick(v,n);}int q=next_irq(v,&win);
    if(q>=0){p->idle=false;if(hw->can_inject(c)){if(q<256)la_ack(v,q);hw->inject(c,q<256?q:pic_ack(v,q-256));}else hw->window(c);}
    else if(p->idle)break;else if(win)hw->tprwin(c,win);
    struct vmexit x={0};if(p->flush){p->flush=false;hw->flush(c);}
    if(ncpu>1){step_out(p);hw->run(c,&x);step_in(p);if(v->gen!=g||v->state!=VM_RUN||p->wait||p->boot)break;}else hw->run(c,&x);
    if(v->fw){u8 p=hw->get_tpr(c);if(p!=v->cur->la.tpr>>4)v->cur->la.tpr=p<<4;}handle(v,&x);if(v->gen!=g)break;}
  hw->unload(c);c->dr[0]=READ_DR(0);c->dr[1]=READ_DR(1);c->dr[2]=READ_DR(2);c->dr[3]=READ_DR(3);WRITE_DR(7,0x400);asm volatile("fxsave64 %0":"=m"(c->fx));
  {u64 d=now_us()-t;static const u8 w[]={4,8,2};v->winbusy+=d;v->cbusy+=d;v->capus+=d;p->vrt+=d*w[store.res[v->idx].prio%3];}
  if(v->gen!=g)return true;                       // die VM hat inzwischen neu begonnen oder ist aus
  if(v->wantreset){halt_all(v);v->wantreset=false;const char*e=setup(v);if(e)FAIL(v,"%s",e);else kprintf("VM %d neu gestartet\n",v->idx+1);}
  if(v->state==VM_OFF&&v->nfr)vm_stop(v->idx);
  return true;}
const char*vm_shutdown(int i){
  struct vm*v=vms[i];if(!v||v->state!=VM_RUN)return "Die VM läuft gerade nicht.";if(v->pause)return "Diese VM wird gerade angehalten.";
  if(v->fw&&!pm_button(v))return "Das Gastsystem ist dafür noch nicht bereit oder kennt kein ACPI. Du kannst es sofort ausschalten.";
  v->downt=now_us()+90000000;kprintf("VM %d wird heruntergefahren\n",i+1);return 0;}
bool vm_going_down(int i){return vm_state(i)==VM_RUN&&vms[i]->downt;}
int vm_running(void){int n=0;for(int i=0;i<MAXVM;i++)n+=vm_state(i)==VM_RUN||vm_state(i)==VM_SAVE;return n;}
// ---- Host beenden: erst alle VMs bitten, nach 90 Sekunden hart ausschalten
static int heop;static u64 het,hemin;static bool heask,hold;
void host_end(int op,bool h){if(heop)return;heop=op;hold=h;hemin=now_us()+700000;het=now_us()+90000000;heask=true;kprintf("Host wird beendet\n");}
int host_ending(void){return heop;}void host_end_now(void){het=0;}
static void end_tick(void){
  if(!heop)return;u64 t=now_us();
  if(heask){heask=false;snap_stop();for(int i=0;i<MAXVM;i++)if(vm_state(i)==VM_LOAD)vm_stop(i);else if(vm_state(i)==VM_RUN&&!vms[i]->pause&&!vms[i]->downt&&!(hold&&!vm_suspend(i,true))&&vm_shutdown(i))vm_stop(i);}
  if(t<hemin||(vm_running()&&(t<het||(het&&sus_saving()))))return;
  for(int i=0;i<MAXVM;i++)if(vm_state(i)==VM_RUN||vm_state(i)==VM_SAVE)vm_stop(i);if(store_blk)blk_flush(store_blk);mir_close();
  if(heop==HE_REBOOT)host_reboot();host_poweroff();heop=HE_NONE;}
// Obergrenze: In jedem Abschnitt von 50 ms darf eine VM höchstens ihren Anteil rechnen, zu viel Verbrauchtes zählt im nächsten mit.
static bool capped(struct vm*v,u64 t){u32 cap=store.res[v->idx].cap;if(!cap||cap>=100){v->capus=0;return false;}u64 b=500ul*cap*v->nv,k=(t-v->capt)/50000;
  if(k){v->capt+=k*50000;v->capus=v->capus>k*b?v->capus-k*b:0;}return v->capus>=b;}
// Eine Runde über alle VMs, die gerade kein anderer Kern bearbeitet. Zuerst kommt, wer gemessen an seiner Priorität am wenigsten gerechnet hat.
#define LAG 80000                                 // so viel Vorsprung (20 ms bei normaler Priorität) behält, wer lange geschlafen hat
static bool vm_round(void){
  static u32 round;static u64 vmin;int me=cpu_id(),run=0;u64 t=now_us();
#define EACH(p) for(int i=0;i<MAXVM;i++)if(vm_state(i)==VM_RUN&&!vms[i]->pause&&!vms[i]->wantreset&&!capped(vms[i],t))for(struct vc*p=vms[i]->vc;p<vms[i]->vc+vms[i]->nv;p++)if(!p->wait&&!p->halt)
  EACH(p)run+=!p->idle||p->cpu;
  if(!me&&ncpu>1&&run<ncpu)return false;          // Kern 1 bedient Netzwerk und Oberfläche und hilft nur aus, wenn die anderen nicht reichen
  u32 r=++round;for(;;){struct vc*b=0;EACH(p)if(p->seen!=r&&!p->cpu&&(!b||p->vrt<b->vrt))b=p;
    if(!b)return false;b->seen=r;b->cpu=me+1;if(b->vrt+LAG<vmin)b->vrt=vmin-LAG;u64 s=b->vrt;bool did=slice(b);b->cpu=0;if(!did)continue;
    vmin=MAX(vmin,s);return true;}}
void vm_cpu_loop(void){for(;;){if(tpm_tick()|vm_round()){unlock(&kl);irq_window();lock(&kl);}else cpu_nap();}}
// ---- Auto-Start der VMs in der eingestellten Reihenfolge, mit Verzögerung dazwischen
static u8 au_list[MAXVM];static int au_n,au_c;static u64 au_at;static bool au_on;
static int au_ord(int i){u8 o=storex.bootorder[i];return o?o:256;}   // 0 = ohne feste Reihenfolge: ganz nach hinten
void autostart_begin(void){
  au_n=0;for(int i=0;i<MAXVM;i++)if(store.vm[i].used&&(store.vm[i].autostart||store.sus[i].ok==2))au_list[au_n++]=i;
  for(int a=1;a<au_n;a++){u8 x=au_list[a];int k=au_ord(x);int b=a-1;while(b>=0&&au_ord(au_list[b])>k){au_list[b+1]=au_list[b];b--;}au_list[b+1]=x;}   // stabil nach (Reihenfolge, Index)
  au_c=0;au_at=0;au_on=au_n>0;}
static void autostart_tick(void){
  if(!au_on||storex.maint)return;u64 t=now_us();if(au_at&&t<au_at)return;        // im Wartungsmodus startet nichts; nach dessen Ende wird fortgesetzt
  if(au_c>=au_n){au_on=false;return;}
  int i=au_list[au_c++];const char*e=vm_start(i);
  au_at=(!e&&storex.bootdelay[i])?t+(u64)storex.bootdelay[i]*1000000:0;   // bei Erfolg und gesetzter Verzögerung warten, sonst gleich weiter
  if(e&&vm_prep(i)<0)kprintf("VM %d: %s\n",i+1,e);
  if(au_c>=au_n)au_on=false;}
void vm_tick(void){
  autostart_tick();
  static u64 win;bool ran=net_tick();end_tick();ran|=sus_tick();ran|=store_tick();ran|=mir_tick();
  ran|=tpm_tick();ran|=vm_round();
  u64 t=now_us();if(t-win>=1000000){for(int i=0;i<MAXVM;i++)if(vms[i]){vms[i]->pct=vms[i]->winbusy*100/(t-win)/vms[i]->nv;vms[i]->winbusy=0;}win=t;stats_tick(t);alarm_tick(t);bal_tick();}
  for(int i=0;i<MAXVM;i++)if(vms[i]&&vms[i]->state==VM_RUN)flash_tick(vms[i],t);
  reclaim_tick(t);
  if(ncpu>1){unlock(&kl);irq_window();lock(&kl);}else irq_window();
  if(!ran)cpu_nap();}
u64 vm_traffic(int i,bool tx){return vms[i]?tx?vms[i]->ntx:vms[i]->nrx:0;}
u32 vm_ip4(int i){return vms[i]?vms[i]->ip4:0;}
const char*vm_host(int i){return vms[i]?vms[i]->host:"";}
void vm_load(int i,struct load*l){memset(l,0,sizeof*l);
  for(int k=i<MAXVM?i:0;k<(i<MAXVM?i+1:MAXVM);k++){struct vm*v=vms[k];if(!v)continue;l->busy+=v->cbusy;l->rd+=v->drd;l->wr+=v->dwr;l->rx+=v->nrx;l->tx+=v->ntx;if(i<MAXVM){l->cpus=v->nv;if(v->state==VM_RUN)l->mem=store.vm[i].mem_mb;}}
  if(i==MAXVM){l->cpus=ncpu;l->mem=(mem_total()-mem_free())>>20;}}
