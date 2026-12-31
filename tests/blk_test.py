"""Zugriffe auf Datenträger mit 512- und 4096-Byte-Blöcken aus block.c gegen ein Modell: beliebige Lage und Länge, mit Prüfung aller Speichergrenzen.
Aufruf: blk_test.py [Zugriffe]   (Vorgabe 200000, braucht nur gcc)"""
import subprocess,sys
s=open('../src/block.c').read();teil=s[s.index('struct blk*blks[16]'):s.index('// Alle 30 Sekunden fragt der Host')]
open('/tmp/bt.c','w').write('''#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint8_t u8;typedef uint32_t u32;typedef uint64_t u64;
#define SECT 512
#define PAGE 4096
#define MIN(a,b) ({__typeof__(a) _a=(a);__typeof__(b) _b=(b);_a<_b?_a:_b;})
#define ALIGN_UP(x,a) (((x)+(a)-1)&~((__typeof__(x))(a)-1))
#define kprintf(...) ((void)0)
struct lock{int x;};static int held;static void lock(struct lock*l){if(l->x++)abort();held=1;}static void unlock(struct lock*l){if(--l->x)abort();held=0;}static bool trylock(struct lock*l){if(l->x)return false;lock(l);return true;}
enum{BK_DISK,BK_USB,BK_CD,BK_FILE};
struct blk{char model[41];const char*bus;u64 sectors;u32 ssize;bool(*rw)(struct blk*,u64,u32,void*,bool);bool(*flush)(struct blk*);void*priv;u32 maxsect;int port,kind;bool gone;};
static void*palloc(int n){return aligned_alloc(PAGE,n*PAGE);}
'''+teil+'''
#define N 4096
static u8 disk[N*512],mod[N*512];static u32 fail,rmw;
static bool rw(struct blk*b,u64 l,u32 n,void*d,bool w){u32 z=b->ssize/512;
  if(!held||!n||l%z||n%z||n>b->maxsect||l+n>N||((u64)d&4095)){printf("ungültiger Auftrag %lu+%u\\n",l,n);exit(1);}
  if(fail&&!--fail)return false;if(w)memcpy(disk+l*512,d,n*512);else memcpy(d,disk+l*512,n*512);return true;}
static bool fl(struct blk*b){return true;}
int main(int c,char**v){long R=atol(v[1]);srand(7);
  for(int z=1;z<=8;z*=8)for(int m=16;m<=256;m*=2){struct blk b={.model="t",.sectors=N,.ssize=512*z,.rw=rw,.flush=fl,.maxsect=m};
    for(int i=0;i<N*512;i++)disk[i]=mod[i]=rand();
    for(long r=0;r<R/10;r++){u32 l=rand()%N,n=1+rand()%(rand()%4?20:700);bool w=rand()&1;u8*p=malloc(n*512);
      if(l+n>N){if(blk_rw(&b,l,n,p,w)){puts("Zugriff hinter dem Ende");return 1;}free(p);continue;}
      if(rand()%50==0){fail=1+rand()%2;blk_rw(&b,l,n,p,false);fail=0;}
      if(w){for(u32 i=0;i<n*512;i+=8)*(u64*)(p+i)=rand()*0x100000001ul;memcpy(mod+l*512,p,n*512);if(!blk_rw(&b,l,n,p,true))return 1;}
      else if(!blk_rw(&b,l,n,p,false)||memcmp(p,mod+l*512,n*512)){printf("Lesen weicht ab: %u+%u\\n",l,n);return 1;}
      free(p);}
    if(memcmp(disk,mod,sizeof disk)){printf("Datenträger weicht ab (Block %u, höchstens %d)\\n",b.ssize,m);return 1;}
    printf("OK     Blöcke zu %u Byte, höchstens %d Sektoren je Auftrag\\n",b.ssize,m);}
  return 0;}
''')
subprocess.run('gcc -g -O1 -w -fsanitize=address,undefined -fno-sanitize-recover=all -o /tmp/bt /tmp/bt.c',shell=True,check=True)
r=subprocess.run(['/tmp/bt',(sys.argv+['200000'])[1]],env={'ASAN_OPTIONS':'detect_leaks=0'});print('Fehler:',int(r.returncode!=0));sys.exit(r.returncode!=0)
