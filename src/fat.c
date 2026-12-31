// ISO-Dateien auf normal formatierten USB-Sticks: FAT16, FAT32 und exFAT, nur lesend. NTFS liest ntfs.c.
// Jede gefundene Datei wird zu einem eigenen Laufwerk, dessen Blöcke auf die Bruchstücke der Datei zeigen.
#include "kv.h"
#define NF 8
#define NX 4096                                   // höchstens so viele Bruchstücke je Datei
struct fblk{struct blk b;struct blk*par;u32 n;struct frun*x;bool found;};
static struct fblk fb[NF];
struct fs{struct blk*b;u64 fat,data;u32 mul,spc,ncl,root;int kind;u64 rootat;u32 rootn;};   // kind: 16, 32 oder 64 (exFAT). Alle Angaben in 512-Byte-Sektoren
static u8 fbuf[4096] __attribute__((aligned(4096)));static struct blk*fbb;static u64 fbat;
static bool rd(struct blk*b,u64 l,u32 n,void*p){return blk_rw(b,l,n,p,false);}
static u32 next(struct fs*f,u32 c){               // nächster Cluster der Kette, 0 am Ende oder bei Fehlern
  u64 o=(u64)c*(f->kind==16?2:4),l=f->fat+(o/4096)*8;if(fbb!=f->b||fbat!=l){fbb=0;if(!rd(f->b,l,8,fbuf))return 0;fbb=f->b;fbat=l;}
  u32 v=f->kind==16?*(u16*)(fbuf+o%4096):*(u32*)(fbuf+o%4096);if(f->kind==32)v&=0x0FFFFFFF;return v>=2&&v<f->ncl+2?v:0;}
static bool vol(struct blk*b,u64 a,struct fs*f){
  static u8 s[512];if(a>=b->sectors||!rd(b,a,1,s)||s[510]!=0x55||s[511]!=0xAA)return false;memset(f,0,sizeof*f);f->b=b;
  if(!memcmp(s+3,"EXFAT   ",8)){if(s[108]<9||s[108]>12||s[109]>16)return false;f->mul=1u<<(s[108]-9);f->spc=f->mul<<s[109];
    f->fat=a+(u64)*(u32*)(s+80)*f->mul;f->data=a+(u64)*(u32*)(s+88)*f->mul;f->ncl=*(u32*)(s+92);f->root=*(u32*)(s+96);f->kind=64;return f->ncl>0;}
  u32 bps=s[11]|s[12]<<8,spc=s[13],rs=s[14]|s[15]<<8,nf=s[16],re=s[17]|s[18]<<8,tot=s[19]|s[20]<<8,fz=s[22]|s[23]<<8;
  if((bps!=512&&bps!=1024&&bps!=2048&&bps!=4096)||!spc||(spc&(spc-1))||!rs||!nf||nf>2)return false;if(!tot)tot=*(u32*)(s+32);bool big=!fz;if(big)fz=*(u32*)(s+36);
  u32 rsz=(re*32+bps-1)/bps,first=rs+nf*fz+rsz;if(!fz||tot<=first)return false;f->mul=bps/512;f->spc=spc*f->mul;f->ncl=(tot-first)/spc;
  f->fat=a+(u64)rs*f->mul;f->data=a+(u64)first*f->mul;if(f->ncl<4085)return false;f->kind=big?32:16;
  if(big)f->root=*(u32*)(s+44);else{f->rootat=a+(u64)(rs+nf*fz)*f->mul;f->rootn=rsz*f->mul;}return true;}
static u64 clus(struct fs*f,u32 c){return f->data+(u64)(c-2)*f->spc;}
// ---- Dateien
static bool f_rw(struct blk*b,u64 l,u32 n,void*d,bool w){struct fblk*f=b->priv;if(w||f->par->gone)return false;u8*p=d;     // läuft unter der Sperre von blk_rw
  for(u32 i=0;i<f->n&&n;i++){if(l>=f->x[i].len){l-=f->x[i].len;continue;}
    while(n&&l<f->x[i].len){u32 k=MIN((u64)MIN(n,f->par->maxsect),f->x[i].len-l);u64 at=f->x[i].at+l;if(at+k>f->par->sectors||!f->par->rw(f->par,at,k,p,false))return false;p+=k*512;n-=k;l+=k;}l=0;}
  return !n;}
