// Beschädigte und erfundene OVA-Dateien gegen ova.c und zip.c, übersetzt mit Speicherprüfung (ASan, UBSan). Aufruf über ova_fuzz.py
#include "kv.h"
int printf(const char*,...),puts(const char*);void*malloc(size_t),*calloc(size_t,size_t),*realloc(void*,size_t),*fopen(const char*,const char*);void free(void*),exit(int);size_t fread(void*,size_t,size_t,void*);int fclose(void*),atoi(const char*);
struct super store;struct ext storex;struct blk*store_blk=(void*)1;u64 store_lba;int ncpu=4;
static u8*D;static u64 Dn;static int made;static u64 nb;static u64 sum_;
void kprintf(const char*f,...){}u64 now_us(void){return 0;}u32 clock_sec(void){return 1700000000;}u64 frame_alloc(void){return (u64)calloc(1,FRAME);}void frame_free(u64 a){free((void*)a);}
u32 crc32(const void*d,size_t n){const u8*p=d;u32 c=~0u;while(n--){c^=*p++;for(int k=0;k<8;k++)c=c&1?0xEDB88320^(c>>1):c>>1;}return ~c;}
void sha256(const void*d,u64 n,u8 o[32]){memset(o,0,32);}
void strlcpy(char*d,const char*s,size_t n){size_t i=0;for(;i+1<n&&s[i];i++)d[i]=s[i];if(n)d[i]=0;}
bool blk_rw(struct blk*b,u64 l,u64 n,void*p,bool wr){return true;}
const char*bk_lock(int i){return 0;}void bk_export_end(bool ok){}int bk_vm(void){return 0;}
const char*bk_make(struct vmcfg*v,u64 d2,bool n2){if(made++){puts("zweimal angelegt");exit(1);}if(v->mem_mb<64||v->mem_mb>MAXMEM||v->mem_mb&1||v->name[31]||v->disk_sect%2048||d2%2048){puts("unmögliche VM");exit(1);}
  if((v->disk_sect+d2)*512>(256ul<<20))return "zu groß";store.vm[0]=*v;store.dsk[0].disk_sect=d2;nb=(v->disk_sect+255)/256+(d2+255)/256;D=calloc(nb+1,131072);return 0;}
bool bk_put(u64 p,const u8*b){if(!D||p>=nb){puts("Block außerhalb");exit(1);}memcpy(D+p*131072,b,131072);sum_++;return true;}
bool bk_get(u64 p,u8*b){if(!D||p>=nb){puts("Block außerhalb");exit(1);}memcpy(b,D+p*131072,131072);return true;}
static u64 s_=88172645463325252ul;static u64 r_(void){s_^=s_<<13;s_^=s_>>7;s_^=s_<<17;return s_>>5;}
static u8*rd(const char*f,u64*n){void*h=fopen(f,"rb");u8*b=malloc(64<<20);*n=fread(b,1,64<<20,h);fclose(h);return b;}
int main(int c,char**v){int runden=atoi(v[1]);s_+=atoi(v[2])*7919ul;u64 ok=0,weg=0;
  for(int f=3;f<c;f++){u64 n;u8*o=rd(v[f],&n);
    for(int k=0;k<runden;k++){u64 m=n;u8*b=malloc(n);memcpy(b,o,n);
      if(k){u64 kopf=MIN(n,12000ul);for(int j=1+r_()%4;j;j--){u64 p=r_()%8<6?r_()%kopf:r_()%n;switch(r_()%7){case 0:b[p]^=1<<r_()%8;break;case 1:b[p]=r_();break;case 2:for(int q=0;q<8&&p+q<n;q++)b[p+q]=0xFF;break;case 3:for(int q=0;q<8&&p+q<n;q++)b[p+q]=0;break;
          case 4:{u64 l=1+r_()%200,a=r_()%kopf;if(p+l<n&&a+l<n)memmove(b+p,b+a,l);break;}case 5:if(r_()%4==0)m=1+r_()%n;break;case 6:if(p<n)b[p]="<>\"'&/=:$"[r_()%9];break;}}
        for(u64 h=0;h+512<=MIN(m,1ul<<20);h+=512)if(!memcmp(b+h+257,"ustar",5)&&r_()%16){u32 s=0;for(int i=0;i<512;i++)s+=i>=148&&i<156?' ':b[h+i];for(int i=5;i>=0;i--){b[h+148+i]='0'+(s&7);s>>=3;}b[h+154]=0;b[h+155]=' ';}}      // Prüfsumme meist passend machen, sonst endet alles beim Kopf
      made=0;free(D);D=0;nb=0;memset(&store,0,sizeof store);ova_reset("test",r_()%4);const char*e=0;
      for(u64 p=0;p<m&&!e;){u64 l=r_()%5?1+r_()%16384:1+r_()%40;l=MIN(l,m-p);u8*t=malloc(l);memcpy(t,b+p,l);e=ova_data(t,l);free(t);p+=l;}
      if(!e)e=ova_end();if(!k&&e){printf("Original %s abgelehnt: %s\n",v[f],e);return 1;}if(e)weg++;else ok++;free(b);}
    free(o);}
  printf("%lu Dateien angenommen, %lu abgelehnt, %lu Blöcke geschrieben\n",ok,weg,sum_);return 0;}
