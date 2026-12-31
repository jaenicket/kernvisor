// GPT, Datenspeicher und Installation
#include "kv.h"
struct super store;struct ext storex;struct blk*store_blk;u64 store_lba;static u64 store_len;
static const u8 G_BIOS[16]="Hah!IdontNeedEFI";
static const u8 G_ESP[16]={0x28,0x73,0x2A,0xC1,0x1F,0xF8,0xD2,0x11,0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B};
static const u8 G_KV[16]={0x4B,0x65,0x72,0x6E,0x56,0x69,0x73,0x4F,0x92,0x10,0x4B,0x56,0x44,0x53,0x30,0x31};
struct gpth{char sig[8];u32 rev,hsz,crc,rsv;u64 me,alt,first,last;u8 disk[16];u64 ents;u32 n,esz,ecrc;}PACKED;
struct gpte{u8 type[16],uid[16];u64 a,b,attr;u16 name[36];}PACKED;
static u8 ebuf[16384],sec[1024];

#define V1SIZE 1056                              // Größe des Verwaltungsblocks in Version 0.1
#define V2SIZE 1568                              // ... in Version 0.2 und 0.3
#define V3SIZE 1636
#define V6SIZE __builtin_offsetof(struct super,vnet)   // ... bis Version 0.8
#define V7SIZE __builtin_offsetof(struct super,nv)     // ... in Version 0.9
#define V8SIZE __builtin_offsetof(struct super,res)    // ... bis Version 0.13
#define V9SIZE __builtin_offsetof(struct super,dsk)    // ... in Version 0.14
#define V10SIZE __builtin_offsetof(struct super,sus)   // ... in Version 0.15
#define V11SIZE __builtin_offsetof(struct super,plan)  // ... in Version 0.16
#define V12SIZE __builtin_offsetof(struct super,time)  // ... in Version 0.17
#define SB 4096                                  // Platz je Kopie
static u32 scrc(struct super*s){u32 o=s->crc;s->crc=0;u32 c=crc32(s,s->version<2?V1SIZE:s->version<3?V2SIZE:s->version<4?V3SIZE:s->version<7?V6SIZE:s->version<8?V7SIZE:s->version<9?V8SIZE:s->version<10?V9SIZE:s->version<11?V10SIZE:s->version<12?V11SIZE:s->version<13?V12SIZE:sizeof*s);s->crc=o;return c;}
bool store_save(void){
  if(!store_blk)return true;                       // Probebetrieb: nur im Arbeitsspeicher
  static u8 b[SB];memset(b,0,sizeof b);store.serialno++;static struct super t;memcpy(&t,&store,sizeof t);
  for(int i=0;i<MAXISO;i++)if(t.iso[i].used>1)memset(&t.iso[i],0,sizeof t.iso[i]);   // halb übertragene ISOs nicht festhalten
  t.crc=scrc(&t);memcpy(b,&t,sizeof t);
  _Static_assert(sizeof(struct super)<=SB&&__builtin_offsetof(struct super,net.key)==V3SIZE,"super");
  // zwei Kopien nacheinander: ein Stromausfall trifft höchstens eine
  return blk_rw(store_blk,store_lba+(store.serialno&1)*8,SB/512,b,true)&&blk_flush(store_blk)
       &&blk_rw(store_blk,store_lba+(~store.serialno&1)*8,SB/512,b,true)&&blk_flush(store_blk);}
// Zweiter Verwaltungsblock: zwei Kopien ab Sektor 16 und 24. Ältere Versionen beachten ihn nicht. Reste einer früheren Installation erkennt die Kennung der Partition
#define X0 16
_Static_assert(sizeof(struct ext)<=SB,"ext");static u8 xb[2][SB] __attribute__((aligned(8)));static u8 part[16];
static u32 xcrc(u8*b){struct ext*e=(void*)b;u32 o=e->crc;e->crc=0;u32 c=crc32(b,SB);e->crc=o;return c;}
bool storex_save(void){
  if(!store_blk)return true;
  storex.serialno++;memcpy(storex.magic,"KVEXTRA1",8);u8*b=xb[0];memset(b,0,SB);memcpy(b,&storex,sizeof storex);((struct ext*)b)->crc=xcrc(b);
  for(int i=0;i<2;i++)if(!blk_rw(store_blk,store_lba+X0+((storex.serialno+i)&1)*8,SB/512,b,true)||!blk_flush(store_blk))return false;
  return true;}
static void storex_load(struct blk*b,u64 a){int best=-1;
  for(int j=0;j<2;j++){struct ext*e=(void*)xb[j];
    if(blk_rw(b,a+X0+j*8,SB/512,xb[j],false)&&!memcmp(e->magic,"KVEXTRA1",8)&&e->crc==xcrc(xb[j])&&!memcmp(e->part,part,16)&&(best<0||e->serialno>((struct ext*)xb[best])->serialno))best=j;}
  memset(&storex,0,sizeof storex);if(best>=0)memcpy(&storex,xb[best],sizeof storex);memcpy(storex.part,part,16);}