static bool f_fl(struct blk*b){(void)b;return true;}
int fat_index(struct blk*b){for(int i=0;i<NF;i++)if(b==&fb[i].b)return i;return -1;}
struct blk*fat_blk(int i){return i>=0&&i<NF?&fb[i].b:0;}
static bool inuse(int i){for(int k=0;k<MAXISO;k++)if(store.iso[k].used&&store.iso[k].dev==17+i)return true;return false;}
struct fblk*file_new(struct frun**x){               // freier Platz für eine gefundene Datei, x: Liste ihrer Bruchstücke
  int i=0;while(i<NF&&(fb[i].found||inuse(i)))i++;if(i==NF)return 0;struct fblk*q=&fb[i];if(!q->x)q->x=palloc(NX*16/PAGE);*x=q->x;return q;}
void file_done(struct fblk*q,struct blk*par,const char*nm,u32 n,u64 size){
  if(size<40960)return;q->n=n;memset(&q->b,0,sizeof q->b);strlcpy(q->b.model,nm,sizeof q->b.model);q->b.bus="Datei";q->b.kind=BK_FILE;q->b.sectors=size/512&~3ul;q->b.ssize=512;q->b.maxsect=64;q->b.rw=f_rw;q->b.flush=f_fl;q->b.priv=q;q->par=par;q->found=true;}
static void add(struct fs*f,const char*nm,u32 c,u64 size,bool flat){
  struct frun*x;if(c<2||c>=f->ncl+2)return;struct fblk*q=file_new(&x);if(!q)return;
  u64 need=(size+511)/512;q->n=0;
  if(flat){q->x[0].at=clus(f,c);q->x[0].len=need;q->n=1;need=0;}
  while(need&&c){u64 at=clus(f,c),k=MIN(need,(u64)f->spc);if(q->n&&q->x[q->n-1].at+q->x[q->n-1].len==at)q->x[q->n-1].len+=k;
    else{if(q->n==NX){kprintf("%s ist auf dem Stick zu stark zerstückelt. Bitte die Datei neu auf einen leeren Stick kopieren.\n",nm);return;}q->x[q->n].at=at;q->x[q->n++].len=k;}need-=k;c=next(f,c);}
  if(!need)file_done(q,f->b,nm,q->n,size);}
// ---- Verzeichnisse: der Reihe nach, bis zu drei Ebenen tief
static struct{u32 c;u8 lvl;bool flat;u32 max;}dq[64];static int nd;
bool isiso(const char*n){size_t l=strlen(n);if(l<5)return false;n+=l-4;return n[0]=='.'&&(n[1]|32)=='i'&&(n[2]|32)=='s'&&(n[3]|32)=='o';}
static void entry(struct fs*f,const char*full,const char*nm,bool dir,u32 c,u64 size,bool flat,int lvl){
  if(dir){if(nm[0]!='.'&&nm[0]!='$'&&strcmp(nm,"System Volume Information")&&lvl<3&&nd<64&&c>=2){dq[nd].c=c;dq[nd].flat=flat;dq[nd].max=flat?(size/512+f->spc-1)/f->spc:65536;dq[nd++].lvl=lvl+1;}}
  else if(isiso(full))add(f,nm,c,size,flat);}
void utf_name(char*o,const u16*w,int n){       // UTF-16 nach UTF-8, alles jenseits von Latin-1 wird zu _
  int k=0;for(int i=0;i<n&&w[i]&&k<253;i++)if(w[i]>=0xA1&&w[i]<=0xFF){o[k++]=0xC0|w[i]>>6;o[k++]=0x80|(w[i]&63);}else o[k++]=w[i]<32||w[i]>126?'_':w[i];o[k]=0;}
void shorten(char*o,const char*s){          // höchstens 39 Bytes, die Endung bleibt sichtbar
  size_t l=strlen(s),k=32;if(l<40){strlcpy(o,s,41);return;}while((s[k]&0xC0)==0x80)k--;memcpy(o,s,k);memcpy(o+k,"...",3);strlcpy(o+k+3,s+l-4,5);}
