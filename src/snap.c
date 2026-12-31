// Snapshots. Hat eine VM zwei Festplatten, besteht jeder Snapshot aus zwei Einträgen mit derselben laufenden Nummer (seq). Ein Snapshot hält den Stand einer VM-Festplatte fest: Vor der ersten Änderung eines Blocks wandert
// dessen alter Inhalt in den Bereich des neuesten Snapshots. Eine Belegungsliste am Anfang des Bereichs sagt, welche Blöcke dort liegen.
#include "kv.h"
#define CH 512u                                   // Blockgröße in Sektoren (256 KB)
#define T0 64                                     // zwei Kopien der Tabelle ab Sektor 64 und 128 des Datenspeichers
struct snap snaps[MAXSNAP];static u32 pos[MAXDSK];   // pos: Fortschritt der Hintergrundarbeit
static struct tab{char magic[8];u32 crc,serial;struct snap s[MAXSNAP];}PACKED tab;static u32 serial;
static u8 tb[2][(sizeof(struct tab)+511)&~511ul] __attribute__((aligned(4096)));
static u8 cb[CH*512] __attribute__((aligned(4096)));
static struct{int s;u32 sec;u8 b[512];}bc[MAXDSK];  // zuletzt benutzter Teil der Belegungsliste je Festplatte
_Static_assert(sizeof(struct snap)==64&&T0+sizeof tb[0]/512<=128&&128+sizeof tb[0]/512<=STORE_DATA,"snap");
static u64 mapsect(u64 n){return ALIGN_UP((n+CH-1)/CH/4096+1,2048);}
u64 snap_size(u64 disk){return mapsect(disk)+ALIGN_UP(disk,2048);}
static bool dsk(u64 lba,u32 n,void*b,bool w){return blk_rw(store_blk,store_lba+lba,n,b,w);}
static bool fl(void){return blk_flush(store_blk);}
// Zu einem Snapshot mit Arbeitsspeicher gehört ein weiterer Eintrag mit derselben laufenden Nummer. Er steht unter vm+MAXDSK, zeigt auf den festgehaltenen Zustand (Aufbau wie in suspend.c),
// und statt des Namens merkt er sich, zu welchen Einstellungen der Zustand passt. job 1: Nach dem Zurücksetzen der Festplatten soll die VM dort weiterrechnen.
struct rinfo{u32 mem,id,len;u8 fw,nic2;};
static int ram(int s){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm==snaps[s].vm+MAXDSK&&snaps[i].seq==snaps[s].seq)return i;return -1;}
static void orphans(void){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm>=MAXDSK){bool ok=false;for(int k=0;k<MAXSNAP;k++)ok|=snaps[k].used&&snaps[k].vm==snaps[i].vm-MAXDSK&&snaps[k].seq==snaps[i].seq;if(!ok)snaps[i].used=0;}}
static bool save(void){orphans();
  memcpy(tab.magic,"KVSNAPS1",8);memcpy(tab.s,snaps,sizeof snaps);tab.serial=++serial;tab.crc=0;tab.crc=crc32(&tab,sizeof tab);
  memset(tb[0],0,sizeof tb[0]);memcpy(tb[0],&tab,sizeof tab);u32 n=sizeof tb[0]/512;
  return dsk(T0<<(serial&1),n,tb[0],true)&&fl()&&dsk(T0<<(~serial&1),n,tb[0],true)&&fl();}
void snap_load(bool fresh){                        // fresh: neuer Datenspeicher, alte Reste entfernen
  memset(snaps,0,sizeof snaps);memset(pos,0,sizeof pos);for(int i=0;i<MAXDSK;i++)bc[i].s=-1;serial=0;if(!store_blk)return;
  if(fresh){save();return;}
  int best=-1;for(int j=0;j<2;j++){struct tab*t=(void*)tb[j];if(!dsk(T0<<j,sizeof tb[0]/512,t,false)||memcmp(t->magic,"KVSNAPS1",8))continue;
    u32 c=t->crc;t->crc=0;if(crc32(t,sizeof*t)!=c)continue;if(best<0||t->serial>((struct tab*)tb[best])->serial)best=j;}
  if(best<0)return;struct tab*t=(void*)tb[best];serial=t->serial;memcpy(snaps,t->s,sizeof snaps);
  for(int i=0;i<MAXSNAP;i++){struct snap*s=&snaps[i];if(s->used&&(s->vm>=MAXDSK+MAXVM||s->start>=store.sectors||s->sect>store.sectors-s->start||(s->vm<MAXDSK?!dcfg(s->vm)->used||s->sect!=snap_size(dcfg(s->vm)->disk_sect):!store.vm[s->vm-MAXDSK].used)))s->used=0;}orphans();}
