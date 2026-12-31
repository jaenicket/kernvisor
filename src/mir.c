// Spiegel: Der Datenspeicher liegt auf Wunsch auf zwei Datenträgern. Alle übrigen Teile sehen nur vb und merken nichts davon
#include "kv.h"
#define R0 1024                                  // zwei Kopien des Merkblocks im Datenspeicher, Sektor 1024 und 1032
#define CH 256u
enum{OUT,BUILD,GOOD};
struct mrec{char magic[8];u32 crc,gen;u8 part[16];u8 self,clean,lost,st[2],pad[3];char lname[41],peer[41];}PACKED;   // lost: Der Spiegel ging verloren, lname: welcher Datenträger fehlt, peer: der andere Datenträger
static struct blk vb;
static struct{struct blk*d[2];u8 st[2],job,act;bool on,clean,lost;u32 gen;u64 lba,len,pos,lastw,done;u8 part[16];char lname[41];const char*say;char sname[41];}M;   // on: Merkblöcke führen, job: 1 füllen, 2 abgleichen
static u8 rb[4096] __attribute__((aligned(4096))),rt[4096] __attribute__((aligned(4096)));
static u8 b1[CH*SECT] __attribute__((aligned(65536))),b2[CH*SECT] __attribute__((aligned(65536)));
static bool live2(void){return M.st[M.act^1]!=OUT;}
// ---- Merkblock. Ab hier bis m_fl hält der Aufrufer die Sperre der Datenträger
static bool put(int k){struct mrec*r=(void*)rb;memset(rb,0,sizeof rb);memcpy(r->magic,"KVSPIEG1",8);r->gen=M.gen;memcpy(r->part,M.part,16);r->self=k;r->clean=M.clean;r->lost=M.lost;memcpy(r->st,M.st,2);memcpy(r->lname,M.lname,41);if(M.d[k^1])memcpy(r->peer,M.d[k^1]->model,41);r->crc=crc32(rb,sizeof rb);
  struct blk*b=M.d[k];for(int i=0;i<2;i++)if(!b->rw(b,M.lba+R0+i*8,8,rb,true)||!b->flush(b))return false;return true;}
static void drop(int k){                          // Datenträger k fällt aus dem Spiegel
  bool was=M.st[k]==GOOD;struct blk*b=M.d[k];M.st[k]=OUT;if(k==M.act)M.act^=1;M.gen++;M.job=0;M.clean=false;
  if(b&&b->off)b->off(b);                         // er darf danach nichts mehr in den Arbeitsspeicher schreiben
  if(was){M.lost=true;if(b)strlcpy(M.lname,b->model,41);}if(b)strlcpy(M.sname,b->model,41);M.say=was?"ist ausgefallen. Der Datenspeicher läuft auf dem zweiten Datenträger weiter":"nimmt die Daten nicht an. Der Spiegel ist nicht entstanden";
  put(M.act);}
static bool mark(bool clean){M.clean=clean;if(!clean){for(int k=0;k<2;k++)if(M.st[k]&&!put(k)&&M.st[k^1]==GOOD&&M.st[k]!=OUT){drop(k);return true;}return true;}
  bool ok=true;for(int k=0;k<2;k++)if(M.st[k])ok&=put(k);return ok;}
static bool m_rw1(struct blk*v,u64 l,u32 n,void*d,bool w){(void)v;
  struct blk*p=M.d[M.act];int o=M.act^1;
  if(!M.on||!live2())return p->rw(p,l,n,d,w);
  struct blk*q=M.d[o];
  if(!w){if(p->rw(p,l,n,d,false))return true;if(M.st[o]!=GOOD)return false;
    if(p->hung)drop(o^1);
    if(!q->rw(q,l,n,d,false))return false;
    if(M.st[o^1]==GOOD){if(p->rw(p,l,n,d,true)){if(!M.say){M.say="hatte unlesbare Stellen, sie sind aus dem Spiegel neu geschrieben";strlcpy(M.sname,p->model,41);}}else drop(o^1);}   // Beim Schreiben ersetzt ein Datenträger schlechte Sektoren
    return true;}
  if(M.clean){mark(false);if(!live2()){p=M.d[M.act];return p->rw(p,l,n,d,true);}}
  M.lastw=now_us();bool a=p->rw(p,l,n,d,true),b=q->rw(q,l,n,d,true);
  if(a&&b)return true;
  if(!b&&(a||M.st[o]==BUILD)){drop(o);return a;}
  if(b&&M.st[o]==GOOD){drop(o^1);return true;}
  return false;}