static u64 kv_part(struct blk*b){                  // Anfang der KernVisor-Datenpartition oder 0
  if((b->ssize!=512&&b->ssize!=4096)||b->gone||(b->kind!=BK_DISK&&!(b->kind==BK_USB&&strstr(boot.cmdline,"usbstore"))))return 0;      // usbstore: nur für Tests in Emulatoren ohne AHCI
  u32 z=b->ssize/512;                              // die Partitionstabelle zählt in Blöcken des Datenträgers
  for(int c=0;c<2;c++){struct gpth*g=(void*)sec;
    if(!blk_rw(b,c?b->sectors-z:z,1,sec,false)||memcmp(g->sig,"EFI PART",8)||g->esz!=128||g->n>128)continue;
    u32 cr=g->crc;g->crc=0;if(g->hsz>512||crc32(sec,g->hsz)!=cr)continue;
    if(!blk_rw(b,g->ents*z,32,ebuf,false)||crc32(ebuf,g->n*128)!=g->ecrc)continue;
    struct gpte*e=(void*)ebuf;for(u32 k=0;k<g->n;k++)if(!memcmp(e[k].type,G_KV,16)){memcpy(part,e[k].uid,16);return e[k].a*z;}return 0;}
  return 0;}
static int best_copy(struct blk*b,u64 a,u8 t[2][SB]){int best=-1;
  for(int j=0;j<2;j++){struct super*s=(void*)t[j];
    if(blk_rw(b,a+j*8,SB/512,t[j],false)&&!memcmp(s->magic,"KVSTORE1",8)&&s->version&&s->version<=14&&s->crc==scrc(s)&&(best<0||s->serialno>((struct super*)t[best])->serialno))best=j;}
  return best;}
static u8 cp[2][SB] __attribute__((aligned(8)));
bool store_stale(struct blk*b){u64 a=kv_part(b);return a&&mir_stale(b,a,part);}
struct blk*store_partner(struct blk*b){u64 a=kv_part(b);return a?mir_partner(b,a,part):0;}
static bool same(struct blk*x,struct blk*y,u64 a){static u8 c[2][SECT];u32 k=__builtin_offsetof(struct super,serialno);return blk_rw(x,a,1,c[0],false)&&blk_rw(y,a,1,c[1],false)&&!memcmp(c[0]+k,c[1]+k,4);}   // eine ältere Version hat vielleicht nur auf einen geschrieben
bool store_present(struct blk*b){u64 a=kv_part(b);return a==IMG_SECTORS&&best_copy(b,a,cp)>=0;}
static void new_mac(u8*m){rnd_bytes(m,6);m[0]=2;m[1]=0x4B;m[2]=0x56;}
bool store_find(void){
  int w=-1,wg=0;u8 id[16];                           // von einem Spiegel gilt der Datenträger mit dem neuesten Stand
  for(int i=0;i<nblks;i++){u64 a=kv_part(blks[i]);if(!a||best_copy(blks[i],a,cp)<0)continue;int g=mir_gen(blks[i],a,part);
    if(g<0){kprintf("%s: enthält eine unfertige Kopie des Datenspeichers und bleibt unbenutzt\n",blks[i]->model);continue;}
    if(w<0||(g>wg&&!memcmp(id,part,16))){w=i;wg=g;memcpy(id,part,16);}}
  if(w>=0){int i=w;u64 a=kv_part(blks[i]);int best=best_copy(blks[i],a,cp);
    struct super*s=(void*)cp[best];
    memcpy(&store,s,sizeof store);if(store.version<2){memset((u8*)&store+V1SIZE,0,sizeof store-V1SIZE);store.version=2;}
    if(store.version<3){memset((u8*)&store+V2SIZE,0,sizeof store-V2SIZE);store.version=3;for(int k=0;k<MAXVM;k++){memset(store.vm[k].mac,0,8);if(store.vm[k].used)new_mac(store.vm[k].mac);}}
    if(store.version<4){memset((u8*)&store+V3SIZE,0,sizeof store-V3SIZE);store.version=4;}
    store_blk=mir_open(blks[i],a,store.sectors,part,same);store_lba=a;store_len=store.sectors;if(store.version<7){memset((u8*)&store+V6SIZE,0,sizeof store-V6SIZE);for(int k=0;k<MAXVM;k++)store.vm[k].net=0;}
    if(store.version<8)memset(store.nv,0,sizeof store.nv);if(store.version<9)memset((u8*)&store+V8SIZE,0,sizeof store-V8SIZE);if(store.version<10)memset((u8*)&store+V9SIZE,0,sizeof store-V9SIZE);if(store.version<11)memset(store.sus,0,sizeof store.sus);if(store.version<12)memset(store.plan,0,sizeof store.plan);if(store.version<13)memset(&store.time,0,sizeof store.time);
    bool old=store.version<5;store.version=14;for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&store.vm[k].prep==PREP_IMPORT){memset(&store.vm[k],0,sizeof store.vm[k]);store.nv[k]=0;kprintf("VM %d: unvollständige Wiederherstellung entfernt\n",k+1);}   // Stromausfall während der Übertragung
    for(int k=0;k<MAXVM;k++)if(!store.vm[k].used){memset(&store.plan[k],0,sizeof store.plan[k]);memset(&store.dsk[k],0,sizeof store.dsk[k]);memset(&store.nic2[k],0,sizeof store.nic2[k]);for(int u=0;u<MAXUSER;u++)store.user[u].vms&=~(1u<<k);}
    for(int k=0;k<MAXVM;k++){struct susp*u=&store.sus[k];if(!store.vm[k].used||!u->ok||u->at+(u64)u->len>store.sectors/2048)memset(u,0,sizeof*u);}      // auch halb gespeicherte Zustände verfallen
    storex_load(store_blk,a);snap_load(old);return true;}
  return false;}
