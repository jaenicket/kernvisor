// ISO-Dateien auf Sticks mit NTFS, nur lesend. Eigener Aufbau nach der öffentlich dokumentierten Struktur: Jede Datei hat einen Eintrag in der MFT,
// Verzeichnisse sind Listen in ihrem Eintrag und in Indexblöcken. Alles, was der Stick liefert, gilt als unzuverlässig und wird auf Grenzen geprüft.
#include "kv.h"
#define NX 4096
#define U16(p) (*(const u16*)(p))
#define U32(p) (*(const u32*)(p))
#define U64(p) (*(const u64*)(p))
struct list{struct frun*x;u32 n;u64 vcn,size,init;u16 fl;bool any;};          // Lage eines Inhalts auf dem Stick in 512-Byte-Sektoren, vcn: so viele Cluster sind bekannt
static struct{struct blk*b;u64 a,ncl;u32 spc,rs;}v;                           // spc: Sektoren je Cluster, rs: Bytes je MFT-Eintrag
static struct list mft,ext;
char stick_note[100];                                                         // letzter Hinweis für die Seite mit den ISO-Abbildern
static u8 cb[4096] __attribute__((aligned(4096)));static u64 cat;static bool cok;
static bool by(u64 s,u32 o,u32 n,u8*p){                                        // n Bytes ab Sektor s und Byte o, in Blöcken von 4 KiB gelesen
  while(n){s+=o/512;o%=512;u64 l=s&~7ul;u32 q=(s-l)*512+o,k=MIN(n,4096-q);if(s>=v.b->sectors)return false;
    if(!cok||cat!=l){cok=false;if(!blk_rw(v.b,l,MIN((u64)8,v.b->sectors-l),cb,false))return false;cok=true;cat=l;}
    memcpy(p,cb+q,k);p+=k;n-=k;o+=k;}
  return true;}
static bool stream(struct list*l,u64 off,u32 n,u8*p){                          // n Bytes ab off aus einem Inhalt
  for(u32 i=0;i<l->n&&n;i++){u64 z=l->x[i].len*512;if(off>=z){off-=z;continue;}u32 k=MIN((u64)n,z-off);if(!by(l->x[i].at+off/512,off%512,k,p))return false;p+=k;n-=k;off=0;}
  return !n;}
static bool fix(u8*r,u32 z,const char*sig){                                    // Schutzwerte am Ende jedes Sektors prüfen und zurücktauschen
  u32 o=U16(r+4),c=U16(r+6);if(memcmp(r,sig,4)||c!=z/512+1||o&1||o<40||o+c*2>510)return false;
  for(u32 i=1;i<c;i++){u8*e=r+i*512-2;if(U16(e)!=U16(r+o))return false;memcpy(e,r+o+i*2,2);}return true;}
#define ALONE ~0ul
static bool record(u64 ref,u8*r,u64 base){                                     // Eintrag lesen, der die Fortsetzung von base ist, oder mit ALONE ein eigenständiger
  u64 no=ref&0xFFFFFFFFFFFF;if(no>>32||!stream(&mft,no*v.rs,v.rs,r)||!fix(r,v.rs,"FILE"))return false;
  if(!(U16(r+22)&1)||(ref>>48&&U16(r+16)!=ref>>48))return false;u64 b=U64(r+32);return base==ALONE?!b:b&&(b&0xFFFFFFFFFFFF)==base;}
static const u8*attr(const u8*r,u32 ty,bool i30,u64 vcn){                      // Eigenschaft eines Eintrags mit geprüften Grenzen. vcn ~0: jede
  static const u8 nm[8]={'$',0,'I',0,'3',0,'0',0};u32 o=U16(r+20);
  while(o+24<=v.rs&&!(o&7)){const u8*a=r+o;u32 t=U32(a),l=U32(a+4);if(t==~0u||l<24||l>v.rs-o)return 0;o+=l;
    if(t!=ty)continue;if(i30?a[9]!=4||U16(a+10)+8u>l||memcmp(a+U16(a+10),nm,8):a[9])continue;
    if(!a[8]){if(U16(a+20)+(u64)U32(a+16)>l||(vcn&&vcn!=~0ul))return 0;return a;}
    if(l<64||U16(a+32)>=l||(vcn!=~0ul&&U64(a+16)!=vcn))continue;return a;}
  return 0;}
