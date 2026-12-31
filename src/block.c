// Datenträger: AHCI (SATA) und NVMe, abgefragt ohne Interrupts
#include "kv.h"
struct blk*blks[16];int nblks;
static u8*bounce;               // auf 64 KiB ausgerichtet, wie es xHCI verlangt
#define BSECT 256
void blk_add(struct blk*b){if(nblks<16){if(!b->maxsect)b->maxsect=128;blks[nblks++]=b;kprintf("Datenträger %d: %s %s, %lu MiB\n",nblks,b->bus,b->model,b->sectors/2048);}}
static struct lock il;          // immer nur ein Auftrag zur Zeit
bool blk_quick;bool blk_try(void){return trylock(&il);}
void blk_lock(bool on){if(on)lock(&il);else unlock(&il);}
bool blk_flush(struct blk*b){lock(&il);bool ok=b->flush(b);unlock(&il);return ok;}
bool blk_rw(struct blk*b,u64 lba,u64 n,void*buf,bool wr){
  if(!bounce)bounce=(u8*)ALIGN_UP((u64)palloc(BSECT*SECT/PAGE+16),65536);
  if(b->gone)return false;
  if(lba+n<lba||lba+n>b->sectors)return false;
  // Überall zählen Sektoren zu 512 Byte. Hat der Datenträger größere Blöcke, wird ein angeschnittener Block vor dem Schreiben erst gelesen
  u32 z=b->kind==BK_DISK&&b->ssize>SECT?b->ssize/SECT:1,mx=MIN((u32)BSECT,b->maxsect);
  u8*p=buf;while(n){u32 o=lba%z,k=MIN(n,(u64)(mx-o)),t=ALIGN_UP(o+k,z);u64 a=lba-o;lock(&il);
    bool ok=!wr||t==k||b->rw(b,a,t,bounce,false);if(ok){if(wr)memcpy(bounce+o*SECT,p,k*SECT);ok=b->rw(b,a,t,bounce,wr);}
    if(!ok){unlock(&il);kprintf("%s: Fehler bei Sektor %lu\n",b->model,lba);return false;}
    if(!wr)memcpy(p,bounce+o*SECT,k*SECT);
    unlock(&il);p+=k*SECT;lba+=k;n-=k;}
  return true;}
// Alle 30 Sekunden fragt der Host einen Datenträger nach seiner Gesundheit, reihum. Wer dreimal nicht antwortet, wird nicht weiter gefragt
void blk_health(u64 t){static u64 at;static int k;if(t<at)return;at=t+MAX(30000000ul/MAX(nblks,1),1000000ul);
  if(!nblks)return;struct blk*b=blks[k++%nblks];static int first;if(first<nblks){first++;at=t+1000000;}if(!b->health||b->gone)return;
  struct health h={.temp=-1,.used=-1};if(!trylock(&il)){k+=nblks-1;at=t+1000000;return;}bool ok=b->health(b,&h);unlock(&il);
  if(ok){h.ok=1;b->h=h;b->hmiss=0;}else if(++b->hmiss==3){b->health=0;b->h.ok=0;kprintf("%s: keine Auskunft über die Gesundheit\n",b->model);}}
static void idstr(char*o,const u8*s,int n,bool swap){for(int i=0;i<n;i++)o[i]=s[swap?i^1:i];o[n]=0;while(n&&(o[n-1]==' '||!o[n-1]))o[--n]=0;for(int i=0;i<n;i++)if(o[i]<32||o[i]>126)o[i]='?';}

// Laufwerke mit 2048-Byte-Blöcken, angesprochen über SCSI-Befehle (CD per SATA, USB)
bool scsi_rw(struct blk*b,u64 l,u32 n,void*d,bool w,bool(*cmd)(struct blk*,const u8*,int,void*,u32,bool)){
  u32 k=b->ssize/512;if(!k||(w&&b->kind==BK_CD))return false;static u8 t[65536+8192] __attribute__((aligned(65536)));
  u64 a=l/k;u32 off=l%k,c=(off+n+k-1)/k;if(w&&(off||n%k))return false;u32 by=c*b->ssize;if(by>65536)return false;
  u8 q[16]={w?0x2A:0x28,0,a>>24,a>>16,a>>8,a,0,c>>8,c};if(a>>32)return false;
  if(w)memcpy(t,d,n*512);for(int i=0;i<3;i++)if(cmd(b,q,10,t,by,w)){if(!w)memcpy(d,t+off*512,n*512);return true;}return false;}
