// Flash-Baustein der UEFI-Firmware (Befehlssatz Intel CFI 01, byteweise). Die ersten 528 KB enthalten die UEFI-Variablen,
// zum Beispiel die Starteinträge der Gastsysteme. Jede Änderung landet kurz darauf im Datenspeicher des Hosts.
// Ein Angreifer mit vollen Rechten im Gastsystem kann den Baustein an der Firmware vorbei beschreiben. Echte Rechner schützen ihn mit SMM, hier hilft der Host: Die Firmware sperrt ihn, bevor sie dem Betriebssystem
// den Rechner übergibt (Befehl „Lock-Down“, siehe guest/uefi.patch). Ab da gelten Schreibzugriffe nur bis zum Neustart. Danach baut der Host den Inhalt neu auf: Geschützte Variablen kommen aus dem Stand bei der Sperre,
// nur solche, die ein Betriebssystem ändern darf, aus dem Baustein. Auch auf der Platte steht nie etwas anderes.
#include "vmdev.h"
#define FLASH 0xFFC00000ul
#define NVLEN 0x84000u                             // Variablenbereich, davon werden 1056 Sektoren gespeichert
#define VLEN 0x40000u                              // darin die Variablen selbst, dahinter liegt der Hilfsbereich der Firmware für unterbrochene Schreibvorgänge
#define JOUR 0xB0000u                              // Zweitschrift der Variablen, solange die eigentliche Stelle beschrieben wird, dahinter ihr Kopf
struct jhead{char magic[8];u32 crc;u8 mac[6],pad[494];}PACKED;
struct fs{u8 safe[VLEN],disk[NVLEN];struct jhead h;u64 lba;volatile bool busy;bool known;};      // safe: Stand bei der Sperre, disk: Inhalt der Platte
static struct fs*fs[MAXVM];
#define P ((u8*)v->rom2)
static u64 nv_lba(struct vm*v){u32 s=store.nv[v->idx];return s?store_lba+(u64)s*2048:0;}
static bool valid(const u8*p,const u8*ref){return !memcmp(p,ref,0x48);}      // Kopf des Bereichs unverändert
static void map(struct vm*v,int m){npt_map(v,FLASH,m?0:v->rom2);if(!m)v->npt[1024+FLASH/FRAME]&=~2ul;npt_flush(v);}   // lesen direkt, schreiben über flash_io
void flash_map(struct vm*v){map(v,v->flmode);if(fs[v->idx])fs[v->idx]->known=false;v->fldue=now_us();v->fllast=0;}      // nach dem Fortsetzen gilt der festgehaltene Stand, auch auf der Platte
// ---- Secure Boot. Die Schlüssel von Microsoft (guest-sbkeys) kommen beim ersten Start mit TPM oder Secure Boot in den Variablenspeicher. Sie bleiben dort wie bei einem echten PC, ob sie gelten, entscheidet die Variable SecureBootEnable
struct var{u16 id;u8 st,r0;u32 attr;u64 mono;u8 time[16];u32 key,nn,nd;u8 guid[16];}PACKED;                // st: 0x3F gültig, 0x3E gültig, aber wird gerade ersetzt
_Static_assert(sizeof(struct var)==60,"var");
#define VSTART 0x64u                               // hinter den Köpfen des Datenträgers und des Variablenspeichers
static u32 vend(u8*p){u32 e=0x48+*(u32*)(p+0x58);return e>VSTART&&e<=0x40000?e:VSTART;}
static u32 vsize(const struct var*q){return ALIGN_UP(60+q->nn+q->nd,4);}
static struct var*at(u8*p,u32 o,u32 end){struct var*q=(void*)(p+o);return o+60<=end&&q->id==0x55AA&&q->nn<end&&q->nd<end&&o+vsize(q)<=end?q:0;}
static bool same(const struct var*q,const struct var*r){return q->nn==r->nn&&!memcmp(q->guid,r->guid,16)&&!memcmp(q+1,r+1,q->nn);}
static struct var*find(u8*p,u32 end,const struct var*r){struct var*q;for(u32 o=VSTART;(q=at(p,o,end));o+=vsize(q))if((q->st==0x3F||q->st==0x3E)&&same(q,r))return q;return 0;}
static const char*sb_apply(struct vm*v,u8 fw){bool on=FWS(fw);u32 m=mod_find("guest-sbkeys"),e=vend(P),o=VSTART;if(m==~0u)return on?"Auf dem Startmedium fehlen die Schlüssel für Secure Boot.":0;
  u8*t=(u8*)boot.mod[m].start;u32 n=boot.mod[m].end-boot.mod[m].start;struct var*q,*r;            // der erste Eintrag darin ist PK, der letzte SecureBootEnable
  bool add=(fw&12)&&(r=at(t,0,n))&&!find(P,e,r);while((q=at(P,o,e)))o+=vsize(q);
  for(u32 k=0;(r=at(t,k,n));k+=vsize(r)){q=find(P,e,r);
    if(!q&&add){if(o+vsize(r)+0x4000>e||(o&3))return "Im UEFI-Speicher dieser VM ist kein Platz für die Schlüssel von Secure Boot.";memcpy(P+o,r,vsize(r));q=(void*)(P+o);o+=vsize(r);}
    if(q&&r->nd==1&&q->nd==1)((u8*)(q+1))[q->nn]=on;}
  return 0;}