int snap_newest(int vm,u32 below){int b=-1;for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm==vm&&snaps[i].seq<below&&(b<0||snaps[i].seq>snaps[b].seq))b=i;return b;}
// ---- Schreiben mit Sicherung der alten Blöcke
static bool bm(int vm,int s,u32 sec){if(bc[vm].s==s&&bc[vm].sec==sec)return true;bc[vm].s=-1;if(!dsk(snaps[s].start+sec,1,bc[vm].b,false))return false;bc[vm].s=s;bc[vm].sec=sec;return true;}
bool vdisk_write(int vm,u64 lba,u32 n,void*buf){struct vmcfg*c=dcfg(vm);int s=snap_newest(vm,~0u);
  if(s>=0&&n){u32 a=lba/CH,e=(lba+n-1)/CH;bool cp=false;
    for(u32 pass=0;pass<2;pass++){                 // erst alle Inhalte sichern, dann die Liste ergänzen
      for(u32 k=a;k<=e;){u32 sec=k/4096;if(!bm(vm,s,sec))return false;u8*b=bc[vm].b;bool ch=false;
        for(;k<=e&&k/4096==sec;k++){if(b[k%4096/8]>>(k&7)&1)continue;
          if(pass){b[k%4096/8]|=1<<(k&7);ch=true;continue;}
          u64 o=(u64)k*CH;u32 m=MIN((u64)CH,c->disk_sect-o);if(!dsk(c->disk_start+o,m,cb,false)||!dsk(snaps[s].start+mapsect(c->disk_sect)+o,m,cb,true))return false;cp=true;}
        if(ch&&!dsk(snaps[s].start+sec,1,b,true)){bc[vm].s=-1;return false;}}
      if(!cp)break;if(!fl())return false;}}
  return dsk(c->disk_start+lba,n,buf,true);}
// ---- Verwaltung
static int job(int vm){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].job&&snaps[i].vm==vm)return i;return -1;}
int snap_job(int vm){int j=job(vm);if(j<0)return vm<MAXVM&&job(vm+MAXDSK)>=0?99:-1;u32 t=(dcfg(vm)->disk_sect+CH-1)/CH;return MIN(99u,(u32)((u64)pos[vm]*100/t));}
static int twin(int s){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm==snaps[s].vm+MAXVM&&snaps[i].seq==snaps[s].seq)return i;return -1;}      // derselbe Snapshot für die zweite Festplatte
static const char*empty(struct snap*s,u64 sect){   // Platz und leere Belegungsliste
  s->used=1;s->sect=snap_size(sect);u64 at;if(!store_alloc(s->sect,&at))return "Dafür ist nicht genug Platz frei. Ein Snapshot reserviert so viel Platz wie die Festplatten der VM.";s->start=at;
  static u8 z[65536];u32 m=(sect+CH-1)/CH/4096+1;for(u32 i=0;i<m;i+=128)if(!dsk(at+i,MIN(128u,m-i),z,true))return "Der Datenspeicher meldet einen Schreibfehler.";return 0;}