static bool runs(const u8*a,struct list*l){                                    // Bruchstücke anhängen. Löcher (sparse) gelten als Fehler
  if(U64(a+16)!=l->vcn)return false;if(!l->vcn){l->size=U64(a+48);l->init=U64(a+56);l->fl=U16(a+12);l->any=true;}
  const u8*p=a+U16(a+32),*e=a+U32(a+4);i64 lcn=0;
  while(p<e&&*p){u32 n=*p&15,m=*p>>4;p++;if(!n||n>8||!m||m>8||p+n+m>e)return false;u64 len=0;for(u32 i=0;i<n;i++)len|=(u64)p[i]<<i*8;
    i64 d=(signed char)p[n+m-1]<0?-1:0;for(u32 i=m;i--;)d=(i64)((u64)d<<8|p[n+i]);p+=n+m;lcn+=d;
    if(!len||len>v.ncl||lcn<0||(u64)lcn>v.ncl-len)return false;u64 at=v.a+(u64)lcn*v.spc;l->vcn+=len;len*=v.spc;
    if(l->n&&l->x[l->n-1].at+l->x[l->n-1].len==at)l->x[l->n-1].len+=len;else{if(l->n==NX){l->fl|=1<<8;return false;}l->x[l->n].at=at;l->x[l->n++].len=len;}}
  return p<e;}
// Sucht eine Eigenschaft im Eintrag ref, auch wenn sie über mehrere Einträge verteilt ist. Kleine Inhalte kommen nach out (Rückgabe: ihre Länge),
// ausgelagerte als Liste nach l (Rückgabe 0). -1: gibt es nicht oder nicht lesbar
static int find(u64 ref,u32 ty,bool i30,struct list*l,u8*out,u32 max){
  static u8 r[4096],r2[4096],al[32768];struct frun*x=l->x;memset(l,0,sizeof*l);l->x=x;
  if(!record(ref,r,ALONE))return -1;const u8*a=attr(r,0x20,false,~0ul);u64 no=ref&0xFFFFFFFFFFFF;
  if(!a){a=attr(r,ty,i30,0);if(!a)return -1;if(a[8])return runs(a,l)?0:-1;u32 n=MIN(U32(a+16),max);memcpy(out,a+U16(a+20),n);return n;}
  u32 n;if(!a[8]){n=MIN(U32(a+16),(u32)sizeof al);memcpy(al,a+U16(a+20),n);}
  else{memset(&ext.n,0,sizeof ext-sizeof ext.x);if(!runs(a,&ext)||ext.size>sizeof al||!stream(&ext,0,ext.size,al))return -1;n=ext.size;}
  for(u32 o=0;o+26<=n;){const u8*e=al+o;u32 k=U16(e+4);if(k<26||k>n-o)return -1;o+=k;if(U32(e)!=ty||(e[6]!=0)!=i30)continue;
    u64 m=U64(e+16),w=U64(e+8);if((m&0xFFFFFFFFFFFF)!=no){if(!record(m,r2,no))return -1;}
    a=attr((m&0xFFFFFFFFFFFF)!=no?r2:r,ty,i30,w);if(!a){if(i30&&!l->any)continue;return -1;}
    if(a[8]){if(!runs(a,l))return -1;}else{u32 q=MIN(U32(a+16),max);memcpy(out,a+U16(a+20),q);return q;}}
  return l->any?0:-1;}
static struct{u64 ref;u8 lvl;}dq[64];static struct{u64 ref;char nm[41];}fq[32];static int nd,nq;
static void entries(const u8*h,u32 max,int lvl){                               // Einträge eines Verzeichnisses, h: Kopf der Liste
  if(max<16)return;u32 o=U32(h),e=MIN(U32(h+4),max);
  while(o<=e&&e-o>=16){const u8*p=h+o;u32 l=U16(p+8),k=U16(p+10);if(l<16||l&7||l>e-o||U16(p+12)&2)return;o+=l;
    if(k<68||16+k>l)continue;const u8*f=p+16;u32 fl=U32(f+56);if(f[65]==2||66+f[64]*2u>k||fl&0x400)continue;      // kurze DOS-Namen und Verweise auslassen
    char full[256],nm[41];static u16 w[256];memcpy(w,f+66,f[64]*2);utf_name(full,w,f[64]);shorten(nm,full);
    if(fl>>28&1){if(full[0]!='.'&&full[0]!='$'&&strcmp(full,"System Volume Information")&&lvl<3&&nd<64){dq[nd].ref=U64(p);dq[nd++].lvl=lvl+1;}}
    else if(isiso(full)&&nq<32){fq[nq].ref=U64(p);strlcpy(fq[nq++].nm,nm,41);}}}
