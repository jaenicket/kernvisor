// Prüft src/flash.c auf dem Entwicklungsrechner: zerstört den Baustein nach der Sperre beliebig, lässt beim Speichern den Strom ausfallen und vergleicht danach mit dem Stand bei der Sperre.
// gcc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=alignment -I../src -o flash_fuzz flash_fuzz.c   Aufruf: flash_fuzz <guest-uefi> <guest-sbkeys> <Startwert> <Sekunden>
#include "../src/flash.c"
#undef strlcpy
#include <setjmp.h>
extern int printf(const char*,...),atoi(const char*),open(const char*,int,...);extern long read(int,void*,u64),time(long*);extern void*calloc(u64,u64),exit(int),abort(void);
extern void*aligned_alloc(u64,u64);
static u8 plt[2<<20],alt[2<<20];static bool strom=true;static long rest=-1;static jmp_buf aus;static u64 rs;static u32 rnd(void){rs=rs*6364136223846793005ul+1442695040888963407ul;return rs>>33;}
struct super store;struct blk*store_blk,bk;u64 store_lba;struct lock kl;int ncpu=1;struct mbinfo boot;u64 tsc_khz=1000;static u64 uhr=1000000;static bool still;static int gemeldet,ergaenzt;
u64 now_us(void){return uhr;}
void kprintf(const char*f,...){if(strstr(f,"wiederhergestellt"))gemeldet++;if(strstr(f,"erweitert"))ergaenzt++;if(strstr(f,"neu angelegt")||strstr(f,"konnten nicht")){printf("FEHLER %s",f);exit(1);}}
static struct{u32 o,n;u8 d[65536];}pend[256];static int np;                                                             // noch nicht gesicherte Schreibzugriffe
static void cut(void){for(int i=0;i<np;i++)for(u32 k=0;k<pend[i].n;k+=512)if(rnd()%2)memcpy(alt+pend[i].o+k,pend[i].d+k,512);np=0;memcpy(plt,alt,sizeof plt);rest=-1;longjmp(aus,1);}      // jeder Sektor davon ist angekommen oder nicht
bool blk_rw(struct blk*b,u64 l,u64 n,void*p,bool w){u64 o=l*512;if(o<1048576||o+n*512>2<<20)abort();if(!w){memcpy(p,plt+o,n*512);return true;}if(!rest)cut();if(rest>0)rest--;
  if(np==256||n*512>65536)abort();pend[np].o=o;pend[np].n=n*512;memcpy(pend[np++].d,p,n*512);memcpy(plt+o,p,n*512);return true;}