static struct{u16 w[260];int n;bool lfn;u8 sum;int left;bool dir,flat;u32 c;u64 size;int len;}ds;   // Zwischenstand beim Lesen eines Verzeichnisses
static bool dent(struct fs*f,const u8*e,int lvl){  // ein Eintrag, falsch am Ende des Verzeichnisses
  char full[256],nm[41];if(!e[0])return false;
  if(f->kind==64){
    if(e[0]==0x85){memset(&ds,0,sizeof ds);ds.left=e[1];ds.dir=e[4]>>4&1;}
    else if(ds.left){ds.left--;if(e[0]==0xC0){ds.flat=e[1]>>1&1;ds.len=e[3];ds.c=*(u32*)(e+20);ds.size=*(u64*)(e+24);}
      else if(e[0]==0xC1&&ds.n+15<=260){memcpy(ds.w+ds.n,e+2,30);ds.n+=15;}
      if(!ds.left&&ds.len){utf_name(full,ds.w,MIN(ds.len,ds.n));shorten(nm,full);entry(f,full,nm,ds.dir,ds.c,ds.size,ds.flat,lvl);}}
    return true;}
  if(e[0]==0xE5){ds.lfn=false;return true;}
  if(e[11]==0x0F){int q=e[0]&31;if(e[0]&0x40){memset(&ds,0,sizeof ds);ds.lfn=true;ds.sum=e[13];ds.n=q*13;}if(!ds.lfn||!q||q>20||e[13]!=ds.sum){ds.lfn=false;return true;}
    u16*w=ds.w+(q-1)*13;memcpy(w,e+1,10);memcpy(w+5,e+14,12);memcpy(w+11,e+28,4);return true;}
  if(e[11]&8){ds.lfn=false;return true;}
  u8 s=0;for(int i=0;i<11;i++)s=(s>>1|s<<7)+e[i];
  if(ds.lfn&&s==ds.sum)utf_name(full,ds.w,ds.n);else{int k=0;for(int i=0;i<8&&e[i]!=' ';i++)full[k++]=e[i];if(e[8]!=' '){full[k++]='.';for(int i=8;i<11&&e[i]!=' ';i++)full[k++]=e[i];}full[k]=0;for(int i=0;i<k;i++)if(full[i]<32||full[i]>126)full[i]='_';}
  ds.lfn=false;shorten(nm,full);entry(f,full,nm,e[11]>>4&1,(f->kind==32?(u32)(*(u16*)(e+20))<<16:0)|*(u16*)(e+26),*(u32*)(e+28),false,lvl);return true;}
static bool dsect(struct fs*f,u64 at,u32 n,int lvl){static u8 s[4096];for(u32 i=0;i<n;i+=8){u32 k=MIN(8u,n-i);if(!rd(f->b,at+i,k,s))return false;for(u32 j=0;j<k*16;j++)if(!dent(f,s+j*32,lvl))return false;}return true;}
static void walk(struct fs*f){
  nd=0;memset(&ds,0,sizeof ds);if(f->kind==16)dsect(f,f->rootat,f->rootn,0);else{dq[0].c=f->root;dq[0].lvl=0;dq[0].flat=false;dq[0].max=65536;nd=1;}
  for(int i=0;i<nd;i++){memset(&ds,0,sizeof ds);u32 c=dq[i].c;for(u32 k=0;k<dq[i].max&&c>=2&&c<f->ncl+2;k++){if(!dsect(f,clus(f,c),f->spc,dq[i].lvl))break;c=dq[i].flat?c+1:next(f,c);}}}
static bool part(struct blk*b,u64 a){struct fs f;if(vol(b,a,&f)){walk(&f);return true;}return ntfs_scan(b,a);}
void fat_scan(struct blk*const*list,int n){        // alle Laufwerke durchsuchen, danach stehen die Funde in fat_found()
  static u8 m[512],g[16384];fbb=0;stick_note[0]=0;for(int i=0;i<NF;i++)fb[i].found=false;
  for(int d=0;d<n;d++){struct blk*b=list[d];if(b->gone||!b->sectors)continue;if(part(b,0))continue;
    if(!rd(b,0,1,m)||m[510]!=0x55||m[511]!=0xAA)continue;bool gpt=false;
    for(int i=0;i<4;i++){u8*p=m+446+i*16;if(p[4]==0xEE)gpt=true;else if(p[4])part(b,(u64)*(u32*)(p+8)*(b->ssize/512));}
    u32 k=b->ssize/512;if(gpt&&rd(b,k,1,m)&&!memcmp(m,"EFI PART",8)&&*(u32*)(m+84)==128&&rd(b,*(u64*)(m+72)*k,32,g))for(int i=0;i<128;i++)if(*(u64*)(g+i*128))part(b,*(u64*)(g+i*128+32)*k);}}
struct blk*fat_found(int i){return i>=0&&i<NF&&fb[i].found?&fb[i].b:0;}