static struct{bool on,mv;u64 at,n,pos;}gj[MAXDSK];    // laufende Vergrößerungen. mv: Umzug an eine andere Stelle, sonst wächst die Festplatte an Ort und Stelle
static u64 taken(u64 at,u64 n){                     // Ende eines Bereichs, der [at,at+n) belegt, oder 0
  u64 ba=bk_area(at,n);if(ba)return ba;
  for(int i=0;i<MAXDSK;i++){struct vmcfg*v=dcfg(i);
    if(v->used&&v->disk_sect&&at<v->disk_start+v->disk_sect&&at+n>v->disk_start)return ALIGN_UP(v->disk_start+v->disk_sect,2048);
    if(gj[i].on&&at<gj[i].at+gj[i].n&&at+n>gj[i].at)return ALIGN_UP(gj[i].at+gj[i].n,2048);}
  for(int i=0;i<MAXVM;i++){u64 z=(u64)store.nv[i]*2048;if(z&&at<z+2048&&at+n>z)return z+2048;struct susp*u=&store.sus[i];if(u->len&&at<(u->at+(u64)u->len)*2048&&at+n>u->at*2048ul)return (u->at+(u64)u->len)*2048;}
  for(int i=0;i<MAXISO;i++){struct isocfg*v=&store.iso[i];if(v->used&&at<v->start+v->sect&&at+n>v->start)return ALIGN_UP(v->start+v->sect,2048);}
  for(int i=0;i<MAXSNAP;i++){struct snap*v=&snaps[i];if(v->used&&at<v->start+v->sect&&at+n>v->start)return ALIGN_UP(v->start+v->sect,2048);}
  return 0;}
bool store_alloc(u64 n,u64*start){u64 at=STORE_DATA,e;while((e=taken(at,n)))at=e;if(at+n>store_len)return false;*start=at;return true;}
bool store_used(u64 at){return at<STORE_DATA||taken(at,2048);}
u64 store_free_sectors(void){u64 u=STORE_DATA+bk_room();for(int i=0;i<MAXDSK;i++){struct vmcfg*c=dcfg(i);if(c->used)u+=ALIGN_UP(c->disk_sect,2048);if(i<MAXVM)u+=(store.nv[i]?2048:0)+(snap_owns(store.sus[i].at)?0:store.sus[i].len*2048ul);if(gj[i].on)u+=ALIGN_UP(gj[i].n,2048)-(gj[i].mv?0:ALIGN_UP(c->disk_sect,2048));}for(int i=0;i<MAXISO;i++)if(store.iso[i].used)u+=ALIGN_UP(store.iso[i].sect,2048);for(int i=0;i<MAXSNAP;i++)if(snaps[i].used)u+=snaps[i].sect;return store_len>u?store_len-u:0;}
bool blk_has_data(struct blk*b){static u8 s[1024];if(!blk_rw(b,0,2,s,false))return true;for(int i=0;i<1024;i++)if(s[i])return true;return false;}

static void guid(u8*g){*(u64*)g=rnd64();*(u64*)(g+8)=rnd64();g[7]=(g[7]&15)|0x40;g[8]=(g[8]&0x3F)|0x80;}
static void nm(struct gpte*e,const char*s){for(int i=0;s[i]&&i<35;i++)e->name[i]=s[i];}
// Systempartition für Datenträger mit 4096-Byte-Blöcken: Das Abbild enthält FAT32 mit 512-Byte-Sektoren. Daraus entsteht FAT16 mit 4096-Byte-Sektoren und denselben Dateien.
#define FB 4096u
static u64 f4fr[32];static u8*f4_at(u32 k){return (u8*)f4fr[k/512]+k%512*FB;}      // Block k der neuen Systempartition, liegt in Stücken zu 2 MB
static struct{const u8*s;u16*fat;const u32*f32;u32 dat,next,max,sdat,smax;}F4;
static u32 f4_chain(u32 n){u32 a=F4.next;if(!n||n>F4.max-a)return 0;for(u32 i=0;i<n;i++)F4.fat[a+i]=i+1<n?a+i+1:0xFFFF;F4.next+=n;return a;}
static u32 f4_copy(u8*d,u32 c){for(u32 n=0;c>=2&&c<F4.smax&&n<FB;c=F4.f32[c]&0xFFFFFFF,n+=SECT)memcpy(d+n,F4.s+(u64)(F4.sdat+c-2)*SECT,SECT);return c;}      // ein Block, Rückgabe: nächster Cluster
static bool f4_dir(u8*d,u32 c,u32 self,u32 up,int deep){
  if(deep>4)return false;c=f4_copy(d,c);if(c>=2&&c<F4.smax)return false;
  for(u8*e=d;e<d+FB&&*e;e+=32){if(*e==0xE5||e[11]==15||(e[11]&8))continue;
    u32 k=*(u16*)(e+26)|(u32)*(u16*)(e+20)<<16,sz=*(u32*)(e+28),a=0;*(u16*)(e+20)=0;
    if(*e=='.')a=e[1]=='.'?up:self;
    else if(e[11]&16){if(!(a=f4_chain(1))||!f4_dir(f4_at(F4.dat+a-2),k,a,self,deep+1))return false;}
    else if(sz){if(!(a=f4_chain((sz+FB-1)/FB)))return false;for(u32 i=0;i*FB<sz;i++)k=f4_copy(f4_at(F4.dat+a-2+i),k);if(k>=2&&k<F4.smax)return false;}
    *(u16*)(e+26)=a;}
  return true;}