static bool m_fl1(struct blk*v){(void)v;int o=M.act^1;struct blk*p=M.d[M.act],*q=M.d[o];
  if(!M.on||!live2())return p->flush(p);
  bool a=p->flush(p),b=q->flush(q);if(a&&b)return true;
  if(!b&&(a||M.st[o]==BUILD)){drop(o);return a;}
  if(b&&M.st[o]==GOOD){drop(o^1);return true;}return false;}
#define Q blk_quick=M.on&&M.st[0]==GOOD&&M.st[1]==GOOD
static bool m_rw(struct blk*v,u64 l,u32 n,void*d,bool w){Q;bool ok=m_rw1(v,l,n,d,w);blk_quick=false;return ok;}
static bool m_fl(struct blk*v){Q;bool ok=m_fl1(v);blk_quick=false;return ok;}
// ---- Zusammensetzen beim Start
static bool get(struct blk*b,u64 a,const u8*part,struct mrec*o){bool ok=false;          // a: Anfang der Datenpartition
  if(b->gone||b->kind!=BK_DISK||a+R0+16>b->sectors)return false;
  for(int i=0;i<2;i++){struct mrec*r=(void*)rt;if(!blk_rw(b,a+R0+i*8,8,rt,false)||memcmp(r->magic,"KVSPIEG1",8))continue;
    u32 c=r->crc;r->crc=0;if(crc32(rt,sizeof rt)!=c||r->self>1||(part&&memcmp(r->part,part,16)))continue;if(!ok||r->gen>o->gen)memcpy(o,r,sizeof*o);else o->clean&=r->clean;ok=true;}
  return ok;}
int mir_gen(struct blk*b,u64 a,const u8*part){struct mrec r;return !get(b,a,part,&r)?0:r.st[r.self]==GOOD?(int)r.gen+1:-1;}   // Stand dieses Datenträgers. -1: unfertige Kopie, 0: gehörte nie zu einem Spiegel
static struct blk*partner(struct blk*b,u64 a,const u8*part,struct mrec*r,struct mrec*o){
  for(int i=0;i<nblks;i++){struct blk*x=blks[i];if(x==b||x->ssize!=b->ssize||!get(x,a,part,o)||o->self==r->self)continue;
    if(o->gen==r->gen||(o->gen+1==r->gen&&r->st[0]==GOOD&&r->st[1]==GOOD&&o->st[r->self]==GOOD))return x;}
  return 0;}
struct blk*mir_partner(struct blk*b,u64 a,const u8*part){struct mrec r,o;return get(b,a,part,&r)&&r.st[0]==GOOD&&r.st[1]==GOOD?partner(b,a,part,&r,&o):0;}
bool mir_stale(struct blk*b,u64 a,const u8*part){int g=mir_gen(b,a,part);if(g<0)return true;struct mrec r,o;if(!g||!get(b,a,part,&r))return false;
  for(int i=0;i<nblks;i++)if(blks[i]!=b&&get(blks[i],a,part,&o)&&o.gen>r.gen&&o.st[r.self]==OUT)return true;return false;}   // ein anderer Datenträger hat den neueren Stand