bool blk_flush(struct blk*b){if(!rest)cut();if(rest>0)rest--;for(int i=0;i<np;i++)memcpy(alt+pend[i].o,pend[i].d,pend[i].n);np=0;return true;}
u64 frame_alloc(void){static u8*f;if(!f)f=aligned_alloc(FRAME,FRAME);memset(f,0,FRAME);return (u64)f;}void*palloc(int n){return calloc(n,4096);}
void npt_map(struct vm*v,u64 g,u64 h){}void npt_flush(struct vm*v){}bool store_alloc(u64 n,u64*a){abort();}bool store_save(void){return true;}bool tpm_wipe(u64 l){return true;}
u32 mod_find(const char*n){return !strcmp(n,"guest-uefi")?0:1;}
u32 crc32(const void*p,size_t n){static u32 t[256];if(!t[1])for(u32 i=0;i<256;i++){u32 c=i;for(int k=0;k<8;k++)c=c&1?c>>1^0xEDB88320:c>>1;t[i]=c;}u32 c=~0u;for(const u8*q=p;n--;)c=t[(c^*q++)&255]^c>>8;return ~c;}
static void add(u8*p,const char*n,const u8*g,u32 attr,const void*d,u32 l){u32 o=VSTART,e=vend(p);struct var*q;while((q=at(p,o,e)))o+=vsize(q);if(o+60+l+200>e)return;q=(void*)(p+o);memset(q,0,60);q->id=0x55AA;q->st=0x3F;q->attr=attr;q->nn=strlen(n)*2+2;q->nd=l;memcpy(q->guid,g,16);u8*z=(u8*)(q+1);for(u32 i=0;i<=strlen(n);i++)z[i*2]=n[i],z[i*2+1]=0;memcpy(z+q->nn,d,l);}
static void ende(const char*s,long i){printf("FEHLER in Runde %ld: %s\n",i,s);exit(1);}
int main(int c,char**a){static u8 fw[4<<20],k[65536];u64 f=open(a[1],0);read(f,fw,sizeof fw);f=open(a[2],0);u32 kn=read(f,k,sizeof k);rs=atoi(a[3])*0x9E3779B97F4A7C15ul+1;
  // boot.mod speichert 32-Bit-Adressen, wenn der Kernel das so will: dann muss der Speicher unten liegen
  extern void*mmap(void*,u64,int,int,int,long);u8*lo=mmap((void*)0x10000000,8<<20,3,0x32,-1,0);memcpy(lo,fw,sizeof fw);memcpy(lo+(4<<20),k,kn);boot.mod[0].start=(u64)lo;boot.mod[0].end=(u64)lo+sizeof fw;boot.mod[1].start=(u64)lo+(4<<20);boot.mod[1].end=boot.mod[1].start+kn;
  store_blk=&bk;store.nv[0]=1;store.vm[0].used=1;struct vm*v=calloc(1,sizeof*v);v->npt=calloc(66,4096);static u8 safe[VLEN];long i=0,cuts=0,grow=0,end=time(0)+atoi(a[4]);static u8 D[70000];
  memcpy(plt+1048576,fw,NVLEN);memcpy(alt,plt,sizeof plt);
  for(;time(0)<end;i++){bool sperre=false;const char*e;memset(v,0,sizeof*v);v->npt=calloc(66,4096);v->uefi=true;store.vm[0].fw=0x80|(rnd()%4)<<2;
    if(rnd()%50==0){memcpy(plt+1048576,fw,NVLEN);memcpy(alt,plt,sizeof plt);store.vm[0].fw|=4;}
    if(!setjmp(aus)){
      if((e=flash_setup(v,fw)))ende(e,i);u8*p=(u8*)v->rom2;
      for(int j=rnd()%4;j--;){char n[8]="Bs0";n[2]+=rnd()%9;struct var*q=pick(p,vend(p),G_FW[5],n);if(q)q->st=0x3C;add(p,n,G_FW[5],rnd()%2?3:7,D,rnd()%300+1);}                // Startphase: die Firmware darf alles
      v->fldue=1;uhr+=300000;flash_tick(v,uhr);
      u64 x=0x60;flash_io(v,FLASH,1,&x,true);x=0x2F;flash_io(v,FLASH,1,&x,true);x=0xFF;flash_io(v,FLASH,1,&x,true);if(!v->fllock)ende("nicht gesperrt",i);memcpy(safe,p,VLEN);sperre=true;gemeldet=ergaenzt=0;
      bool brav=rnd()%4==0;int z=rnd()%5+1;if(rnd()%3==0)rest=rnd()%40;
      while(z--){for(int j=rnd()%5;j--;){char n[8]="Rt0";n[2]+=rnd()%9;struct var*q=pick(p,vend(p),G_GLOBAL,n);if(q)q->st=0x3C;add(p,n,G_GLOBAL,7,D,rnd()%300+1);}
        if(!brav){u32 r=rnd()%8;struct var*q=pick(p,vend(p),G_IMG,"dbx");
          if(r<3)for(int j=rnd()%40;j--;){u32 o=rnd()%3?rnd()%16384:rnd()%NVLEN;p[o]=rnd()%2?rnd():rnd()%2?0xFF:p[o]^(1<<rnd()%8);}
          else if(r==3)memset(p+(rnd()%132)*4096,rnd()%2?0xFF:rnd(),4096);else if(r==4)for(u32 j=0,m=rnd()%NVLEN;j<m;j++)p[j]=rnd();
          else if(r==5)for(int j=0;j<4200;j++)add(p,"Voll",rnd()%2?G_GLOBAL:G_IMG,rnd()%2?7:rnd()%64,D,rnd()%40);
          else if(r==6)add(p,rnd()%2?"PK":"MokSBState",rnd()%2?G_GLOBAL:G_IMG,rnd()%64,D,rnd()%60);
          else if(q&&q->nd<30000){static u8 b[31000];u32 n=q->nd;memcpy(b,(u8*)(q+1)+q->nn,n);struct lst l={.size=28+48*(1+rnd()%3),.each=48};memcpy(l.type,T_SHA256,16);if(rnd()%4==0)l.size=rnd();if(rnd()%6==0)l.each=rnd()%100;memcpy(b+n,&l,28);for(int j=0;j<200;j++)b[n+28+j]=rnd();if(rnd()%5==0)b[rnd()%n]^=1;q->st=0x3C;add(p,"dbx",G_IMG,q->attr,b,n+28+48*((l.size-28)/48%4));}}
        uhr+=rnd()%1500000;flash_tick(v,uhr);}
      static struct vm alt_;
      if(rnd()%2){if((e=flash_setup(v,fw)))ende(e,i);}else flash_end(v,true);rest=-1;
      if(brav&&gemeldet)ende("Fehlalarm",i);grow+=ergaenzt;
    }else{cuts++;still=true;}
    v->rom2=0;fs[0]->busy=false;kl.next=kl.cur=0;flash_recover();np=0;memcpy(alt,plt,sizeof plt);if(!sperre)continue;
    // Vergleich mit dem Stand bei der Sperre
    u8*d=plt+1048576;u32 en=vend(safe);if(memcmp(d,safe,VSTART))ende("Kopf",i);struct var*q,*r;bool setup=!pick(safe,en,G_GLOBAL,"PK");u32 o;
    bool vorher=still&&0;still=false;
    for(o=VSTART;(q=at(safe,o,en));o+=vsize(q))if(q->st==0x3F&&secret(q)&&!(setup&&q->attr&A_AUTH)){r=find(d,en,q);if(!r)ende("geschützte Variable fehlt",i);bool g=r->nd==q->nd&&r->attr==q->attr&&!memcmp((u8*)(r+1)+r->nn,(u8*)(q+1)+q->nn,q->nd);if(!g&&!(named(q,"dbx")&&grown(q,r)))ende("geschützte Variable verändert",i);}
    for(o=VSTART;(q=at(d,o,en));o+=vsize(q))if(q->st==0x3F||q->st==0x3E){if(secret(q)&&!find(safe,en,q)&&!setup)ende("geschützte Variable dazugekommen",i);if(find(d,en,q)!=q)ende("doppelt",i);}
    for(;o<en;o++)if(d[o]!=0xFF)ende("Rest nicht leer",i);if(memcmp(d+VLEN,fw+VLEN,NVLEN-VLEN))ende("Hilfsbereich",i);}
  printf("%ld Runden, %ld Stromausfälle, %ld Sperrlisten erweitert, kein Fehler\n",i,cuts,grow);return 0;}