// ---- Aufbau nach der Sperre
#define A_RT 4u
#define A_AUTH 0x30u                               // nur mit Unterschrift änderbar
static const u8 G_GLOBAL[16]={0x61,0xDF,0xE4,0x8B,0xCA,0x93,0xD2,0x11,0xAA,0x0D,0x00,0xE0,0x98,0x03,0x2B,0x8C},G_IMG[16]={0xCB,0xB2,0x19,0xD7,0x3A,0x3D,0x96,0x45,0xA3,0xBC,0xDA,0xD0,0x0E,0x67,0x65,0x6F};
static const u8 G_FW[][16]={                       // Diese Bereiche gehören allein der Firmware: SecureBootEnable, CustomMode, VendorKeysNv, certdb, AuthVarKeyDatabase, MemoryTypeInformation
  {0xC7,0x0B,0xA3,0xF0,0x08,0xAF,0x56,0x45,0x99,0xC4,0x00,0x10,0x09,0xC9,0x3A,0x44},{0x0C,0xEC,0x76,0xC0,0x28,0x70,0x99,0x43,0xA0,0x72,0x71,0xEE,0x5C,0x44,0x8B,0x9F},
  {0xE0,0xE4,0x73,0x90,0xEC,0x60,0x6E,0x4B,0x99,0x03,0x4C,0x22,0x3C,0x26,0x0F,0x3C},{0x6E,0xE5,0xBE,0xD9,0xDC,0x75,0xD9,0x49,0xB4,0xD7,0xB5,0x34,0x21,0x0F,0x63,0x7A},
  {0x78,0x2C,0xF3,0xAA,0x7B,0x94,0x9A,0x43,0xA1,0x80,0x2E,0x14,0x4E,0xC3,0x77,0x92},{0x9F,0x04,0x19,0x4C,0x37,0x41,0xD3,0x4D,0x9C,0x10,0x8B,0x97,0xA8,0x3F,0xFD,0xFA}};
static bool named(const struct var*q,const char*n){const u8*p=(const u8*)(q+1);u32 l=strlen(n)+1;if(q->nn!=l*2)return false;for(u32 i=0;i<l;i++)if(p[i*2]!=(u8)n[i]||p[i*2+1])return false;return true;}
static struct var*pick(u8*p,u32 e,const u8*g,const char*n){struct var*q;for(u32 o=VSTART;(q=at(p,o,e));o+=vsize(q))if((q->st==0x3F||q->st==0x3E)&&!memcmp(q->guid,g,16)&&named(q,n))return q;return 0;}
static bool secret(const struct var*q){            // darf ein Betriebssystem nicht oder nur mit Unterschrift ändern
  if(!(q->attr&A_RT)||q->attr&A_AUTH||!memcmp(q->guid,G_IMG,16))return true;for(u32 i=0;i<sizeof G_FW/16;i++)if(!memcmp(q->guid,G_FW[i],16))return true;
  if(!memcmp(q->guid,G_GLOBAL,16)){static const char*no[]={"PK","KEK","SetupMode","SecureBoot","AuditMode","DeployedMode","VendorKeys","SignatureSupport","PKDefault","KEKDefault","dbDefault","dbxDefault","dbtDefault","dbrDefault"};for(u32 i=0;i<sizeof no/sizeof*no;i++)if(named(q,no[i]))return true;}
  return false;}
static bool sane(const struct var*q){              // vom Betriebssystem angelegt und für die Firmware unbedenklich
  if(secret(q)||q->attr!=7||q->nn<4||q->nn>2048||q->nn&1||!q->nd)return false;const u16*n=(const u16*)(q+1);if(n[q->nn/2-1])return false;for(u32 i=0;i<q->nn/2-1;i++)if(!n[i])return false;return true;}