static const char*mk(int vm,const char*name,bool byplan,const struct susp*r){struct vmcfg*c=&store.vm[vm],*c2=&store.dsk[vm];      // r: der Zustand liegt schon sicher im Datenspeicher, die VM steht gerade still
  if(!store_blk||!c->disk_sect)return "Diese VM hat keine Festplatte.";if(!r&&vm_held(vm))return vm_held(vm);if(vm_prep(vm)>=0)return "Die Festplatte wird gerade noch bearbeitet.";
  int n=0,f=-1,g=-1,x=-1;u32 q=0;for(int i=MAXSNAP-1;i>=0;i--){if(!snaps[i].used){x=g;g=f;f=i;}else{q=MAX(q,snaps[i].seq);n+=snaps[i].vm==vm;}}
  if(n>=8)return "Mehr als 8 Snapshots je VM sind nicht möglich.";if(!c2->used)x=g;if(f<0||(c2->used&&g<0)||(r&&x<0))return "Die Liste der Snapshots ist voll. Bitte zuerst einen anderen löschen.";
  struct snap s;memset(&s,0,sizeof s);s.vm=vm;s.seq=q+1;s.byplan=byplan;s.time=clock_sec();strlcpy(s.name,name[0]?name:"Snapshot",sizeof s.name);
  const char*e=empty(&s,c->disk_sect);if(e)return e;snaps[f]=s;                                                    // erst mit dem Speichern der Tabelle gilt der Snapshot, dann für beide Festplatten zugleich
  if(c2->used){s.vm=vm+MAXVM;if((e=empty(&s,c2->disk_sect))){snaps[f].used=0;return e;}snaps[g]=s;}
  if(r){char nm[36];memcpy(nm,s.name,36);struct sussig q;sus_sig(vm,&q);struct rinfo m={c->mem_mb,sus_vid(vm),q.len,c->fw,store.nic2[vm].on};s.vm=vm+MAXDSK;s.start=r->at*2048ul;s.sect=r->len*2048ul;memset(s.name,0,sizeof s.name);memcpy(s.name,&m,sizeof m);snaps[x]=s;memcpy(s.name,nm,36);}
  bc[vm].s=bc[vm+MAXVM].s=-1;if(!fl()||!save()){snaps[f].used=0;if(c2->used)snaps[g].used=0;if(r)snaps[x].used=0;return "Speichern fehlgeschlagen.";}kprintf("VM %d: Snapshot %s%s angelegt\n",vm+1,s.name,r?" mit Arbeitsspeicher":"");return 0;}
const char*snap_new(int vm,const char*name){return mk(vm,name,false,0);}
const char*snap_add(int vm,const char*name,const struct susp*r){return mk(vm,name,false,r);}
const char*snap_room(int vm){                      // reicht es für einen Snapshot mit Arbeitsspeicher? Dessen eigener Platz ist schon vorgemerkt
  int n=0,f=0,d=1+store.dsk[vm].used;for(int i=0;i<MAXSNAP;i++){f+=!snaps[i].used;n+=snaps[i].used&&snaps[i].vm==vm;}
  if(n>=8)return "Mehr als 8 Snapshots je VM sind nicht möglich.";if(f<d+1)return "Die Liste der Snapshots ist voll. Bitte zuerst einen anderen löschen.";
  u64 a;u64 z=snap_size(store.vm[vm].disk_sect);if(!store_alloc(z,&a)||(d>1&&store_free_sectors()<z+snap_size(store.dsk[vm].disk_sect)))return "Dafür ist nicht genug Platz frei. Ein Snapshot reserviert so viel Platz wie die Festplatten und der Arbeitsspeicher der VM.";return 0;}
bool snap_owns(u32 at){if(at)for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm>=MAXDSK&&snaps[i].start==at*2048ul)return true;return false;}
u32 snap_mem(int s){int r=ram(s);if(r<0)return 0;struct rinfo m;memcpy(&m,snaps[r].name,sizeof m);return m.mem;}
static const char*start_job(int vm,int s,int j,int r){if(s<0||s>=MAXSNAP||!snaps[s].used||snaps[s].vm!=vm)return "Diesen Snapshot gibt es nicht mehr.";if(vm_held(vm))return vm_held(vm);if(bk_busy(vm))return bk_busy(vm);if(vm_prep(vm)>=0)return "Die Festplatte wird gerade noch bearbeitet.";
  int w=twin(s);if(j==2&&snap_newest(vm,snaps[s].seq)<0){if(w>=0)snaps[w].used=0;snaps[s].used=0;bc[vm].s=bc[vm+MAXVM].s=-1;return save()?0:"Speichern fehlgeschlagen.";}      // ältester Snapshot: seine Blöcke braucht niemand mehr
  // Eine laufende VM schreibt nur in den neuesten Snapshot. Ältere lassen sich deshalb nebenher löschen
  if(vm_state(vm)==VM_RUN&&(j==1||snap_newest(vm,~0u)==s))return j==1?"Bitte die VM zuerst ausschalten.":"Der neueste Snapshot lässt sich löschen, sobald die VM ausgeschaltet ist.";if(vm_cloning(vm))return "Diese VM wird gerade geklont.";
  snaps[s].job=j;if(w>=0)snaps[w].job=j;if(r>=0)snaps[r].job=1;pos[vm]=pos[vm+MAXVM]=0;if(!save()){snaps[s].job=0;if(w>=0)snaps[w].job=0;if(r>=0)snaps[r].job=0;return "Speichern fehlgeschlagen.";}return 0;}