struct blk*mir_open(struct blk*b,u64 a,u64 len,const u8*part,bool same(struct blk*,struct blk*,u64)){
  memset(&M,0,sizeof M);M.d[0]=b;M.st[0]=GOOD;M.lba=a;M.len=len;memcpy(M.part,part,16);struct mrec r,o;
  memset(&vb,0,sizeof vb);strlcpy(vb.model,b->model,41);vb.bus=b->bus;vb.ssize=b->ssize;vb.sectors=a+len;vb.maxsect=b->maxsect;vb.rw=m_rw;vb.flush=m_fl;
  if(!get(b,a,part,&r))return &vb;
  int k=r.self;M.on=true;M.act=k;M.d[0]=0;M.d[k]=b;M.st[k]=GOOD;M.st[k^1]=OUT;M.gen=r.gen;M.lost=r.lost;memcpy(M.lname,r.lname,41);
  if(r.st[k^1]==OUT)return &vb;
  struct blk*x=partner(b,a,part,&r,&o);M.st[k^1]=r.st[k^1];
  if(!x){blk_lock(true);if(M.st[k^1]==GOOD)memcpy(M.lname,r.peer,41);drop(k^1);blk_lock(false);M.say=0;kprintf("Spiegel: Der zweite Datenträger fehlt, der Datenspeicher läuft auf %s\n",b->model);return &vb;}
  M.d[k^1]=x;vb.maxsect=MIN(b->maxsect,x->maxsect);M.pos=2048;
  if(M.st[k^1]==BUILD){M.job=1;M.lost=r.lost;kprintf("Spiegel: Der zweite Datenträger %s wird weiter gefüllt\n",x->model);}
  else if(!r.clean||!o.clean||o.gen!=r.gen||!same(b,x,a)){M.job=2;kprintf("Spiegel: Nach dem unerwarteten Ende gleicht der Host beide Datenträger ab\n");}
  if(M.job){blk_lock(true);mark(false);blk_lock(false);}
  else{M.clean=true;kprintf("Spiegel: %s und %s sind auf demselben Stand\n",b->model,x->model);}
  return &vb;}
// ---- Bedienung
int mir_role(struct blk*b){for(int k=0;k<2;k++)if(M.d[k]==b&&b)return !store_blk?0:k==M.act?1:M.st[k]==GOOD?2:M.st[k]==BUILD?3:0;return 0;}   // 1 Datenspeicher, 2 Spiegel, 3 Spiegel wird gefüllt
int mir_state(int*pct){u64 z=M.lba+M.len-store_free_sectors();*pct=M.job?(int)MIN(M.done*100/z,99ul):0;return !store_blk||!live2()?0:M.job==1?1:M.job==2?3:2;}
const char*mir_lost(void){return M.lost?M.lname:0;}
static bool wipe(struct blk*b){memset(b1,0,sizeof b1);return blk_rw(b,0,64,b1,true)&&blk_rw(b,b->sectors-64,64,b1,true)&&blk_rw(b,M.lba+R0,16,b1,true)&&blk_flush(b);}
const char*mir_add(struct blk*b){
  if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(live2())return "Der Datenspeicher ist schon gespiegelt.";
  if(b->kind!=BK_DISK||b->gone||b==M.d[M.act])return "Dieser Datenträger eignet sich nicht als Spiegel.";
  if(b->hung)return "Dieser Datenträger antwortet nicht mehr. Tausche ihn aus und starte den Host neu.";
  if(b->ssize!=vb.ssize)return "Beide Datenträger brauchen dieselbe Blockgröße. Dieser arbeitet mit einer anderen.";
  if(b->sectors<gpt_need(M.lba+M.len,b->ssize))return "Dieser Datenträger ist zu klein. Er muss mindestens so groß sein wie der Datenträger mit dem Datenspeicher.";
  if(!wipe(b))return "Dieser Datenträger nimmt keine Daten an.";
  blk_lock(true);int o=M.act^1;M.d[o]=b;M.st[o]=BUILD;M.on=true;M.gen++;M.clean=false;M.pos=2048;M.done=0;M.job=1;vb.maxsect=MIN(M.d[M.act]->maxsect,b->maxsect);
  bool ok=put(M.act);if(ok&&!put(o)){drop(o);ok=false;}if(!ok&&live2()){M.st[o]=OUT;M.job=0;}M.say=0;blk_lock(false);
  if(!ok)return "Der Spiegel konnte nicht eingerichtet werden, ein Datenträger meldet einen Schreibfehler.";
  kprintf("Spiegel: %s wird mit dem Datenspeicher gefüllt\n",b->model);return 0;}