void scsi_cap(struct blk*b,bool(*cmd)(struct blk*,const u8*,int,void*,u32,bool)){
  static u8 buf[64] __attribute__((aligned(64)));u8*r=buf;static const u8 tur[16]={0},cap[16]={0x25};b->sectors=0;
  for(int i=0;i<20&&!cmd(b,tur,6,0,0,false);i++)udelay(100000);
  if(cmd(b,cap,10,r,8,false)){u32 m=r[0]<<24|r[1]<<16|r[2]<<8|r[3],z=r[4]<<24|r[5]<<16|r[6]<<8|r[7];if(z>=512&&z<=4096&&!(z&511)&&m!=~0u){b->ssize=z;b->sectors=((u64)m+1)*(z/512);}}}

// Blockgröße prüfen und Größe in Sektoren zu 512 Byte eintragen
static bool blk_size(struct blk*b,u64 blocks){
  if(b->ssize!=512&&b->ssize!=4096){kprintf("%s: Blöcke mit %u Byte werden nicht unterstützt\n",b->model,b->ssize);return false;}
  b->sectors=blocks*(b->ssize/512);return true;}
// ---- AHCI
struct ap{u64 r;u32*cl;u8*ct;u8*fis;const u8*pkt;u8 feat;bool ssd,late;};      // late: der letzte Befehl blieb ohne Antwort
#define GONE(a) ((mr32((a)->r+0x28)&15)!=3)        // keine Verbindung zum Datenträger
static bool acmd(struct ap*a,u8 c,u64 lba,u32 n,void*buf,u32 len,bool wr,u32 ms){
  a->late=false;if(GONE(a)&&!WAIT(!GONE(a),1000)){a->late=true;return false;}
  if(!WAIT(!(mr32(a->r+0x20)&0x88),1000)){a->late=true;return false;}
  memset(a->ct,0,0x90);u8*f=a->ct;f[0]=0x27;f[1]=0x80;f[2]=c;f[4]=lba;f[5]=lba>>8;f[6]=lba>>16;f[7]=0x40;f[8]=lba>>24;f[9]=lba>>32;f[10]=lba>>40;f[12]=n;f[13]=n>>8;f[3]=a->feat;if(a->pkt){f[3]=len?1:0;f[5]=len;f[6]=len>>8;f[7]=0;memcpy(a->ct+0x40,a->pkt,12);}
  if(len){u32*p=(u32*)(a->ct+0x80);p[0]=(u32)(u64)buf;p[1]=(u64)buf>>32;p[3]=len-1;}
  a->cl[0]=5|(a->pkt?1<<5:0)|(wr?1<<6:0)|(len?1<<16:0);a->cl[1]=0;a->cl[2]=(u32)(u64)a->ct;a->cl[3]=(u64)a->ct>>32;
  mw32(a->r+0x10,~0u);mw32(a->r+0x30,~0u);mb();mw32(a->r+0x38,1);
  bool ok=WAIT(!(mr32(a->r+0x38)&1)||(mr32(a->r+0x10)>>30&1)||GONE(a),ms);a->late=!ok||GONE(a);
  if(ok&&!(mr32(a->r+0x10)>>30&1)&&!(mr32(a->r+0x20)&1))return true;
  // Fehler: Port neu starten
  mw32(a->r+0x18,mr32(a->r+0x18)&~1u);WAIT(!(mr32(a->r+0x18)>>15&1),500);mw32(a->r+0x30,~0u);mw32(a->r+0x10,~0u);mw32(a->r+0x18,mr32(a->r+0x18)|1);return false;}