const char*snap_revert(int vm,int s,bool mem){if(!mem)return start_job(vm,s,1,-1);      // mem: danach an der festgehaltenen Stelle weiterrechnen
  if(s<0||s>=MAXSNAP||!snaps[s].used||snaps[s].vm!=vm)return "Diesen Snapshot gibt es nicht mehr.";int r=ram(s);if(r<0)return "Dieser Snapshot enthält keinen Arbeitsspeicher.";
  struct rinfo m;memcpy(&m,snaps[r].name,sizeof m);struct vmcfg*c=&store.vm[vm];struct sussig q;sus_sig(vm,&q);static char t[260];
  if(!sus_vsame(vm,m.id))return "Der Arbeitsspeicher dieses Snapshots stammt von einer anderen KernVisor-Version oder einem anderen Prozessor. Die Festplatte allein lässt sich zurücksetzen.";
  if(m.mem!=c->mem_mb||m.fw!=c->fw||m.nic2!=store.nic2[vm].on||m.len!=q.len){
    snprintf(t,sizeof t,"Zu diesem Snapshot gehören %u MB Arbeitsspeicher, %u %s und %s mit %sGeräten. Stelle das zuerst wieder ein oder setze nur die Festplatte zurück.",m.mem,NVC(m.fw),NVC(m.fw)>1?"Prozessoren":"Prozessor",m.nic2?"zwei Netzwerkkarten":"eine Netzwerkkarte",(m.fw^c->fw)&0x8F?"anderen virtuellen ":"den jetzigen virtuellen ");return t;}
  return start_job(vm,s,1,r);}
const char*snap_delete(int vm,int s){return start_job(vm,s,2,-1);}
void snap_forget(int vm){bool any=false;for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].vm%MAXVM==vm){snaps[i].used=0;any=true;}bc[vm].s=bc[vm+MAXVM].s=-1;pos[vm]=pos[vm+MAXVM]=0;if(any)save();}
// Hintergrundarbeit in kleinen Schritten. Jeder Schritt darf nach einem Stromausfall wiederholt werden.
bool snap_tick(void){static u8 a[512],b[512];
  for(int r=0;r<MAXSNAP;r++)if(snaps[r].used&&snaps[r].job&&snaps[r].vm>=MAXDSK){int vm=snaps[r].vm-MAXDSK;if(job(vm)>=0||job(vm+MAXVM)>=0)continue;      // die Festplatten sind zurückgesetzt, jetzt gilt der festgehaltene Zustand. Er bleibt im Snapshot liegen und wird nur gelesen
    store.sus[vm]=(struct susp){snaps[r].start/2048,snaps[r].sect/2048,1,{0}};snaps[r].job=0;if(!store_save()||!save()){kprintf("VM %d: Der Arbeitsspeicher des Snapshots ist nicht verfügbar, der Datenspeicher meldet einen Fehler\n",vm+1);memset(&store.sus[vm],0,sizeof store.sus[vm]);}
    vm_prep_done(vm);return true;}
  for(int vm=0;vm<MAXDSK;vm++){int j=job(vm);if(j<0)continue;struct vmcfg*c=dcfg(vm);bool say=vm<MAXVM;u32 tot=(c->disk_sect+CH-1)/CH;int step=vm_state(vm%MAXVM)==VM_RUN?2:8;u64 md=mapsect(c->disk_sect);
    bool rev=snaps[j].job==1;int s=rev?snap_newest(vm,~0u):j,p=rev?-1:snap_newest(vm,snaps[j].seq);bc[vm].s=-1;
    if(!rev&&p<0){snaps[j].used=0;save();return true;}
    int moved=0;while(pos[vm]<tot&&moved<step){u32 sec=pos[vm]/4096;if(!dsk(snaps[s].start+sec,1,a,false)||(!rev&&!dsk(snaps[p].start+sec,1,b,false)))goto bad;bool ch=false;
      for(;pos[vm]<tot&&pos[vm]/4096==sec&&moved<step;pos[vm]++){u32 k=pos[vm]%4096;if(!(a[k/8]>>(k&7)&1)||(!rev&&(b[k/8]>>(k&7)&1)))continue;
        u64 o=(u64)pos[vm]*CH;u32 m=MIN((u64)CH,c->disk_sect-o);if(!dsk(snaps[s].start+md+o,m,cb,false)||!dsk(rev?c->disk_start+o:snaps[p].start+md+o,m,cb,true))goto bad;moved++;if(!rev){b[k/8]|=1<<(k&7);ch=true;}}
      if(ch&&(!fl()||!dsk(snaps[p].start+sec,1,b,true)))goto bad;}
    if(pos[vm]<tot)return true;
    if(!fl())goto bad;pos[vm]=0;
    if(rev&&s==j){static u8 z[512];for(u32 i=0;i<tot/4096+1;i++)if(!dsk(snaps[s].start+i,1,z,true))goto bad;if(!fl())goto bad;snaps[j].job=0;if(say)kprintf("VM %d: auf Snapshot %s zurückgesetzt\n",vm+1,snaps[j].name);}
    else{snaps[s].used=0;if(!rev&&say)kprintf("VM %d: Snapshot %s gelöscht\n",vm+1,snaps[s].name);}
    save();if(job(vm)<0)vm_prep_done(vm);return true;
bad:kprintf("VM %d: Snapshot konnte nicht verarbeitet werden, der Datenspeicher meldet einen Fehler\n",vm%MAXVM+1);snaps[j].job=0;pos[vm]=0;if(vm<MAXVM||rev)for(int r=0;r<MAXSNAP;r++)if(snaps[r].vm==vm%MAXVM+MAXDSK)snaps[r].job=0;return true;}
  return false;}