static bool esp4k(const u8*s,u32 n){
  u32 S=n/8,fs=(S*2+4+FB-1)/FB,rs=*(u16*)(s+14),f32=*(u32*)(s+36);if(*(u16*)(s+11)!=512||s[13]!=1||*(u16*)(s+22)||S<4200||S>32*512)return false;
  for(u32 i=0;i*512<S;i++){if(!f4fr[i]&&!(f4fr[i]=frame_alloc()))return false;memset((void*)f4fr[i],0,FRAME);}u8*o=f4_at(0);F4.s=s;F4.f32=(void*)(s+rs*SECT);F4.sdat=rs+s[16]*f32;F4.smax=n-F4.sdat+2;
  F4.fat=(void*)(o+FB);F4.dat=1+2*fs+1;F4.max=S-F4.dat+2;F4.next=2;F4.fat[0]=0xFFF8;F4.fat[1]=0xFFFF;
  static const u8 j[]={0xEB,0x3C,0x90,'K','E','R','N','V','I','S',' '};memcpy(o,j,11);*(u16*)(o+11)=FB;o[13]=1;*(u16*)(o+14)=1;o[16]=2;*(u16*)(o+17)=FB/32;*(u16*)(o+19)=S;o[21]=0xF8;
  *(u16*)(o+22)=fs;*(u16*)(o+24)=63;*(u16*)(o+26)=255;*(u32*)(o+28)=4096/8;o[36]=0x80;o[38]=0x29;*(u32*)(o+39)=*(u32*)(s+67);memcpy(o+43,s+71,11);memcpy(o+54,"FAT16   ",8);o[510]=0x55;o[511]=0xAA;
  if(!f4_dir(o+(1+2*fs)*FB,*(u32*)(s+44),0,0,0))return false;
  memcpy(o+(1+fs)*FB,o+FB,fs*FB);return true;}
static u8*src(u8*img,u64 i,u32 z){return z>1&&i>=4096?f4_at((i-4096)/8):img+i*SECT;}
// Partitionstabelle aus ebuf an beiden Enden ablegen, danach den Startsektor. Erst damit ist der Datenträger startfähig
static bool gpt_put(struct blk*b,const u8*img,const char**err){
#define E(x) do{*err=x;return false;}while(0)
  u64 D=b->sectors;u32 Z=b->ssize/SECT;static u8 h[4096];struct gpth*g=(void*)h;memset(h,0,sizeof h);u64 B=D/Z;u32 t=16384/b->ssize;      // B: Blöcke des Datenträgers, t: Blöcke der Tabelle
  memcpy(g->sig,"EFI PART",8);g->rev=0x10000;g->hsz=92;g->first=2+t;g->last=B-2-t;g->n=128;g->esz=128;g->ecrc=crc32(ebuf,16384);guid(g->disk);
  g->me=B-1;g->alt=1;g->ents=B-1-t;g->crc=crc32(h,92);
  if(!blk_rw(b,g->ents*Z,32,ebuf,true)||!blk_rw(b,D-Z,Z,h,true))E("Schreibfehler bei der Partitionstabelle.");
  g->me=1;g->alt=B-1;g->ents=2;g->crc=0;g->crc=crc32(h,92);
  if(!blk_rw(b,2*Z,32,ebuf,true)||!blk_rw(b,Z,Z,h,true))E("Schreibfehler bei der Partitionstabelle.");
  // Startsektor zuletzt: erst jetzt ist das System startfähig
  memcpy(sec,img,SECT);memset(sec+446,0,64);sec[446+1]=0;sec[446+2]=2;sec[446+4]=0xEE;sec[446+5]=sec[446+6]=sec[446+7]=0xFF;*(u32*)(sec+446+8)=1;*(u32*)(sec+446+12)=MIN(B-1,0xFFFFFFFFul);sec[510]=0x55;sec[511]=0xAA;
  if(!blk_rw(b,0,1,sec,true)||!blk_flush(b))E("Schreibfehler beim Startsektor.");
  return true;}
u64 gpt_need(u64 end,u32 z){return end+6*(z/SECT)+28;}      // so groß muss ein Datenträger sein, dessen Datenpartition bei end aufhört
bool gpt_clone(struct blk*f,struct blk*t){static u8 m[SECT];const char*e=0;if(!blk_rw(f,0,1,m,false)||!kv_part(f))return false;return gpt_put(t,m,&e);}      // kv_part legt die Tabelle in ebuf ab
bool install_to(struct blk*b,u8*img,u64 len,int layout,bool keep,void(*prog)(const char*,u64,u64),const char**err){
  u64 n=len/SECT,D=b->sectors;u32 Z=b->ssize/SECT;
  if(b->ssize!=512&&b->ssize!=4096)E("Die Blockgröße dieses Datenträgers wird nicht unterstützt.");
  if(n!=IMG_SECTORS)E("Das Systemabbild auf dem Medium ist unvollständig.");
  if(D<n+STORE_DATA+262144)E("Der Datenträger ist zu klein (mindestens 256 MiB).");
  if(keep&&!store_present(b))E("Auf diesem Datenträger liegt kein lesbarer KernVisor-Datenspeicher.");
  // Zuerst alte Partitionstabellen löschen: ein Abbruch hinterlässt kein scheinbar gültiges System
  static u8 z[64*SECT];memset(z,0,sizeof z);
  if(Z>1){if(!esp4k(img+4096*SECT,n-4096))E("Die Systempartition konnte nicht vorbereitet werden.");}
  if(!keep&&(!blk_rw(b,0,64,z,true)||!blk_rw(b,D-64,64,z,true)))E("Schreibfehler beim Vorbereiten.");
  for(u64 i=2048;i<n;i+=256){if(!blk_rw(b,i,256,src(img,i,Z),true))E("Schreibfehler beim Kopieren des Systems.");if(!(i&4095))prog("System wird kopiert",i,n);}
  if(!blk_flush(b))E("Der Datenträger konnte die Daten nicht sichern.");
  static u8 v[256*SECT];
  for(u64 i=2048;i<n;i+=256){if(!blk_rw(b,i,256,v,false)||memcmp(v,src(img,i,Z),256*SECT))E("Prüfung fehlgeschlagen: Daten weichen ab.");if(!(i&4095))prog("System wird geprüft",i,n);}
  if(keep){                                       // Aktualisierung: Partitionen, VMs und ISOs bleiben unberührt
    if(!blk_rw(b,0,1,sec,false))E("Lesefehler beim Startsektor.");memcpy(sec,img,440);
    if(!blk_rw(b,0,1,sec,true)||!blk_flush(b))E("Schreibfehler beim Startsektor.");return true;}
  prog("Datenspeicher wird angelegt",n,n);
  memset(ebuf,0,sizeof ebuf);struct gpte*e=(void*)ebuf;
  memcpy(e[0].type,G_BIOS,16);e[0].a=2048;e[0].b=4095;nm(&e[0],"KernVisor BIOS");
  memcpy(e[1].type,G_ESP,16);e[1].a=4096;e[1].b=n-1;nm(&e[1],"KernVisor System");
  memcpy(e[2].type,G_KV,16);e[2].a=n;e[2].b=((D-6*Z-28)&~2047ul)-1;nm(&e[2],"KernVisor Daten");
  store_blk=b;store_lba=n;store_len=e[2].b-n+1;
  for(int i=0;i<3;i++){guid(e[i].uid);e[i].a/=Z;e[i].b=(e[i].b+1)/Z-1;}
  memset(&store,0,sizeof store);memcpy(store.magic,"KVSTORE1",8);store.version=14;store.sectors=store_len;store.layout=layout;
  memset(&storex,0,sizeof storex);memcpy(storex.part,e[2].uid,16);
  if(!store_save())E("Der Datenspeicher konnte nicht angelegt werden.");snap_load(true);
  return gpt_put(b,img,err);}

