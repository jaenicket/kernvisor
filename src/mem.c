// Physischer Speicher und Seitentabellen
#include "kv.h"
extern u64 pml4[512]; extern char _kstart[],_kend[];
struct mbinfo boot;
#define MAXFR (1ul<<19)                    // bis 1 TiB RAM
static u8 freemap[MAXFR/8]; static u64 nframes,nfree,hint; static u64 ptop,pcur;
struct rng{u64 a,b;}; static struct rng avail[128],resv[24];static int na,nr;

static u64 *ptnew(void){return palloc(1);}
static void map2m(u64 pa,u64 fl){
  u64*l=pml4;
  for(int s=39;s>21;s-=9){u64*e=&l[pa>>s&511];if(!(*e&1))*e=(u64)ptnew()|3;l=(u64*)(*e&0xFFFFFFFFF000ul);}
  l[pa>>21&511]=pa|fl;asm volatile("invlpg (%0)"::"r"(pa):"memory");}
void *map_phys(u64 pa,u64 len,int type){
  u64 fl=0x83|(type==MAP_UC?0x18:type==MAP_WC?0x1000|0:0);   // WC liegt in PAT-Eintrag 4
  for(u64 a=pa&~(FRAME-1);a<pa+len;a+=FRAME)map2m(a,fl);
  if(type!=MAP_WB)asm volatile("wbinvd");
  return (void*)pa;}
static void reserve(u64 a,u64 b){if(nr<24)resv[nr++]=(struct rng){a,b};}

void mem_init(u64 mbi){
  static u8 copy[65536] __attribute__((aligned(8)));
  u32 sz=*(u32*)mbi;if(sz>sizeof copy)panic("Multiboot-Daten zu groß");
  memcpy(copy,(void*)mbi,sz);
  for(u8*p=copy+8;p<copy+sz;){
    u32 t=*(u32*)p,l=*(u32*)(p+4);if(!t)break;
    if(t==1)strlcpy(boot.cmdline,(char*)p+8,sizeof boot.cmdline);
    if(t==3&&boot.nmod<8){int i=boot.nmod++;boot.mod[i].start=*(u32*)(p+8);boot.mod[i].end=*(u32*)(p+12);strlcpy(boot.mod[i].name,(char*)p+16,32);reserve(*(u32*)(p+8),*(u32*)(p+12));}
    if(t==6){u32 es=*(u32*)(p+8);for(u8*e=p+16;e+es<=p+l;e+=es)if(*(u32*)(e+16)==1&&na<128)avail[na++]=(struct rng){*(u64*)e,*(u64*)e+*(u64*)(e+8)};}
    if(t==8){boot.fb=*(u64*)(p+8);boot.fbpitch=*(u32*)(p+16);boot.fbw=*(u32*)(p+20);boot.fbh=*(u32*)(p+24);boot.fbbpp=p[28];boot.fbtype=p[29];
      if(p[29]==1){boot.rpos=p[32];boot.gpos=p[34];boot.bpos=p[36];}}
    p+=ALIGN_UP(l,8);
  }
  static u8 rs[64] __attribute__((aligned(16)));
  for(u8*p=copy+8;p<copy+sz;){u32 t=*(u32*)p,l=*(u32*)(p+4);if(!t)break;
    if(t==15||(t==14&&!boot.rsdp)){memcpy(rs,p+8,MIN(l-8,64u));boot.rsdp=(u64)rs;}p+=ALIGN_UP(l,8);}
  reserve(0,(u64)_kend);
  for(int i=0;i<na;i++)for(u64 f=ALIGN_UP(avail[i].a,FRAME);f+FRAME<=avail[i].b;f+=FRAME){
    if(f/FRAME>=MAXFR)break;
    bool ok=true;for(int j=0;j<nr;j++)if(f<resv[j].b&&f+FRAME>resv[j].a)ok=false;
    if(ok){freemap[f/FRAME/8]|=1<<(f/FRAME%8);nfree++;}
    nframes=MAX(nframes,f/FRAME+1);}
  if(nfree<8)panic("Zu wenig Arbeitsspeicher");
  // RAM oberhalb von 4 GiB einblenden
  for(int i=0;i<na;i++)for(u64 a=MAX(avail[i].a&~(FRAME-1),1ul<<32);a<avail[i].b&&a/FRAME<MAXFR;a+=FRAME)map2m(a,0x83);
}
u64 low_page(void){                               // freie Seite unter 640 KB für den Start weiterer Kerne
  u64 r=0;for(int i=0;i<na;i++)for(u64 p=ALIGN_UP(MAX(avail[i].a,PAGE),PAGE);p+PAGE<=avail[i].b&&p<0x9F000;p+=PAGE)r=p;return r;}