// ---- Snapshots nach Zeitplan
const char*snap_setplan(int vm,u32 days,u32 hour,u32 min,u32 keep){struct plan o=store.plan[vm];
  if(!store_blk||!store.vm[vm].disk_sect)return "Diese VM hat keine Festplatte.";if(days>127||hour>23||min>59)return "Bitte Wochentage und eine Uhrzeit wählen.";if(keep<1||keep>7)return "Behalten lassen sich 1 bis 7 Snapshots.";
  store.plan[vm]=(struct plan){days,hour,min,keep,clock_sec()};if(!store_save()){store.plan[vm]=o;return "Speichern fehlgeschlagen.";}return 0;}
u32 plan_due(const struct plan*p,u32 t){            // letzter geplanter Zeitpunkt bis t
  for(u32 k=0,l=clock_local(t)/86400;k<8;k++){u32 d=l-k,x=clock_utc(d*86400+p->hour*3600+p->min*60);if((p->days>>((d+3)%7)&1)&&x<=t)return x;}return 0;}      // der 1. Januar 1970 war ein Donnerstag
static bool same(int vm){                          // seit dem neuesten Snapshot hat sich auf keiner Festplatte etwas geändert
  static u8 z[512];for(int d=vm;d<MAXDSK;d+=MAXVM){struct vmcfg*c=dcfg(d);if(!c->used)continue;int s=snap_newest(d,~0u);if(s<0)return false;
    for(u32 i=0;i<(c->disk_sect+CH-1)/CH/4096+1;i++){if(!dsk(snaps[s].start+i,1,z,false))return false;for(int k=0;k<512;k++)if(z[k])return false;}}
  return true;}
void snap_plan(void){static u64 nx;static const char*said[MAXVM];u64 n=now_us();if(n<nx||host_ending())return;nx=n+3000000;u32 t=clock_sec();
  for(int i=0;i<MAXVM;i++){struct plan*p=&store.plan[i];if(!store.vm[i].used||!p->days||vm_prep(i)>=0||vm_held(i))continue;      // eine angehaltene VM ändert nichts, danach wird es nachgeholt
    int c=0,o=-1;for(int k=0;k<MAXSNAP;k++)if(snaps[k].used&&snaps[k].vm==i&&snaps[k].byplan){c++;if(o<0||snaps[k].seq<snaps[o].seq)o=k;}
    const char*e=0;if(c>p->keep)e=snap_delete(i,o);                                // überzählige gehen erst, wenn der neue sicher steht
    else{if(p->last>t){p->last=t;store_save();}                                     // die Uhr wurde zurückgestellt
      u32 due=plan_due(p,t);
      if(due<=p->last)continue;if(!same(i)&&(e=mk(i,"nach-Zeitplan",true,0))&&c>=p->keep&&!snap_delete(i,o))continue;     // zu wenig Platz: zuerst den ältesten entfernen
      if(!e||t-due>3600){p->last=due;store_save();}}
    if(e&&e!=said[i])kprintf("VM %d: Snapshot nach Zeitplan: %s\n",i+1,e);said[i]=e;}}