// ---- ISO-Abbilder
void iso_name(const u8*t,char name[40]){int n=32;while(n&&(t[39+n]==' '||!t[39+n]))n--;for(int i=0;i<n;i++)name[i]=t[40+i]<32||t[40+i]>126?'_':t[40+i];name[n]=0;if(!n)strlcpy(name,"Ohne Namen",40);}
u64 iso_probe(struct blk*b,char name[40]){          // Größe in Sektoren oder 0
  static u8 t[2048];if(b->refresh)b->refresh(b);if(b->gone||b->sectors<80||!blk_rw(b,64,4,t,false)||t[0]!=1||memcmp(t+1,"CD001",5))return 0;
  iso_name(t,name);
  u64 s=(u64)*(u32*)(t+80)*4;static u8 m[2048];
  if(blk_rw(b,0,4,m,false)&&m[510]==0x55&&m[511]==0xAA)for(int i=0;i<4;i++){u8*p=m+446+i*16;if(p[4]&&p[4]!=0xEE)s=MAX(s,(u64)*(u32*)(p+8)+*(u32*)(p+12));}   // angehängte Partitionen mitnehmen
  return MIN(ALIGN_UP(s,4),b->sectors&~3ul);}
int iso_import(struct blk*b,void(*prog)(u64,u64),const char**err){
  struct isocfg c;memset(&c,0,sizeof c);int i=0;while(i<MAXISO&&store.iso[i].used)i++;
  if(i==MAXISO){*err="Es sind bereits 8 ISO-Abbilder gespeichert.";return -1;}
  char nm[40];u64 n=iso_probe(b,nm);if(!n){*err="Auf diesem Laufwerk ist kein ISO-Abbild zu finden.";return -1;}
  memcpy(c.name,nm,40);if(b->kind==BK_FILE)strlcpy(c.name,b->model,40);c.used=1;c.sect=n;
  if(!store_blk){for(int k=0;k<nblks;k++)if(blks[k]==b)c.dev=k+1;if(fat_index(b)>=0)c.dev=17+fat_index(b);store.iso[i]=c;return i;}      // Probebetrieb: direkt vom Laufwerk
  u64 at;if(!store_alloc(n,&at)){*err="Im Datenspeicher ist nicht genug Platz.";return -1;}c.start=at;c.used=2;store.iso[i]=c;           // Platz ist ab jetzt vergeben
#define F(x) do{*err=x;memset(&store.iso[i],0,sizeof store.iso[i]);return -1;}while(0)
  static u8 buf[131072];for(u64 s=0;s<n;s+=256){u64 k=MIN(256ul,n-s);
    if(!blk_rw(b,s,k,buf,false))F("Das Laufwerk meldet einen Lesefehler.");
    if(!blk_rw(store_blk,store_lba+at+s,k,buf,true))F("Der Datenspeicher meldet einen Schreibfehler.");
    if(!(s&4095))prog(s,n);}
  blk_flush(store_blk);store.iso[i].used=1;if(!store_save())F("Die Einstellungen konnten nicht gespeichert werden.");
  return i;}
struct blk*iso_dev(int i,u64*lba){struct isocfg*c=&store.iso[i];if(c->dev){*lba=0;if(c->dev>16)return fat_blk(c->dev-17);return c->dev<=nblks?blks[c->dev-1]:0;}*lba=store_lba+c->start;return store_blk;}