// Die Sperrliste dbx darf wachsen: Aktualisierungen bringt meist das Betriebssystem mit. Ob ihre Unterschrift stimmt, hat nur die Firmware im Gast geprüft. Einträge zu ergänzen kann den Schutz aber nur verschärfen.
struct lst{u8 type[16];u32 size,head,each;}PACKED;
static const u8 T_SHA256[16]={0x26,0x16,0xC4,0xC1,0x4C,0x50,0x92,0x40,0xAC,0xA9,0x41,0xF9,0x36,0x93,0x43,0x28},T_X509[16]={0xA1,0x59,0xC0,0xA5,0xE4,0x94,0xA7,0x4A,0x87,0xB5,0xAB,0x15,0x5C,0x2B,0xF0,0x72};
static const struct lst*lst(const u8*p,u32 n){const struct lst*l=(void*)p;if(n<28||l->size<28||l->size>n||l->head||l->each<17||l->each>l->size-28||(l->size-28)%l->each)return 0;return (!memcmp(l->type,T_SHA256,16)&&l->each==48)||(!memcmp(l->type,T_X509,16)&&l->each<=8192)?l:0;}
static bool has(const u8*p,u32 n,const struct lst*a,const u8*s){const struct lst*l;for(;n;p+=l->size,n-=l->size){l=lst(p,n);if(!l)return false;if(l->each==a->each&&!memcmp(l->type,a->type,16))for(const u8*q=p+28;q<p+l->size;q+=l->each)if(!memcmp(q+16,s+16,l->each-16))return true;}return false;}
static bool grown(const struct var*o,const struct var*q){const u8*p=(const u8*)(o+1)+o->nn,*z=(const u8*)(q+1)+q->nn;u32 n=o->nd,m=q->nd;const struct lst*l;
  if(q->attr!=o->attr||m>65536||n>65536||m<n)return false;for(u32 k=0;k<m;k+=l->size)if(!(l=lst(z+k,m-k)))return false;
  for(;n;p+=l->size,n-=l->size){if(!(l=lst(p,n)))return false;for(const u8*s=p+28;s<p+l->size;s+=l->each)if(!has(z,m,l,s))return false;}return true;}
static u8 img2[NVLEN] __attribute__((aligned(4096)));
static u8*tmplt(void){u32 m=mod_find("guest-uefi");return m==~0u?0:(u8*)boot.mod[m].start;}
static bool put(u32*o,u32 end,const struct var*q){u32 n=vsize(q);if(*o+n+0x1000>end)return false;struct var*r=(void*)(img2+*o);memset(r,0,n);memcpy(r,q,60+q->nn+q->nd);r->st=0x3F;r->r0=0;*o+=n;return true;}
static bool build(struct vm*v,bool end){           // baut img2, end: Die VM startet neu oder ist aus. Ergebnis: Hat jemand Geschütztes verändert?
  u8*s=fs[v->idx]->safe,*t=tmplt();u32 e=vend(s),o=VSTART,k,cnt=0;struct var*q,*r;bool hit=false;memcpy(img2,t,NVLEN);memcpy(img2,s,VSTART);memset(img2+VSTART,0xFF,VLEN-VSTART);
  bool setup=!pick(s,e,G_GLOBAL,"PK");             // Ohne Hauptschlüssel darf das Betriebssystem eigene Schlüssel hinterlegen
  if(memcmp(P,s,VSTART)){for(k=VSTART;(q=at(s,k,e));k+=vsize(q))if(q->st==0x3F||q->st==0x3E)put(&o,e,q);return end;}      // Kopf zerstört: alles vom Stand bei der Sperre
  for(k=VSTART;(q=at(s,k,e));k+=vsize(q))if((q->st==0x3F||q->st==0x3E)&&secret(q)&&find(s,e,q)==q){r=find(P,e,q);
    bool key=!(q->attr&~0x27u)&&q->attr&A_AUTH;if(setup&&key){if(!r)continue;if(r->attr==q->attr){put(&o,e,r);continue;}}
    bool same_=r&&r->attr==q->attr&&r->nd==q->nd&&!memcmp((u8*)(r+1)+r->nn,(u8*)(q+1)+q->nn,q->nd);
    if(end&&!same_&&r&&!memcmp(q->guid,G_IMG,16)&&named(q,"dbx")&&grown(q,r)){put(&o,e,r);kprintf("VM %d: Sperrliste von Secure Boot erweitert\n",v->idx+1);continue;}
    hit|=!same_&&!setup;put(&o,e,q);}
  for(k=VSTART;(q=at(P,k,e))&&cnt<1024;k+=vsize(q)){if((q->st!=0x3F&&q->st!=0x3E)||find(P,e,q)!=q)continue;cnt++;if((r=find(s,e,q))&&secret(r))continue;
    bool key=setup&&q->attr==0x27&&(!memcmp(q->guid,G_IMG,16)||(!memcmp(q->guid,G_GLOBAL,16)&&(named(q,"PK")||named(q,"KEK"))));
    if(key||sane(q)){if(!put(&o,e,q))break;}else hit|=!setup;}
  return hit;}