static bool a_rw(struct blk*b,u64 l,u32 n,void*d,bool w){struct ap*a=b->priv;int late=0;for(int i=0;i<3&&late<2;i++){u64 t=now_us();if(acmd(a,w?0x35:0x25,l/(b->ssize/SECT),n/(b->ssize/SECT),d,n*SECT,w,blk_quick?8000:10000)){b->hung=false;return true;}if(a->late)late+=blk_quick&&now_us()-t>5000000?2:1;}b->hung=late>1;return false;}
static bool a_pkt(struct blk*b,const u8*q,int ql,void*d,u32 len,bool w){(void)ql;struct ap*a=b->priv;
  a->pkt=q;bool ok=acmd(a,0xA0,0,0,d,len,w,15000);a->pkt=0;
  if(!ok&&q[0]!=3){static u8 sn[32] __attribute__((aligned(32)));static const u8 rs[16]={3,0,0,0,18};a_pkt(b,rs,6,sn,18,false);}return ok;}
static bool cd_rw(struct blk*b,u64 l,u32 n,void*d,bool w){return scsi_rw(b,l,n,d,w,a_pkt);}static bool cd_fl(struct blk*b){(void)b;return true;}
static void cd_ref(struct blk*b){scsi_cap(b,a_pkt);}
static bool a_fl(struct blk*b){struct ap*a=b->priv;bool ok=acmd(a,0xEA,0,0,0,0,false,blk_quick?15000:30000);b->hung=a->late;return ok;}
// SMART: Der Datenträger beurteilt sich selbst (DAh), dazu kommen seine Einzelwerte (D0h). Die Nummern der Werte sind nicht genormt, aber üblich
static bool a_smart(struct ap*a,u8 feat,void*d){a->feat=feat;bool ok=acmd(a,0xB0,0xC24F00,d?1:0,d,d?512:0,false,3000);a->feat=0;return ok;}
static bool a_health(struct blk*b,struct health*h){struct ap*a=b->priv;static u8 d[512] __attribute__((aligned(512)));
  if(!a_smart(a,0xDA,0))return false;u8 m=a->fis[0x45],g=a->fis[0x46];h->bad=m==0xF4&&g==0x2C;
  if(!a_smart(a,0xD0,d))return false;u8 s=0;for(int i=0;i<512;i++)s+=d[i];if(s)return true;     // Prüfsumme stimmt nicht: nur das Urteil zählt
  int t2=-1;for(int i=0;i<30;i++){u8*e=d+2+12*i;u32 raw=e[5]|e[6]<<8|e[7]<<16|(u32)e[8]<<24;switch(e[0]){
    case 5:h->wait=raw;break;case 9:h->hours=raw&0xFFFFFF;break;case 197:h->err+=raw;break;
    case 194:if(e[5]&&e[5]<120)h->temp=e[5];break;case 190:if(e[5]&&e[5]<120)t2=e[5];break;
    case 177:case 231:case 233:if(a->ssd&&e[3]<=100&&100-e[3]>h->used)h->used=100-e[3];break;}}
  if(h->temp<0)h->temp=t2;return true;}