// ---- VMs anlegen und löschen. Neue Festplatten werden im Hintergrund genullt, damit keine alten Inhalte sichtbar werden.
static u64 ppos[MAXDSK];static bool pstart[MAXVM];
static int dprep(int i){struct vmcfg*c=dcfg(i);return c->used&&c->prep==PREP_IMPORT?bk_pct():c->used&&c->prep?(int)(ppos[i]*100/c->disk_sect):gj[i].on?(int)MIN(gj[i].pos*100/gj[i].n,99ul):snap_job(i);}
int vm_prep(int i){int p=dprep(i);return p>=0?p:dprep(i+MAXVM);}
void vm_prep_done(int d){int i=d%MAXVM;if(pstart[i]&&vm_prep(i)<0){pstart[i]=false;vm_start(i);}}                       // startet erst, wenn beide Festplatten fertig sind
bool vm_cloning(int i){for(int k=0;k<MAXDSK;k++){struct vmcfg*c=dcfg(k);if(c->used&&(c->prep==PREP_CLONE+i||c->prep==PREP_CLONE+i+MAXVM))return true;}return false;}
void vm_forget(int i){                              // alles, was zu einer VM gehört, aus dem Verwaltungsblock nehmen. Speichern muss der Aufrufer
  memset(&store.vm[i],0,sizeof store.vm[i]);memset(&store.dsk[i],0,sizeof store.dsk[i]);memset(&store.nic2[i],0,sizeof store.nic2[i]);memset(&store.res[i],0,sizeof store.res[i]);memset(&storex.memr[i],0,sizeof storex.memr[i]);storex.netlim[i]=0;storex.secpol[i]=0;storex.bootorder[i]=0;storex.bootdelay[i]=0;storex.note[i][0]=0;storex.vmgroup[i][0]=0;memset(&store.sus[i],0,sizeof store.sus[i]);memset(&store.plan[i],0,sizeof store.plan[i]);memset(&storex.bplan[i],0,sizeof storex.bplan[i]);storex.bok[i]=0;nas_forget(i);
  for(int k=0;k<MAXUSER;k++)store.user[k].vms&=~(1u<<i);                     // eine spätere VM an dieser Stelle ist niemandem freigegeben
  tpm_forget(i);store.nv[i]=0;pstart[i]=false;for(int d=i;d<MAXDSK;d+=MAXVM){gj[d].on=false;ppos[d]=0;}}
void vm_prep_start(int i){pstart[i]=true;}
// Netzwerke am virtuellen Switch
bool vnet_ok(u32 n){return !n||(n<=MAXNET&&store.vnet[n-1].used);}
const char*vnet_new(const char*name,bool up,u32 vlan){
  int i=0;while(i<MAXNET&&store.vnet[i].used)i++;if(i==MAXNET)return "Es sind bereits 8 Netzwerke angelegt.";
  if(!name[0])return "Bitte einen Namen angeben.";if(up&&(vlan<1||vlan>4094))return "Bitte eine VLAN-Nummer von 1 bis 4094 wählen.";
  for(int k=0;k<MAXNET;k++)if(store.vnet[k].used){if(!strcmp(store.vnet[k].name,name))return "Diesen Namen gibt es schon.";if(up&&store.vnet[k].up&&store.vnet[k].vlan==vlan)return "Für diese VLAN-Nummer gibt es schon ein Netzwerk.";}
  struct vnet*v=&store.vnet[i];memset(v,0,sizeof*v);v->used=1;v->up=up;v->vlan=up?vlan:0;strlcpy(v->name,name,20);
  if(!store_save()){memset(v,0,sizeof*v);return "Speichern fehlgeschlagen.";}return 0;}
const char*vnet_rename(u32 n,const char*name){
  if(!n||!vnet_ok(n))return "Dieses Netzwerk gibt es nicht mehr.";if(!name[0])return "Bitte einen Namen angeben.";
  for(int k=0;k<MAXNET;k++)if(store.vnet[k].used&&k!=(int)n-1&&!strcmp(store.vnet[k].name,name))return "Diesen Namen gibt es schon.";
  struct vnet o=store.vnet[n-1];strlcpy(store.vnet[n-1].name,name,20);if(!store_save()){store.vnet[n-1]=o;return "Speichern fehlgeschlagen.";}return 0;}
const char*vnet_del(u32 n){
  if(!n||!vnet_ok(n))return "Dieses Netzwerk gibt es nicht mehr.";for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&(store.vm[k].net==n||(store.nic2[k].on&&store.nic2[k].net==n)))return "In diesem Netzwerk sind noch VMs. Bitte zuerst ein anderes für sie wählen.";
  memset(&store.vnet[n-1],0,sizeof store.vnet[0]);storex.netdhcp[n-1]=0;storex_save();return store_save()?0:"Speichern fehlgeschlagen.";}
int vm_create(struct vmcfg*c,const char**err){
  if(!vnet_ok(c->net)){*err="Dieses Netzwerk gibt es nicht mehr.";return -1;}
  int i=0;while(i<MAXVM&&store.vm[i].used)i++;if(i==MAXVM){*err="Es sind bereits 16 virtuelle Maschinen angelegt.";return -1;}
  if(!c->name[0]){*err="Bitte einen Namen angeben.";return -1;}
  if(NVC(c->fw)>MAXVC||(!FWK(c->fw)&&c->fw)||(!FWE(c->fw)&&(c->fw&12))){*err="Bitte 1 bis 8 Prozessoren wählen. Das mitgelieferte Linux nutzt einen.";return -1;}
  if(NVC(c->fw)>ncpu){*err="So viele Prozessorkerne hat der Host nicht.";return -1;}
  if(c->mem_mb<64||c->mem_mb>MAXMEM||(c->mem_mb&1)){*err="Bitte 64 bis 61440 MB Arbeitsspeicher wählen.";return -1;}
  if(c->disk_sect&&c->disk_sect<32768){*err="Die Festplatte braucht mindestens 16 MB (oder 0 für keine).";return -1;}
  u64 at=0;if(c->disk_sect&&(!store_blk||!store_alloc(c->disk_sect,&at))){*err=store_blk?"So viel zusammenhängender Platz ist nicht frei.":"Ohne Installation gibt es keinen Datenspeicher.";return -1;}
  c->disk_start=at;c->used=1;c->prep=c->disk_sect?MAX(c->prep,(u8)PREP_ZERO):0;new_mac(c->mac);vm_forget(i);stats_reset(i);store.vm[i]=*c;
  if(!store_save()){vm_forget(i);*err="Die Einstellungen konnten nicht gespeichert werden.";return -1;}
  return i;}
