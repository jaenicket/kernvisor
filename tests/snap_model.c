// Prüft Snapshots und Klone gegen ein Modell, mit zufälligen Stromausfällen: nicht gesicherte Schreibzugriffe gehen dabei teilweise verloren.
// Bauen: gcc -O1 -w -I../src snap_model.c ../src/snap.c -o /tmp/snap_model && /tmp/snap_model [Läufe [Startwert]]
#include "kv.h"
#undef strlcpy
extern int printf(const char*,...);extern void*malloc(size_t),*calloc(size_t,size_t);extern int rand(void);extern void srand(unsigned),exit(int);extern int atoi(const char*);
#include <setjmp.h>
#define DS 5000u                                    // Plattengröße in Sektoren, krumm mit Absicht
#define N 170000u
static u8*dur;static u8*vol;static struct{u64 l;u32 n;u8*p;}jr[100000];static int nj,left=-1;static jmp_buf jb;u32 now=1;
struct super store;static struct blk dk;struct blk*store_blk=&dk;u64 store_lba=0;static int running[MAXVM];
void kprintf(const char*f,...){}u32 rtc_sec(void){return now++;}u32 clock_sec(void){return now;}static u64 us;u64 now_us(void){return us+=3000001;}int host_ending(void){return 0;}bool store_save(void){return true;}void kv_strlcpy(char*d,const char*s,size_t n){while(n-->1&&*s)*d++=*s++;*d=0;}
u32 crc32(const void*p,size_t n){const u8*b=p;u32 c=~0u;while(n--){c^=*b++;for(int i=0;i<8;i++)c=c&1?c>>1^0xEDB88320:c>>1;}return ~c;}
static void crash(void){int keep=nj?rand()%(nj+1):0;for(int i=0;i<nj;i++)if(i<keep||rand()%2)memcpy(dur+jr[i].l*512,jr[i].p,jr[i].n*512);nj=0;memcpy(vol,dur,N*512ul);longjmp(jb,1);}
bool blk_flush(struct blk*b){return b->flush(b);}const char*bk_busy(int i){return 0;}
bool blk_rw(struct blk*b,u64 l,u64 n,void*p,bool w){if(l+n>N){printf("AUSSERHALB\n");exit(1);}if(!w){memcpy(p,vol+l*512,n*512);return true;}
  if(left>=0&&left--==0)crash();static u8*pool;static u64 o;if(!pool)pool=malloc(1ul<<30);if(o+n*512>1ul<<30)o=0;u8*c=pool+o;o+=n*512;memcpy(c,p,n*512);jr[nj].l=l;jr[nj].n=n;jr[nj++].p=c;memcpy(vol+l*512,p,n*512);return true;}
static bool flu(struct blk*b){if(left>=0&&left--==0)crash();for(int i=0;i<nj;i++)memcpy(dur+jr[i].l*512,jr[i].p,jr[i].n*512);nj=0;return true;}
static int const ND=3,DN[]={0,1,1+MAXVM};             // VM 0 mit einer, VM 1 mit zwei Festplatten
bool vm_cloning(int i){return false;}const char*vm_held(int i){return 0;}
bool store_alloc(u64 n,u64*at){u64 a=2048;for(;;){bool h=false;for(int i=0;i<MAXDSK;i++)if(dcfg(i)->used&&a<dcfg(i)->disk_start+DS&&a+n>dcfg(i)->disk_start){a=ALIGN_UP(dcfg(i)->disk_start+DS,2048);h=true;}for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&a<snaps[i].start+snaps[i].sect&&a+n>snaps[i].start){a=ALIGN_UP(snaps[i].start+snaps[i].sect,2048);h=true;}if(!h)break;}if(a+n>N)return false;*at=a;return true;}
int vm_prep(int i){int p=snap_job(i);return p>=0?p:snap_job(i+MAXVM);}int vm_state(int i){return running[i]?VM_RUN:VM_OFF;}void vm_prep_done(int i){}
static u8 cur[3][DS*512];static struct{u32 seq;u8 d[DS*512];}*sv[3];static int ns[3];
static void bad(const char*t,int r){printf("FEHLER %s, Lauf %d\n",t,r);exit(1);}
static int byseq(int d,u32 q){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used&&snaps[i].seq==q&&snaps[i].vm==DN[d])return i;return -1;}
#define OF(v,d) for(int d=(v);d<ND;d+=(v)?1:ND)      // alle Festplatten der VM v
static void check(int r){static u8 t[DS*512];for(int v=0;v<ND;v++){if(memcmp(vol+dcfg(DN[v])->disk_start*512,cur[v],DS*512))bad("aktueller Stand",r);
    memcpy(t,cur[v],DS*512);int k=ns[v];                                       // Stände rückwärts rekonstruieren
    for(int s=-1;(s=snap_newest(DN[v],s<0?~0u:snaps[s].seq))>=0;){if(!k--||sv[v][k].seq!=snaps[s].seq)bad("Liste",r);u8*a=vol+snaps[s].start*512,*d=a+(snaps[s].sect-ALIGN_UP(DS,2048))*512;
      for(u32 c=0;c<(DS+511)/512;c++)if(a[c/8]>>(c&7)&1){u32 m=MIN(512u,DS-c*512);memcpy(t+c*512*512,d+c*512*512,m*512);}
      if(memcmp(t,sv[v][k].d,DS*512))bad("Snapshot",r);}
    if(k)bad("Snapshot fehlt",r);}if(ns[1]!=ns[2])bad("Festplatten uneins",r);}