static u64 frame_take(bool low){
  u64 n=low?MIN(nframes,2048ul):nframes;
  if(!low){for(u64 k=0;k<n;k++){u64 i=n-1-(hint+k)%n;if(freemap[i/8]>>(i%8)&1){freemap[i/8]&=~(1<<(i%8));nfree--;hint=(hint+k)%n;return i*FRAME;}}return 0;}
  for(u64 i=1;i<n;i++)if(freemap[i/8]>>(i%8)&1){freemap[i/8]&=~(1<<(i%8));nfree--;return i*FRAME;}
  return 0;}
u64 frame_alloc(void){                      // von oben, immer mit Reserve für den Kernel
  if(nfree<8)return 0;
  u64 f=frame_take(false);if(f)memset((void*)f,0,FRAME);return f;}
void frame_free(u64 f){u64 i=f/FRAME;freemap[i/8]|=1<<(i%8);nfree++;}
// ---- Einzelne 4-KiB-Seiten. Ein angebrochener Rahmen verkettet seine freien Seiten; sind alle 512 frei, geht er als Ganzes zurück.
struct fpage{struct fpage*n,*p;};static struct fpage*pl;static u64 pfree;static u16 pcnt[MAXFR];   // pcnt: freie Seiten im angebrochenen Rahmen
static void pg_in(u64 a){struct fpage*f=(void*)a;f->p=0;f->n=pl;if(pl)pl->p=f;pl=f;pfree++;pcnt[a/FRAME]++;}
static void pg_out(u64 a){struct fpage*f=(void*)a;if(f->p)f->p->n=f->n;else pl=f->n;if(f->n)f->n->p=f->p;pfree--;pcnt[a/FRAME]--;}
u64 page_alloc(void){                       // genullt; 0, wenn nur noch die Reserve des Kernels da ist
  if(!pl){if(nfree<8)return 0;u64 f=frame_take(false);if(!f)return 0;for(int c=511;c>=0;c--)pg_in(f+c*PAGE);}
  u64 a=(u64)pl;pg_out(a);memset((void*)a,0,PAGE);return a;}
void page_free(u64 a){u64 f=a&~(FRAME-1);pg_in(a);if(pcnt[a/FRAME]<512)return;for(int c=0;c<512;c++)pg_out(f+c*PAGE);frame_free(f);}
u64 mem_pages(void){return (nfree>8?(nfree-8)*512:0)+pfree;}   // für VMs noch vergebbare Seiten
u64 mem_frames(void){return nfree;}
void *palloc(int n){
  if(!n)return 0;
  if(pcur+n*PAGE>ptop){pcur=frame_take(true);if(!pcur)panic("Kernel-Speicher erschöpft");ptop=pcur+FRAME;}
  void*r=(void*)pcur;pcur+=n*PAGE;memset(r,0,n*PAGE);return r;}
u64 mem_total(void){u64 t=0;for(int i=0;i<na;i++)t+=avail[i].b-avail[i].a;return t;}
u64 mem_free(void){return nfree*FRAME+pfree*PAGE;}