int vm_clone(int s,const char*name,const char**err){struct vmcfg c=store.vm[s];
  if(vm_state(s)==VM_RUN){*err="Bitte die VM zuerst ausschalten.";return -1;}if((*err=vm_held(s)))return -1;if(vm_prep(s)>=0){*err="Die Festplatte wird gerade noch bearbeitet.";return -1;}
  c.autostart=0;c.prep=c.disk_sect?PREP_CLONE+s:0;memset(c.name,0,sizeof c.name);strlcpy(c.name,name,20);int i=vm_create(&c,err);u64 at;if(i<0)return i;
  if(store.dsk[s].used&&(*err=disk2_add(i,store.dsk[s].disk_sect,PREP_CLONE+s+MAXVM))){vm_forget(i);store_save();return -1;}
  if(store.nic2[s].on){store.nic2[i].on=1;store.nic2[i].net=store.nic2[s].net;new_mac(store.nic2[i].mac);}store.res[i]=store.res[s];storex.memr[i]=storex.memr[s];storex.netlim[i]=storex.netlim[s];storex.secpol[i]=storex.secpol[s];store_save();storex_save();
  if(FWE(c.fw)&&store.nv[s]&&store_alloc(2048,&at)){                     // UEFI-Einstellungen mitnehmen
    static u8 t[131072] __attribute__((aligned(4096)));bool ok=true;for(u32 o=0;ok&&o<2048;o+=256)ok=blk_rw(store_blk,store_lba+(u64)store.nv[s]*2048+o,256,t,false)&&blk_rw(store_blk,store_lba+at+o,256,t,true);
    if(ok){store.nv[i]=at/2048;store_save();}}
  return i;}
const char*vm_delete(int i){
  if(!store.vm[i].used)return "Diese VM gibt es nicht mehr.";if(vm_state(i)==VM_RUN)return "Bitte die VM zuerst ausschalten.";if(vm_cloning(i))return "Diese VM wird gerade geklont.";if(bk_busy(i))return bk_busy(i);if(sus_state(i)>SUS_HELD)return vm_held(i);
  vm_stop(i);snap_forget(i);if(store.nv[i]&&FWT(store.vm[i].fw))tpm_erase(i);vm_forget(i);storex_save();return store_save()?0:"Die Einstellungen konnten nicht gespeichert werden.";}
const char*vm_setfw(int i,u32 to){struct vmcfg*c=&store.vm[i];u8 o=c->fw,f=(o&~12)|to<<2;
  if(!FWE(o))return "TPM und Secure Boot gibt es nur beim Start mit UEFI.";if(vm_state(i)==VM_RUN)return "Bitte die VM zuerst ausschalten.";if(vm_held(i))return vm_held(i);if(bk_busy(i))return bk_busy(i);if(vm_cloning(i))return "Diese VM wird gerade geklont.";
  if((o^f)&4)tpm_erase(i);c->fw=f;if(store_save())return 0;c->fw=o;return "Speichern fehlgeschlagen.";}      // Ein neu eingebautes TPM ist fabrikneu, ein ausgebautes hinterlässt nichts
const char*vm_rename(int i,const char*name){struct vmcfg*c=&store.vm[i];char o[32];
  if(!name[0])return "Bitte einen Namen angeben.";memcpy(o,c->name,32);memset(c->name,0,32);strlcpy(c->name,name,20);if(store_save())return 0;memcpy(c->name,o,32);return "Speichern fehlgeschlagen.";}
// Festplatte vergrößern. Bis der neue Bereich vollständig vorbereitet ist, bleibt der alte gültig: Ein Stromausfall lässt die VM, wie sie war.
const char*vm_grow(int i,int k,u64 mb){int d=i+k*MAXVM;struct vmcfg*c=dcfg(d);u64 n=mb*2048;if(!c->used)return "Diese VM hat keine zweite Festplatte.";
  if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(vm_state(i)==VM_RUN)return "Bitte die VM zuerst ausschalten.";if(vm_held(i))return vm_held(i);if(bk_busy(i))return bk_busy(i);
  if(vm_prep(i)>=0)return "Die Festplatte wird gerade noch bearbeitet.";if(vm_cloning(i))return "Diese VM wird gerade geklont.";
  if(snap_newest(i,~0u)>=0)return "Mit Snapshots behält die Festplatte ihre Größe. Lösche sie zuerst, dann kann sie wachsen.";
  if(n<=c->disk_sect)return "Die neue Größe muss über der bisherigen liegen.";if(n<32768)return "Die Festplatte braucht mindestens 16 MB.";
  u64 at=c->disk_start;bool mv=!c->disk_sect||at+n>store_len||taken(at+c->disk_sect,n-c->disk_sect);
  if(mv&&!store_alloc(n,&at))return c->disk_sect?"Dafür ist nicht genug zusammenhängender Platz frei. Hinter der Festplatte liegen andere Daten, deshalb zieht sie um und braucht kurz beide Bereiche.":"So viel zusammenhängender Platz ist nicht frei.";
  gj[d].on=true;gj[d].mv=mv;gj[d].at=at;gj[d].n=n;gj[d].pos=mv?0:c->disk_sect;kprintf("VM %d: %sFestplatte wächst auf %lu MB\n",i+1,k?"Zweite ":"",mb);return 0;}