static void dir(u64 ref,int lvl){static u8 r[4096],bm[8192],ib[16384];static struct list l,q;if(!l.x){l.x=palloc(NX*16/PAGE);q.x=palloc(NX*16/PAGE);}
  int n=find(ref,0x90,true,&l,r,sizeof r);if(n<32)return;u32 z=U32(r+8);bool more=r[28]&1;entries(r+16,n-16,lvl);
  if(!more||z<512||z>sizeof ib||z&(z-1))return;int m=find(ref,0xB0,true,&q,bm,sizeof bm);if(m<0)return;if(!m){m=MIN(q.size,(u64)sizeof bm);if(!stream(&q,0,m,bm))return;}
  if(find(ref,0xA0,true,&l,r,0))return;u64 cnt=MIN(l.size/z,(u64)m*8);
  for(u32 i=0;i<cnt;i++)if(bm[i/8]>>i%8&1&&stream(&l,(u64)i*z,z,ib)&&fix(ib,z,"INDX"))entries(ib+24,z-24,lvl);}
bool ntfs_scan(struct blk*b,u64 a){                                           // falsch, wenn dort kein NTFS liegt
  static u8 s[512];if(a>=b->sectors||!blk_rw(b,a,1,s,false)||s[510]!=0x55||s[511]!=0xAA)return false;
  if(!memcmp(s+3,"-FVE-FS-",8)){snprintf(stick_note,sizeof stick_note,"Ein Stick ist mit BitLocker verschlüsselt und lässt sich so nicht lesen.");kprintf("%s\n",stick_note);return true;}
  if(memcmp(s+3,"NTFS    ",8))return false;
  u32 bps=U16(s+11),spc=s[13]>0x80?1u<<MIN(256-s[13],31):s[13];signed char c=s[64];if((bps!=512&&bps!=1024&&bps!=2048&&bps!=4096)||!spc||spc&(spc-1)||(u64)spc*bps>2u<<20)return true;
  v.b=b;v.a=a;v.spc=spc*(bps/512);v.ncl=U64(s+40)/spc;v.rs=c>0?MIN((u64)c*spc*bps,65536ul):1u<<MIN(-c,31);cok=false;
  if((v.rs!=1024&&v.rs!=2048&&v.rs!=4096)||v.ncl>(b->sectors-a)/v.spc+1||U64(s+48)>=v.ncl)return true;
  if(!mft.x){mft.x=palloc(NX*16/PAGE);ext.x=palloc(NX*16/PAGE);}
  // Die MFT beschreibt sich selbst: Mit ihrem Anfang lässt sich ihr erster Eintrag lesen, mit ihm der Rest
  static struct list t;if(!t.x)t.x=palloc(NX*16/PAGE);struct frun*x=mft.x;memset(&mft,0,sizeof mft);mft.x=x;mft.n=1;x[0].at=a+U64(s+48)*v.spc;x[0].len=MAX((u64)v.spc,(u64)v.rs/512);
  static u8 r[4096];if(!record(0,r,ALONE))return true;const u8*d=attr(r,0x80,false,0);
  if(d&&d[8]){memset(&t.n,0,sizeof t-sizeof t.x);if(!runs(d,&t))return true;memcpy(mft.x,t.x,t.n*sizeof*t.x);mft.n=t.n;}else return true;
  if(attr(r,0x20,false,~0ul)){u64 had=t.vcn;int k;                    // stark zerstückelte MFT: Jeder gelesene Teil erschließt den nächsten
    while((k=find(0,0x80,false,&t,r,0)),t.vcn>had){had=t.vcn;memcpy(mft.x,t.x,t.n*sizeof*t.x);mft.n=t.n;}
    if(k)kprintf("NTFS: Das Dateiverzeichnis des Sticks ist nur teilweise lesbar.\n");}
  nd=1;nq=0;dq[0].ref=5;dq[0].lvl=0;for(int i=0;i<nd;i++)dir(dq[i].ref,dq[i].lvl);
  for(int i=0;i<nq;i++){static struct list l;struct fblk*f=file_new(&l.x);if(!f)break;static u8 sm[8];const char*w=0;
    int k=find(fq[i].ref,0x80,false,&l,sm,0);if(k>0)continue;
    if(l.fl&0x4000)w="verschlüsselt";else if(l.fl&0xFF)w="komprimiert";else if(l.fl&1<<8)w="zu stark zerstückelt";else if(l.fl&0x8000)w="mit Lücken gespeichert";
    else if(k<0||l.size>l.vcn*v.spc*512)w="nur teilweise lesbar";else if(l.init<l.size)w="nicht fertig kopiert";
    if(w){snprintf(stick_note,sizeof stick_note,"%s übersprungen: %s",fq[i].nm,w);kprintf("%s. Bitte die Datei neu auf den Stick kopieren.\n",stick_note);continue;}
    file_done(f,b,fq[i].nm,l.n,l.size);}
  return true;}