// ---- Platte
static bool wr(struct fs*f,u32 o,const void*b,u32 n){for(u32 k=0;k<n;k+=65536)if(!blk_rw(store_blk,f->lba+(o+k)/SECT,MIN(65536u,n-k)/SECT,(u8*)b+k,true))return false;return true;}
static void idle(struct fs*f){while(f->busy){unlock(&kl);cpu_relax();lock(&kl);}}
static bool sync(struct vm*v,bool end){            // Ergebnis wie bei build. Beim Schreiben auf die Platte ruht die große Sperre, deshalb liegt danach alles in fs
  struct fs*f=fs[v->idx];idle(f);bool hit=false,ok=true,lk=v->fllock;u8*p=P,m[NVLEN/4096];u32 d=0;v->fldue=0;v->fllast=now_us();
  if(lk){if(!end&&memcmp(P,f->safe,VSTART)){v->fldue=v->fllast+1000000;return false;}hit=build(v,end);p=img2;}      // Die Firmware räumt den Bereich gerade auf
  for(u32 b=0;b<NVLEN/4096;b++){m[b]=!f->known||memcmp(p+b*4096,f->disk+b*4096,4096);if(m[b])memcpy(f->disk+b*4096,p+b*4096,4096),d++;}
  if(!d||!store_blk||!store.nv[v->idx])return hit;
  f->busy=true;f->lba=nv_lba(v);memset(&f->h,0,512);
  if(lk){memcpy(f->h.magic,"KVUEFI01",8);f->h.crc=crc32(f->disk,VLEN);memcpy(f->h.mac,store.vm[v->idx].mac,6);      // Ein neu aufgebauter Bereich verträgt keinen Abbruch in der Mitte
    ok=wr(f,JOUR,f->disk,VLEN)&&blk_flush(store_blk)&&wr(f,JOUR+VLEN,&f->h,512)&&blk_flush(store_blk);}
  for(u32 b=0;ok&&b<NVLEN/4096;b++)if(m[b])ok=wr(f,b*4096,f->disk+b*4096,4096);
  ok=ok&&blk_flush(store_blk);if(ok&&lk){memset(&f->h,0,512);ok=wr(f,JOUR+VLEN,&f->h,512)&&blk_flush(store_blk);}
  f->known=ok;f->busy=false;if(!ok)kprintf("VM %d: UEFI-Einstellungen konnten nicht gespeichert werden\n",v->idx+1);return hit;}
void flash_recover(void){static struct jhead js __attribute__((aligned(512)));    // nach einem Stromausfall mitten im Speichern
  if(store_blk)for(int i=0;i<MAXVM;i++)if(store.vm[i].used&&store.nv[i]){u64 l=store_lba+(u64)store.nv[i]*2048;struct jhead*h=&js;if(!blk_rw(store_blk,l+(JOUR+VLEN)/SECT,1,&js,false)||memcmp(h->magic,"KVUEFI01",8)||memcmp(h->mac,store.vm[i].mac,6))continue;
    bool ok=true;for(u32 k=0;ok&&k<VLEN;k+=65536)ok=blk_rw(store_blk,l+(JOUR+k)/SECT,65536/SECT,img2+k,false);if(!ok||crc32(img2,VLEN)!=h->crc)continue;
    for(u32 k=0;ok&&k<VLEN;k+=65536)ok=blk_rw(store_blk,l+k/SECT,65536/SECT,img2+k,true);
    if(ok&&blk_flush(store_blk)){memset(&js,0,512);blk_rw(store_blk,l+(JOUR+VLEN)/SECT,1,&js,true);blk_flush(store_blk);kprintf("VM %d: UEFI-Einstellungen nach Unterbrechung vervollständigt\n",i+1);}}}