// Zweite Festplatte und zweite Netzwerkkarte
const char*disk2_add(int i,u64 n,u8 prep){struct vmcfg*c=&store.dsk[i];u64 at;
  if(n<32768)return "Die Festplatte braucht mindestens 16 MB.";if(!store_alloc(n,&at))return "So viel zusammenhängender Platz ist nicht frei.";
  memset(c,0,sizeof*c);c->disk_start=at;c->disk_sect=n;c->prep=prep;c->used=1;ppos[i+MAXVM]=0;if(store_save())return 0;memset(c,0,sizeof*c);return "Speichern fehlgeschlagen.";}
const char*vm_disk2(int i,u64 mb){struct vmcfg*c=&store.dsk[i],o=*c;
  if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(vm_state(i)==VM_RUN)return "Bitte die VM zuerst ausschalten.";if(vm_held(i))return vm_held(i);if(bk_busy(i))return bk_busy(i);
  if(vm_prep(i)>=0)return "Die Festplatte wird gerade noch bearbeitet.";if(vm_cloning(i))return "Diese VM wird gerade geklont.";
  if(snap_newest(i,~0u)>=0)return "Snapshots halten beide Festplatten gemeinsam fest. Lösche sie zuerst, dann kannst du die zweite Festplatte ändern.";
  if(mb){if(c->used)return "Diese VM hat schon eine zweite Festplatte.";if(!store.vm[i].disk_sect)return "Diese VM hat noch keine erste Festplatte.";return disk2_add(i,mb*2048,PREP_ZERO);}
  if(!c->used)return "Diese VM hat keine zweite Festplatte.";memset(c,0,sizeof*c);if(store_save()){kprintf("VM %d: Zweite Festplatte entfernt\n",i+1);return 0;}*c=o;return "Speichern fehlgeschlagen.";}
const char*vm_nic2(int i,bool on,u32 net){struct nic2*c=&store.nic2[i],o=*c;                                               // ein anderes Netzwerk wirkt auch bei laufender VM sofort
  if(on&&!vnet_ok(net))return "Dieses Netzwerk gibt es nicht mehr.";if(on!=!!c->on){if(vm_state(i)==VM_RUN)return "Bitte die VM zuerst ausschalten.";if(vm_held(i))return vm_held(i);}
  if(!on)memset(c,0,sizeof*c);else{if(!c->on)new_mac(c->mac);c->on=1;c->net=net;}if(store_save())return 0;*c=o;return "Speichern fehlgeschlagen.";}
static bool grow_tick(void){static u8 z[131072],t[131072] __attribute__((aligned(4096)));
  for(int i=0;i<MAXDSK;i++){if(!gj[i].on)continue;struct vmcfg*c=dcfg(i);
    for(int k=0;k<8&&gj[i].pos<gj[i].n;k++){u64 p=gj[i].pos;bool cp=p<c->disk_sect;u64 n=MIN(256ul,(cp?c->disk_sect:gj[i].n)-p);
      if((cp&&!blk_rw(store_blk,store_lba+c->disk_start+p,n,t,false))||!blk_rw(store_blk,store_lba+gj[i].at+p,n,cp?t:z,true))goto bad;gj[i].pos=p+n;}
    if(gj[i].pos<gj[i].n)return true;
    if(!blk_flush(store_blk))goto bad;{struct vmcfg o=*c;c->disk_start=gj[i].at;c->disk_sect=gj[i].n;gj[i].on=false;if(!store_save()){*c=o;goto bad;}}
    kprintf("VM %d: Festplatte hat jetzt %lu MB\n",i%MAXVM+1,c->disk_sect/2048);vm_prep_done(i);return true;
bad:gj[i].on=false;pstart[i%MAXVM]=false;kprintf("VM %d: Die Festplatte behält ihre Größe, der Datenspeicher meldet einen Fehler\n",i%MAXVM+1);return true;}
  return false;}
bool store_tick(void){                              // ein Schritt der Hintergrundarbeit
  static u8 z[131072],cp[131072] __attribute__((aligned(4096)));if(!store_blk)return false;snap_plan();if(snap_tick()||bk_tick())return true;
  for(int i=0;i<MAXDSK;i++){struct vmcfg*c=dcfg(i);if(!c->used||!c->prep||c->prep==PREP_IMPORT)continue;
    for(int k=0;k<8&&ppos[i]<c->disk_sect;k++){u64 n=MIN(256ul,c->disk_sect-ppos[i]);bool cl=c->prep>=PREP_CLONE;
      if((cl&&!blk_rw(store_blk,store_lba+dcfg((c->prep-PREP_CLONE)%MAXDSK)->disk_start+ppos[i],n,cp,false))||!blk_rw(store_blk,store_lba+c->disk_start+ppos[i],n,cl?cp:z,true)){kprintf("VM %d: Festplatte konnte nicht vorbereitet werden\n",i%MAXVM+1);pstart[i%MAXVM]=false;if(i<MAXVM)vm_forget(i);else memset(c,0,sizeof*c);store_save();return true;}
      ppos[i]+=n;}
    if(ppos[i]>=c->disk_sect){blk_flush(store_blk);c->prep=0;ppos[i]=0;store_save();vm_prep_done(i);}
    return true;}
  return grow_tick();}