static volatile int wd=-1;static int on;static void torn(int v,u8*w,u32 l,u32 n,int r){u8*d=vol+(dcfg(DN[v])->disk_start+l)*512;for(u32 i=0;i<n;i++)if(memcmp(d+i*512,w+i*512,512)&&memcmp(d+i*512,cur[v]+(l+i)*512,512))bad("Sektor zerrissen",r);memcpy(cur[v]+l*512,d,n*512);}
int main(int ac,char**av){int from=ac>2?atoi(av[2]):0,runs=ac>1?atoi(av[1]):3000,cr=0;dk.flush=flu;dur=calloc(N,512);vol=calloc(N,512);for(int d=0;d<ND;d++)sv[d]=malloc(sizeof**sv*9);store.sectors=N;
  for(int d=0;d<ND;d++){struct vmcfg*c=dcfg(DN[d]);c->used=1;c->disk_sect=DS;c->disk_start=2048+d*6144;}snap_load(true);nj=0;memcpy(dur,vol,N*512ul);
  for(int r=0;r<runs;r++){srand(r+1+from);volatile int v=rand()%ND,op=rand()%10;static u8 w[200*512];static volatile u32 l,n;static volatile int k;static volatile u32 q;static volatile bool done;done=false;q=0;k=-1;
    left=rand()%3?-1:rand()%20;if(op>=6)v=v>0;
    if(!setjmp(jb)){
      if(op<6){l=rand()%DS;n=1+rand()%200;if(l+n>DS)n=DS-l;for(u32 i=0;i<n*512;i++)w[i]=rand();if(!vdisk_write(DN[v],l,n,w))bad("Schreiben",r);flu(0);memcpy(cur[v]+l*512,w,n*512);}
      else if(op==6||!ns[v]){k=100;if(ns[v]<4){for(int i=0;i<MAXSNAP;i++)if(snaps[i].used)q=MAX(q,snaps[i].seq);q++;if(!snap_new(v,"x"))done=true;}}
      else{k=rand()%ns[v];if(op>7&&ns[v]>2)k=1+rand()%(ns[v]-2);q=sv[v][k].seq;running[v]=op>7&&k<ns[v]-1&&rand()%2;const char*e=op==7?snap_revert(v,byseq(v,q)):snap_delete(v,byseq(v,q));if(e)bad(e,r);done=true;
        while(vm_prep(v)>=0){snap_tick();if(running[v]){on++;OF(v,d){l=rand()%DS;n=1+rand()%200;if(l+n>DS)n=DS-l;for(u32 i=0;i<n*512;i++)w[i]=rand();wd=d;if(!vdisk_write(DN[d],l,n,w))bad("Schreiben nebenher",r);flu(0);memcpy(cur[d]+l*512,w,n*512);wd=-1;}}}}
    }else{cr++;left=-1;running[v]=0;snap_load(false);if(wd>=0){torn(wd,w,l,n,r);wd=-1;}
      if(op<6){u8*d=vol+(dcfg(DN[v])->disk_start+l)*512;for(u32 i=0;i<n;i++){if(memcmp(d+i*512,w+i*512,512)&&memcmp(d+i*512,cur[v]+(l+i)*512,512))bad("Sektor zerrissen",r);}memcpy(cur[v]+l*512,d,n*512);}
      else while(vm_prep(v)>=0)snap_tick();}
    left=-1;running[v]=0;flu(0);
    if(op>=6)OF(v,d){if(k==100){if(q&&byseq(d,q)>=0){sv[d][ns[d]].seq=q;memcpy(sv[d][ns[d]++].d,cur[d],DS*512);}}
      else if(op==7){bool did=!memcmp(vol+dcfg(DN[d])->disk_start*512,sv[d][k].d,DS*512)&&snap_newest(DN[d],~0u)==byseq(d,q);if(!did&&done)bad("Zurücksetzen",r);if(did){memcpy(cur[d],sv[d][k].d,DS*512);ns[d]=k+1;}}
      else if(byseq(d,q)<0){for(int i=k;i<ns[d]-1;i++)memcpy(&sv[d][i],&sv[d][i+1],sizeof**sv);ns[d]--;}else if(done)bad("Löschen",r);}
    check(r);}
  printf("OK: %d Schritte, %d Stromausfälle, %d Schreibzugriffe während des Löschens\n",runs,cr,on);return 0;}