void ahci_probe(struct pcidev*d){
  pci_enable(d);u64 h=pci_bar(d,5);if(!h)return;map_phys(h,0x1100,MAP_UC);
  if(mr32(h+0x24)&1){mw32(h+0x28,mr32(h+0x28)|2);WAIT(!(mr32(h+0x28)&1),2000);}
  mw32(h+4,mr32(h+4)|1u<<31);u32 pi=mr32(h+0xC);
  mw32(h+4,mr32(h+4)|1);if(!WAIT(!(mr32(h+4)&1),1000)){kprintf("SATA: Controller antwortet nicht\n");return;}
  mw32(h+4,1u<<31);if(!mr32(h+0xC))mw32(h+0xC,pi);
  for(int p=0;p<32;p++)if(pi>>p&1)mw32(h+0x100+p*0x80+0x18,mr32(h+0x100+p*0x80+0x18)|6);
  udelay(50000);
  for(int p=0;p<32;p++){if(!(pi>>p&1))continue;u64 r=h+0x100+p*0x80;
    if(!WAIT((mr32(r+0x28)&15)==3,(mr32(r+0x28)&15)?1000:30))continue;
    mw32(r+0x18,mr32(r+0x18)&~0x11u);WAIT(!(mr32(r+0x18)&0xC000),500);
    struct ap*a=palloc(1);a->r=r;a->cl=palloc(1);a->fis=(u8*)a->cl+1024;a->ct=palloc(1);
    mw64(r,(u64)a->cl);mw64(r+8,(u64)a->fis);mw32(r+0x30,~0u);mw32(r+0x18,mr32(r+0x18)|0x10);
    WAIT(!(mr32(r+0x20)&0x88),5000);mw32(r+0x18,mr32(r+0x18)|1);udelay(1000);
    u32 sig=mr32(r+0x24);bool cd=sig==0xEB140101;
    u16*id=palloc(1);if(!acmd(a,cd?0xA1:0xEC,0,0,id,512,false,5000))continue;
    struct blk*b=palloc(1);b->bus="SATA";b->priv=a;b->rw=a_rw;b->flush=a_fl;b->maxsect=256;b->port=p;
    if(cd){b->kind=BK_CD;b->bus="CD";b->rw=cd_rw;b->flush=cd_fl;b->refresh=cd_ref;b->maxsect=64;b->ssize=2048;mw32(r+0x18,mr32(r+0x18)|1<<24);idstr(b->model,(u8*)(id+27),40,true);cd_ref(b);blk_add(b);continue;}
    if(!(id[83]>>10&1)||!*(u64*)(id+100))continue;
    idstr(b->model,(u8*)(id+27),40,true);b->ssize=(id[106]&0xC000)==0x4000&&(id[106]>>12&1)?*(u32*)(id+117)*2:512;if(!blk_size(b,*(u64*)(id+100)))continue;
    a->ssd=id[217]==1;if((id[82]&1)&&((id[85]&1)||a_smart(a,0xD8,0)))b->health=a_health;blk_add(b);}
}
// ---- NVMe
struct nq{u32*sq;volatile u32*cq;u32 t,h,ph,n;u64 sdb,cdb;bool late;};
struct nv{struct nq a,io;u64*prp;u32 ns;};
static bool ncmd(struct nq*q,u32 op,u32 ns,u64 p1,u64 p2,u32 d10,u32 d11,u32 d12,u32 ms){
  static u16 cid;u32*c=q->sq+q->t*16;memset(c,0,64);c[0]=op|(u32)++cid<<16;c[1]=ns;*(u64*)(c+6)=p1;*(u64*)(c+8)=p2;c[10]=d10;c[11]=d11;c[12]=d12;
  mb();q->t=(q->t+1)%q->n;mw32(q->sdb,q->t);q->late=false;u64 csts=(q->sdb&~0xFFFul)-0x1000+0x1C;
  for(;;){volatile u32*e=q->cq+q->h*4;
    if(!WAIT((e[3]>>16&1)==q->ph,20)&&((mr32(csts)&3)!=1||!WAIT((e[3]>>16&1)==q->ph,ms))){q->late=true;return false;}      // Bit 1: Der Controller meldet einen schweren Fehler. Ausgebaut liest sich alles als ~0
    u32 s=e[3];if(++q->h==q->n){q->h=0;q->ph^=1;}mw32(q->cdb,q->h);
    if((s&0xFFFF)==cid)return !(s>>17);}}
static bool n_rw(struct blk*b,u64 l,u32 n,void*d,bool w){struct nv*v=b->priv;u64 p=(u64)d;u32 pg=(n*SECT+PAGE-1)/PAGE;u64 p2=0;
  if(pg==2)p2=p+PAGE;else if(pg>2){for(u32 i=1;i<pg;i++)v->prp[i-1]=p+i*PAGE;p2=(u64)v->prp;}
  u32 z=b->ssize/SECT;l/=z;bool ok=ncmd(&v->io,w?1:2,v->ns,p,p2,l,l>>32,n/z-1,blk_quick?8000:10000);b->hung=v->io.late;return ok;}
