// Prüft fat.c und ntfs.c auf dem Entwicklungsrechner: findet Dateien in Abbildern, vergleicht ihren Inhalt und verträgt beliebig beschädigte Abbilder.
// gcc -g -O1 -fsanitize=address,undefined -fno-sanitize=alignment -I../src -o ntfs_fuzz ntfs_fuzz.c ../src/fat.c ../src/ntfs.c
// Aufruf: ntfs_fuzz <Abbild> liste | <Abbild> gleich <Name> <Vergleichsdatei> | <Abbild> kaputt <Startwert> <Anzahl>
#include "kv.h"
extern int printf(const char*,...),atoi(const char*),open(const char*,int,...),memfd_create(const char*,unsigned);extern long read(int,void*,u64),lseek(int,long,int);
extern void*mmap(void*,u64,int,int,int,long),*malloc(u64),*calloc(u64,u64);extern void exit(int);extern int vprintf(const char*,__builtin_va_list);
static u8*im;static u64 sz;static bool quiet;struct super store;static u64 reads;
bool blk_rw(struct blk*b,u64 l,u64 n,void*p,bool w){reads++;if(w){printf("SCHREIBZUGRIFF\n");exit(2);}if(b->rw&&b->kind==BK_FILE)return b->rw(b,l,n,p,w);if(l>=sz/512||n>sz/512-l)return false;memcpy(p,im+l*512,n*512);return true;}
static bool raw(struct blk*b,u64 l,u32 n,void*p,bool w){if(w||l+n>sz/512){printf("AUSSERHALB\n");exit(2);}memcpy(p,im+l*512,n*512);return true;}
void*palloc(int n){return calloc(n,4096);}
void kprintf(const char*f,...){if(quiet)return;__builtin_va_list a;__builtin_va_start(a,f);vprintf(f,a);__builtin_va_end(a);}
void kv_strlcpy(char*d,const char*s,size_t n){size_t l=strlen(s);if(n){size_t k=l<n-1?l:n-1;memcpy(d,s,k);d[k]=0;}}
static u64 rs;static u32 rnd(void){rs=rs*6364136223846793005ul+1442695040888963407ul;return rs>>33;}
int main(int c,char**v){int f=open(v[1],0);sz=lseek(f,0,2);im=mmap(0,sz,3,2,f,0);struct blk b;memset(&b,0,sizeof b);b.sectors=sz/512;b.ssize=512;b.maxsect=64;b.rw=raw;b.kind=BK_USB;struct blk*l[1]={&b};
  if(!strcmp(v[2],"kaputt")){quiet=true;u64 t=0,mx=0;int n=atoi(v[4]);
    // Orte, an denen Verwaltungsdaten liegen: Bootsektor, MFT-Einträge, Indexblöcke
    static u64 at[65536];int na=0;for(u64 o=0;o<sz&&na<65536;o+=512)if(!memcmp(im+o,"FILE",4)||!memcmp(im+o,"INDX",4)||!memcmp(im+o+3,"NTFS",4))at[na++]=o;
    for(int i=0;i<n;i++){rs=(u64)atoi(v[3])*1000003+i;static struct{u64 o;u8 v;}u[64];int k=1+rnd()%12;u64 base=at[rnd()%(rnd()%2?na:MIN(na,64))];
      for(int j=0;j<k;j++){if(rnd()%4==0)base=at[rnd()%na];u32 lim=im[base]=='I'?4096:rnd()%3?512:1024;u64 o=base+rnd()%lim;u[j].o=o;u[j].v=im[o];u32 r=rnd()%5;im[o]=r==0?0:r==1?0xFF:r==2?im[o]^(1<<rnd()%8):r==3?im[o]+1:rnd();}
      reads=0;fat_scan(l,1);for(int q=0;q<8;q++){struct blk*x=fat_found(q);if(!x)continue;t++;static u8 p[32768];u64 e=x->sectors;x->rw(x,0,64,p,false);if(e>64)x->rw(x,e-64,64,p,false);x->rw(x,e/2,64,p,false);}
      if(reads>mx)mx=reads;for(int j=k;j--;)im[u[j].o]=u[j].v;}
    printf("%d beschädigte Abbilder, %lu Funde, höchstens %lu Lesezugriffe\n",n,t,mx);return 0;}
  fat_scan(l,1);if(stick_note[0])printf("HINWEIS %s\n",stick_note);
  for(int i=0;i<8;i++){struct blk*x=fat_found(i);if(!x)continue;if(!strcmp(v[2],"liste"))printf("%s %lu %u\n",x->model,x->sectors,((struct{struct blk b;struct blk*par;u32 n;}*)x->priv)->n);
    else if(!strcmp(x->model,v[3])){static u8 p[32768];int g=open(v[4],0);u64 n=lseek(g,0,2)/2048*4;u8*z=mmap(0,n*512,1,2,g,0);if(n!=x->sectors){printf("LÄNGE %lu statt %lu\n",x->sectors,n);return 1;}
      for(u64 o=0;o<n;o+=64){u32 k=MIN(64ul,n-o);if(!x->rw(x,o,k,p,false)||memcmp(p,z+o*512,k*512)){printf("ABWEICHUNG bei %lu\n",o);return 1;}}printf("GLEICH\n");return 0;}}
  return strcmp(v[2],"liste")?1:0;}