const char*mir_del(void){if(!store_blk||(!live2()&&!M.lost))return "Der Datenspeicher ist zurzeit nicht gespiegelt.";
  blk_lock(true);int o=M.act^1;struct blk*b=live2()?M.d[o]:0;M.st[o]=OUT;M.job=0;M.lost=false;M.lname[0]=0;M.gen++;M.clean=false;bool ok=put(M.act);blk_lock(false);
  if(b)wipe(b);kprintf(b?"Spiegel: entfernt, der Datenspeicher liegt nur noch auf einem Datenträger\n":"Spiegel: Der Host arbeitet mit einem Datenträger weiter\n");return ok?0:"Der Datenspeicher meldet einen Schreibfehler.";}
void mir_close(void){if(M.on&&live2()&&!M.job&&!M.clean){blk_lock(true);if(m_fl(&vb)&&live2())mark(true);blk_lock(false);}}
// ---- Hintergrundarbeit: true, solange es etwas zu tun gibt
static bool copy(u64 l,u32 n){                    // ein Stück übertragen oder vergleichen. Kein Schreibvorgang kommt dazwischen
  int o=M.act^1;struct blk*p=M.d[M.act],*q=M.d[o];
  if(M.job==1){if(!p->rw(p,l,n,b1,false)){drop(o);M.say="ließ sich nicht füllen: Der Datenspeicher hat unlesbare Stellen. Sichere deine VMs";return false;}
    if(!q->rw(q,l,n,b1,true)){drop(o);return false;}return true;}
  bool a=p->rw(p,l,n,b1,false),b=q->rw(q,l,n,b2,false);
  if(a&&b&&!memcmp(b1,b2,n*SECT))return true;
  if(!a){if(!b)return true;if(p->hung||!p->rw(p,l,n,b2,true)){drop(M.act);return false;}return true;}
  if(q->hung||!q->rw(q,l,n,b1,true)){drop(o);return false;}return true;}
bool mir_tick(void){
  if(M.say){kprintf("Spiegel: %s %s\n",M.sname,M.say);M.say=0;}
  if(!M.on||!live2())return false;
  if(!M.job){if(!M.clean&&now_us()>M.lastw+20000000&&blk_try()){if(m_fl(&vb)&&live2())mark(true);blk_lock(false);}return false;}            // 20 Sekunden ohne Schreiben: Beide sind gleich, ein Stromausfall braucht dann keinen Abgleich
  u64 end=M.lba+M.len;static u64 at;u64 t=now_us();if(t<at)return false;
  for(int i=0;i<8&&M.job&&M.pos<end;i++){
    if(M.pos>=M.lba+STORE_DATA&&!((M.pos-M.lba)&2047)){int k=0;while(M.pos<end&&!store_used(M.pos-M.lba)){M.pos+=2048;if(++k==2048)return true;}if(M.pos>=end)break;}   // freier Platz: Wer ihn später belegt, schreibt ohnehin auf beide
    u32 n=MIN((u64)MIN(CH,vb.maxsect),end-M.pos);if(!blk_try())return true;bool ok=M.job&&copy(M.pos,n);blk_lock(false);if(!ok)return true;M.pos+=n;M.done+=n;}
  at=now_us();at+=(at-t)/4;                                                       // den VMs bleibt ein Teil der Zeit
  if(M.pos<end)return true;
  if(M.job==1&&!gpt_clone(M.d[M.act],M.d[M.act^1])){blk_lock(true);if(M.job)drop(M.act^1);blk_lock(false);return true;}
  blk_lock(true);if(M.job&&m_fl(&vb)&&live2()){bool b=M.job==1;int o=M.act^1;M.job=0;if(b){M.st[o]=GOOD;M.gen++;M.lost=false;M.lname[0]=0;if(!put(o)||!put(M.act))drop(o);}
    if(live2()&&!M.say){strlcpy(M.sname,M.d[o]->model,41);M.say=b?"ist gefüllt. Der Datenspeicher ist jetzt gespiegelt":"ist abgeglichen, beide Datenträger sind auf demselben Stand";}}
  blk_lock(false);return true;}