static void n_off(struct blk*b){u64 r=(((struct nv*)b->priv)->io.sdb&~0xFFFul)-0x1000;b->hung=true;b->health=0;if(mr32(r+0x1C)!=~0u){mw32(r+0x14,mr32(r+0x14)&~1u);WAIT(!(mr32(r+0x1C)&1),3000);}}
static bool n_fl(struct blk*b){struct nv*v=b->priv;bool ok=ncmd(&v->io,0,v->ns,0,0,0,0,0,blk_quick?15000:30000);b->hung=v->io.late;return ok;}
static bool n_health(struct blk*b,struct health*h){struct nv*v=b->priv;static u8 d[512] __attribute__((aligned(4096)));
  if(!ncmd(&v->a,2,~0u,(u64)d,0,2|127<<16,0,0,3000))return false;
  h->why=d[0]&0x1F;h->bad=(d[0]&0x0D)!=0;int k=d[1]|d[2]<<8;if(k>=233&&k<450)h->temp=k-273;h->used=d[5];
  h->hours=MIN(*(u64*)(d+128),0xFFFFFFFFul);h->err=MIN(*(u64*)(d+160),0xFFFFFFFFul);return true;}
static void nqi(struct nq*q,u64 r,int id,u32 st,u32 n){q->sq=palloc(1);q->cq=palloc(1);q->n=n;q->ph=1;q->sdb=r+0x1000+2*id*st;q->cdb=r+0x1000+(2*id+1)*st;}
void nvme_probe(struct pcidev*d){
  pci_enable(d);u64 r=pci_bar(d,0);if(!r)return;map_phys(r,0x4000,MAP_UC);
  u64 cap=mr32(r)|(u64)mr32(r+4)<<32;u32 st=4<<(cap>>32&15);u32 to=((cap>>24&255)+1)*500;u32 n=MIN((cap&0xFFFF)+1,32ul);
  if(cap>>48&15){kprintf("NVMe: Seitengröße nicht unterstützt\n");return;}
  mw32(r+0x14,mr32(r+0x14)&~1u);if(!WAIT(!(mr32(r+0x1C)&1),to)){kprintf("NVMe: Controller antwortet nicht\n");return;}
  struct nv*v=palloc(1);nqi(&v->a,r,0,st,n);nqi(&v->io,r,1,st,n);v->prp=palloc(1);
  mw32(r+0x24,(n-1)<<16|(n-1));mw64(r+0x28,(u64)v->a.sq);mw64(r+0x30,(u64)v->a.cq);mw32(r+0x14,6<<16|4<<20|1);
  if(!WAIT(mr32(r+0x1C)&1,to)){kprintf("NVMe: Start fehlgeschlagen\n");return;}
  u8*id=palloc(1);if(!ncmd(&v->a,6,0,(u64)id,0,1,0,0,5000))return;
  char model[41];idstr(model,id+24,40,false);u32 mdts=id[77];
  u32*nl=palloc(1);if(!ncmd(&v->a,6,0,(u64)nl,0,2,0,0,5000))return;
  if(!ncmd(&v->a,5,0,(u64)v->io.cq,0,(n-1)<<16|1,1,0,5000)||!ncmd(&v->a,1,0,(u64)v->io.sq,0,(n-1)<<16|1,1<<16|1,0,5000)){kprintf("NVMe: Warteschlange abgelehnt\n");return;}
  for(int i=0;i<4&&nl[i];i++){u8*ns=palloc(1);if(!ncmd(&v->a,6,nl[i],(u64)ns,0,0,0,0,5000))continue;
    struct nv*w=v;if(i){w=palloc(1);kprintf("NVMe: weiterer Namensraum %u wird nicht genutzt\n",nl[i]);continue;}
    w->ns=nl[i];struct blk*b=palloc(1);memcpy(b->model,model,41);b->bus="NVMe";b->priv=w;b->rw=n_rw;b->flush=n_fl;
    u8*lf=ns+128+(ns[26]&15)*4;if(lf[0]|lf[1]){kprintf("NVMe: %s ist mit Zusatzdaten je Block formatiert und wird nicht genutzt\n",model);continue;}
    b->ssize=lf[2]<16?1u<<lf[2]:0;if(!blk_size(b,*(u64*)ns))continue;b->maxsect=mdts&&mdts<5?8u<<mdts:256;b->port=i;b->health=n_health;b->off=n_off;blk_add(b);}
}