static void report(struct vm*v,bool hit){if(hit)kprintf("VM %d: Das Gastsystem hat geschützte UEFI-Einstellungen verändert, der Host hat sie wiederhergestellt\n",v->idx+1);}
void flash_end(struct vm*v,bool off){if(!v->rom2||!v->uefi||!fs[v->idx])return;idle(fs[v->idx]);if(off&&v->fllock)report(v,sync(v,true));else if(v->fldue)sync(v,false);}      // off: beim Ausschalten, sonst vor dem Anhalten
void flash_tick(struct vm*v,u64 now){if(v->fldue&&now>=v->fldue&&v->rom2&&v->uefi&&!fs[v->idx]->busy)sync(v,false);}
static void alloc(int i){if(!fs[i])fs[i]=palloc((sizeof(struct fs)+PAGE-1)/PAGE);}
void*flash_mem(struct vm*v,u32*n){if(!v->uefi)return 0;alloc(v->idx);*n=VLEN;return fs[v->idx]->safe;}      // gehört zum angehaltenen Zustand
const char*flash_setup(struct vm*v,u8*img){const char*e;alloc(v->idx);          // beim Einschalten und bei jedem Neustart
  if(!v->rom2){if(!(v->rom2=frame_alloc()))return "Es ist nicht genug Arbeitsspeicher frei.";memcpy(P,img,NVLEN);v->fllock=0;fs[v->idx]->known=false;
    static u8 t[131072] __attribute__((aligned(4096)));
    if(store_blk&&store.nv[v->idx]){bool ok=true;for(u32 o=0;ok&&o<NVLEN;o+=sizeof t){u32 n=MIN((u32)sizeof t,NVLEN-o);ok=blk_rw(store_blk,nv_lba(v)+o/SECT,n/SECT,t,false)&&(o||valid(t,img));if(ok)memcpy(P+o,t,n);}
      if(!ok){memcpy(P,img,NVLEN);kprintf("VM %d: UEFI-Einstellungen neu angelegt\n",v->idx+1);}}
    else if(store_blk){u64 at;if(store_alloc(2048,&at)){store.nv[v->idx]=at/2048;if(!tpm_wipe(store_lba+at)||!store_save())store.nv[v->idx]=0;}if(!store.nv[v->idx])kprintf("VM %d: kein Platz für die UEFI-Einstellungen, sie gelten bis zum Ausschalten\n",v->idx+1);}
    e=sb_apply(v,store.vm[v->idx].fw);if(e)return e;sync(v,false);}
  else if(v->fllock){report(v,sync(v,true));memcpy(P,fs[v->idx]->disk,NVLEN);v->fllock=0;}
  memcpy(P+NVLEN,img+NVLEN,FRAME-NVLEN);v->flst=0x80;v->flmode=v->flpend=0;map(v,0);return 0;}
bool flash_page(struct vm*v,u64 g){return v->uefi&&v->rom2&&g>=FLASH&&g<FLASH+FRAME;}
static void due(struct vm*v){v->fldue=MAX(now_us()+200000,v->fllast+1000000);}      // sammelt zusammengehörige Änderungen
void flash_io(struct vm*v,u64 g,int sz,u64*x,bool wr){u32 o=g-FLASH;
  if(!wr){u64 r=0;for(int i=0;i<sz;i++)r|=(u64)(v->flmode?v->flst:o+i<FRAME?P[o+i]:0xFF)<<(i*8);*x=r;return;}
  u8 c=*x;int m=v->flmode;
  if(v->flpend==0x10){v->flpend=0;if(o<NVLEN){for(int i=0;i<sz&&o+i<NVLEN;i++){P[o+i]=*x>>(i*8);due(v);}}v->flst=0x80;}
  else if(v->flpend==0x20){v->flpend=0;if(c==0xD0&&o<NVLEN){u32 b=o/4096;memset(P+b*4096,0xFF,4096);due(v);}v->flst=0x80;}
  else if(v->flpend==0x60){v->flpend=0;if(c==0x2F&&!v->fllock){memcpy(fs[v->idx]->safe,P,VLEN);v->fllock=1;v->fldue=now_us();}v->flst=0x80;}      // Lock-Down, gilt bis zum Neustart
  else switch(c){case 0x10:case 0x40:v->flpend=0x10;m=1;break;case 0x20:v->flpend=0x20;m=1;break;case 0x60:v->flpend=0x60;m=1;break;case 0x70:m=1;break;case 0x50:v->flst=0;m=0;break;default:m=0;}
  if(m!=v->flmode){v->flmode=m;map(v,m);}}
