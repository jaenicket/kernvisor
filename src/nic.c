// Netzwerkkarten: Intel PRO/1000 bis I226 und Realtek 8139C+/8169/8168, abgefragt ohne Interrupts
#include "kv.h"
struct nic*nics[4];int nnics;
#define NR 256
struct ring{u32*d;u8*buf;u32 i;};
struct nx{u64 r;u32 rb,tb;bool adv,cp,an;u64 t0;struct ring rx,tx;};
static void ring(struct ring*q){q->d=palloc(1);q->buf=(u8*)frame_alloc();if(!q->buf)panic("Kein Speicher für die Netzwerkkarte");q->i=0;}
static u8*bufp(struct ring*q,u32 i){return q->buf+i*2048;}
static void add(struct pcidev*d,struct nic*n,const char*nm){
  snprintf(n->name,sizeof n->name,"%s %04x:%04x",nm,d->vendor,d->device);nics[nnics++]=n;
  kprintf("Netzwerk %d: %s, MAC %02x:%02x:%02x:%02x:%02x:%02x\n",nnics,n->name,n->mac[0],n->mac[1],n->mac[2],n->mac[3],n->mac[4],n->mac[5]);}
// ---- Intel
static bool i_link(struct nic*n){struct nx*x=n->priv;if(mr32(x->r+8)>>1&1)return true;
  if(x->adv&&!x->an&&now_us()>x->t0){x->an=true;mw32(x->r+0x20,1<<26|1<<21|0x1200);}return false;}      // Aushandlung einmal anstoßen
static bool i_tx(struct nic*n,const void*f,u32 l){
  struct nx*x=n->priv;struct ring*q=&x->tx;u32*d=q->d+q->i*4;
  if(d[2]&&!WAIT(((volatile u32*)d)[3]&1,2))return false;                 // Ring voll: Paket verwerfen
  memcpy(bufp(q,q->i),f,l);*(u64*)d=(u64)bufp(q,q->i);
  if(x->adv){d[3]=l<<14;barrier();d[2]=l|3<<20|0x2B000000;}else{d[3]=0;barrier();d[2]=l|0x0B000000;}
  mb();q->i=(q->i+1)%NR;mw32(x->r+x->tb+0x18,q->i);return true;}
static u32 i_rx(struct nic*n,u8*b){
  struct nx*x=n->priv;struct ring*q=&x->rx;volatile u32*d=q->d+q->i*4;u32 l=0;
  if(x->adv){u32 s=d[2];if(!(s&1))return 0;barrier();if((s&2)&&!(s>>31))l=d[3]&0xFFFF;}
  else{u32 s=d[3];if(!(s&1))return 0;barrier();if((s&2)&&!(s>>8&0x97))l=d[2]&0xFFFF;}
  if(l>1518)l=0;if(l)memcpy(b,bufp(q,q->i),l);
  *(volatile u64*)d=(u64)bufp(q,q->i);d[2]=d[3]=0;mb();mw32(x->r+x->rb+0x18,q->i);q->i=(q->i+1)%NR;return l?l:1;}
static int i_type(u32 d){                          // 1 = klassische Reihe, 2 = igb, 3 = igc
  static const u16 igc[]={0x15F2,0x15F3,0x125B,0x125C,0x125D,0x3100,0x3101,0x5502},igb[]={0x10A7,0x10A9,0x10C9,0x10D6,0x10E6,0x10E7,0x10E8,0x150A,0x150D,0x150E,0x150F,0x1510,0x1511,0x1516,0x1518,0x1521,0x1522,0x1523,0x1524,0x1526,0x1527,0x1546,0x157B,0x157C,0x1F40,0x1F41,0x1F45},
   e[]={0x1501,0x1502,0x1503,0x150C,0x1525,0x153A,0x153B,0x1559,0x155A,0x156F,0x1570,0x15A0,0x15A1,0x15A2,0x15A3,0x15B7,0x15B8,0x15B9,0x15D6,0x15D7,0x15D8,0x15E3,0x0D4C,0x0D4D,0x0D4E,0x0D4F,0x0D53,0x0D55,0x1A1C,0x1A1D,0x1A1E,0x1A1F,0x550A,0x550B,0x550C,0x550D,0x550E,0x550F,0x10D3,0x10EA,0x10EB,0x10EF,0x10F0,0x10F5,0x10F6,0x10A4,0x10A5,0x10B9,0x10BA,0x10BB,0x10BC,0x10BD,0x10BF,0x10C0,0x10C2,0x10C3,0x10C4,0x10C5,0x10CB,0x10CC,0x10CD,0x10CE,0x10D5,0x10D9,0x10DA,0x10DE,0x10DF,0x10E5};
  for(u32 i=0;i<sizeof igc/2;i++)if(igc[i]==d)return 3;
  for(u32 i=0;i<sizeof igb/2;i++)if(igb[i]==d)return 2;
  if(d>=0x1533&&d<=0x1539)return 2;
  for(u32 i=0;i<sizeof e/2;i++)if(e[i]==d)return 1;
  return (d>=0x1000&&d<=0x1028&&d!=0x1001)||(d>=0x1049&&d<=0x107D&&d!=0x1048)||(d>=0x108A&&d<=0x109A)||(d>=0x15BB&&d<=0x15BE)||(d>=0x15DF&&d<=0x15E2)||(d>=0x15F4&&d<=0x15FC);}
static void intel(struct pcidev*d,int t){
  pci_enable(d);u64 r=pci_bar(d,0);if(!r)return;map_phys(r,0x20000,MAP_UC);
  mw32(r+0xD8,~0u);mw32(r+0x100,0);mw32(r+0x400,8);udelay(10000);           // Interrupts sperren, Empfang und Versand anhalten
  u32 c=mr32(r);mw32(r,c|1u<<26);udelay(20000);WAIT(!(mr32(r)>>26&1),200);
  mw32(r+0xD8,~0u);mr32(r+0xC0);
  c=mr32(r);c|=1<<6|(t==1?1<<5:0);c&=~(1u<<3|1u<<11|1u<<12|1u<<31);mw32(r,c);udelay(5000);
  struct nic*n=palloc(1);struct nx*x=palloc(1);n->priv=x;x->r=r;x->adv=t>1;x->t0=now_us()+3000000;x->rb=t==3?0xC000:0x2800;x->tb=t==3?0xE000:0x3800;
  u32 lo=mr32(r+0x5400),hi=mr32(r+0x5404);memcpy(n->mac,&lo,4);memcpy(n->mac+4,&hi,2);
  if((!lo&&!(hi&0xFFFF))||(lo&1)){kprintf("Netzwerk: Karte %04x:%04x liefert keine MAC-Adresse\n",d->vendor,d->device);return;}
  mw32(r+0x5400,lo);mw32(r+0x5404,(hi&0xFFFF)|1u<<31);for(int i=0;i<128;i++)mw32(r+0x5200+i*4,0);
  ring(&x->rx);ring(&x->tx);for(u32 i=0;i<NR;i++)*(u64*)(x->rx.d+i*4)=(u64)bufp(&x->rx,i);
  if(x->adv)mw32(r+x->rb+0xC,2|1<<25);
  mw64(r+x->rb,(u64)x->rx.d);mw32(r+x->rb+8,NR*16);mw32(r+x->rb+0x10,0);mw32(r+x->rb+0x18,0);
  mw64(r+x->tb,(u64)x->tx.d);mw32(r+x->tb+8,NR*16);mw32(r+x->tb+0x10,0);mw32(r+x->tb+0x18,0);
  if(x->adv){mw32(r+x->tb+0x28,mr32(r+x->tb+0x28)|1<<25);mw32(r+x->rb+0x28,mr32(r+x->rb+0x28)|1<<25);WAIT(mr32(r+x->rb+0x28)>>25&1,20);}
  else mw32(r+0x410,0x0060200A);
  mw32(r+0x400,1<<1|1<<3|15<<4|0x3F<<12);
  mw32(r+0x100,1<<1|1<<3|1<<4|1<<15|1<<26);mw32(r+x->rb+0x18,NR-1);         // alle Pakete annehmen, der Switch filtert
  n->link=i_link;n->tx=i_tx;n->rx=i_rx;add(d,n,"Intel");}
// ---- Realtek
static u8 mr8(u64 a){return *(volatile u8*)a;}static void mw8(u64 a,u8 v){*(volatile u8*)a=v;}static void mw16(u64 a,u16 v){*(volatile u16*)a=v;}
static bool r_link(struct nic*n){struct nx*x=n->priv;return x->cp?!(mr8(x->r+0x58)&4):mr8(x->r+0x6C)>>1&1;}
static bool r_tx(struct nic*n,const void*f,u32 l){
  struct nx*x=n->priv;struct ring*q=&x->tx;volatile u32*d=q->d+q->i*4;u32 cnt=x->cp?64:NR;
  if(!WAIT(!(d[0]>>31),2))return false;
  memcpy(bufp(q,q->i),f,l);*(volatile u64*)(d+2)=(u64)bufp(q,q->i);d[1]=0;mb();
  d[0]=1u<<31|(q->i==cnt-1?1u<<30:0)|3u<<28|l;mb();q->i=(q->i+1)%cnt;mw8(x->r+(x->cp?0xD9:0x38),0x40);return true;}
static u32 r_rx(struct nic*n,u8*b){
  struct nx*x=n->priv;struct ring*q=&x->rx;volatile u32*d=q->d+q->i*4;u32 s=d[0],cnt=x->cp?64:NR,l=0;if(s>>31)return 0;barrier();
  if((s>>28&3)==3&&!(s>>(x->cp?20:21)&1)){l=s&0x1FFF;l=l>4?l-4:0;if(l>1518)l=0;}
  if(l)memcpy(b,bufp(q,q->i),l);d[1]=0;*(volatile u64*)(d+2)=(u64)bufp(q,q->i);mb();d[0]=1u<<31|(q->i==cnt-1?1u<<30:0)|2047;q->i=(q->i+1)%cnt;return l?l:1;}
static void realtek(struct pcidev*d,bool cp){
  pci_enable(d);u64 r=0;for(int i=0;i<4&&!r;i++){u32 b=pci_r32(d,0x10+i*4);if(b&1)continue;r=b&~15u;if((b>>1&3)==2)r|=(u64)pci_r32(d,0x14+i*4)<<32;}
  if(!r)return;map_phys(r,PAGE,MAP_UC);
  mw16(r+0x3C,0);mw8(r+0x37,0x10);if(!WAIT(!(mr8(r+0x37)&0x10),200)){kprintf("Netzwerk: Realtek-Karte antwortet nicht\n");return;}
  struct nic*n=palloc(1);struct nx*x=palloc(1);n->priv=x;x->r=r;x->cp=cp;for(int i=0;i<6;i++)n->mac[i]=mr8(r+i);
  u32 cnt=cp?64:NR;ring(&x->rx);ring(&x->tx);
  for(u32 i=0;i<cnt;i++){u32*e=x->rx.d+i*4;*(u64*)(e+2)=(u64)bufp(&x->rx,i);e[0]=1u<<31|(i==cnt-1?1u<<30:0)|2047;}
  mw8(r+0x50,0xC0);
  if(cp){mw16(r+0xE0,3);}else{mw16(r+0xE0,*(volatile u16*)(r+0xE0)&0x200?0x208:0x8);mw16(r+0xDA,2047);mw8(r+0xEC,0x3B);mw16(r+0xE2,0);if(d->device!=0x8169)mw32(r+0xF0,mr32(r+0xF0)&~(1u<<19));}
  mw32(r+0x24,(u64)x->tx.d>>32);mw32(r+0x20,(u32)(u64)x->tx.d);mw32(r+0xE8,(u64)x->rx.d>>32);mw32(r+0xE4,(u32)(u64)x->rx.d);
  mw8(r+0x37,0x0C);mw32(r+0x40,3<<24|7<<8);mw32(r+8,~0u);mw32(r+12,~0u);
  mw32(r+0x44,(cp?0:d->device==0x8169?0:1<<15|1<<14)|7<<8|0xF);if(cp)mw16(r+0xE0,3);
  mw8(r+0x50,0);mw16(r+0x3E,0xFFFF);
  n->link=r_link;n->tx=r_tx;n->rx=r_rx;add(d,n,"Realtek");}
// ---- AMD PCnet-PCI (Am79C970), z. B. als Standardkarte in VirtualBox. 32-Bit-Betrieb (DWIO), SWSTYLE 2, abgefragt ohne Interrupts.
static u16 mr16(u64 a){return *(volatile u16*)a;}
#define PR 256                                                 // je 256 Empfangs- und Sende-Beschreibungen, wie bei den übrigen Treibern (Puffer für Dauerlast)
struct pn{u64 r;u32*rd,*td;u8*rb,*tb;u32 ri,ti;};
static void pcsr(struct pn*x,int i,u32 v){mw32(x->r+0x14,i);mw32(x->r+0x10,v);}
static u32 pcsr_r(struct pn*x,int i){mw32(x->r+0x14,i);return mr32(x->r+0x10);}
static void pbcr(struct pn*x,int i,u32 v){mw32(x->r+0x14,i);mw32(x->r+0x1C,v);}
static bool p_link(struct nic*n){(void)n;return true;}         // QEMU meldet die Leitung stets als bereit
static bool p_tx(struct nic*n,const void*f,u32 l){struct pn*x=n->priv;u32*d=x->td+x->ti*4;
  if(d[1]&0x80000000)return false;memcpy(x->tb+x->ti*2048,f,l>2048?2048:l);d[0]=(u32)(u64)(x->tb+x->ti*2048);d[2]=d[3]=0;mb();
  d[1]=0x83000000u|0xF000u|((-l)&0xFFF);mb();x->ti=(x->ti+1)%PR;pcsr(x,0,0x08);return true;}      // OWN|STP|ENP, dann TDMD auslösen
static u32 p_rx(struct nic*n,u8*b){struct pn*x=n->priv;u32*d=x->rd+x->ri*4;if(d[1]&0x80000000)return 0;
  u32 s=d[1],l=0;if(!(s&0x40000000)&&(s&0x03000000)==0x03000000){u32 m=d[2]&0xFFF;l=m>4?m-4:0;if(l>1518)l=0;if(l)memcpy(b,x->rb+x->ri*2048,l);}
  d[2]=0;mb();d[1]=0x8000F000u|((-2048)&0xFFF);mb();x->ri=(x->ri+1)%PR;return l?l:1;}
static void pcnet(struct pcidev*d){
  pci_enable(d);u64 r=0;for(int i=0;i<4&&!r;i++){u32 b=pci_r32(d,0x10+i*4);if(b&1)continue;r=b&~15u;if((b>>1&3)==2)r|=(u64)pci_r32(d,0x14+i*4)<<32;}
  if(!r)return;map_phys(r,PAGE,MAP_UC);
  struct nic*n=palloc(1);struct pn*x=palloc(1);n->priv=x;x->r=r;for(int i=0;i<6;i++)n->mac[i]=mr8(r+i);
  mr16(r+0x14);mw32(r+0x10,0);pcsr(x,0,0x04);pbcr(x,20,2);                         // zurücksetzen, auf 32-Bit (DWIO) und SWSTYLE 2 umschalten, anhalten
  x->rd=palloc(PR*16*2/PAGE);x->td=x->rd+PR*4;x->rb=palloc(PR*2048/PAGE);x->tb=palloc(PR*2048/PAGE);x->ri=x->ti=0;
  if((u64)x->rb>>32||(u64)x->tb>>32||(u64)x->rd>>32){kprintf("Netzwerk: PCnet braucht Speicher unter 4 GB\n");return;}
  for(int i=0;i<PR;i++){x->rd[i*4]=(u32)(u64)(x->rb+i*2048);x->rd[i*4+1]=0x8000F000u|((-2048)&0xFFF);x->rd[i*4+2]=x->rd[i*4+3]=0;
    x->td[i*4]=(u32)(u64)(x->tb+i*2048);x->td[i*4+1]=x->td[i*4+2]=x->td[i*4+3]=0;}
  static u32 ib[7];memset(ib,0,sizeof ib);ib[0]=0x8000|0x80u<<16|0x80u<<24;          // MODE=Promiskuitiv; RLEN/TLEN = 256 Einträge (2^8)
  memcpy((u8*)ib+4,n->mac,6);ib[5]=(u32)(u64)x->rd;ib[6]=(u32)(u64)x->td;             // PADR, danach Adressen der Beschreibungsringe
  if((u64)ib>>32){kprintf("Netzwerk: PCnet braucht Speicher unter 4 GB\n");return;}
  pcsr(x,1,(u32)(u64)ib&0xFFFF);pcsr(x,2,(u32)(u64)ib>>16&0xFFFF);pcsr(x,0,0x01);   // INIT-Block laden
  if(!WAIT(pcsr_r(x,0)&0x100,200)){kprintf("Netzwerk: PCnet antwortet nicht\n");return;}
  pcsr(x,0,0x02);                                                                   // STRT: Empfang und Versand an
  n->link=p_link;n->tx=p_tx;n->rx=p_rx;add(d,n,"AMD PCnet");}
void nic_probe(struct pcidev*d){
  if(nnics==4)return;int t;
  if(d->vendor==0x8086&&(t=i_type(d->device)))intel(d,t);
  else if(d->vendor==0x10EC&&(d->device==0x8168||d->device==0x8169||d->device==0x8161||d->device==0x8136))realtek(d,false);
  else if(d->vendor==0x10EC&&d->device==0x8139&&(pci_r32(d,8)&0xFF)>=0x20)realtek(d,true);
  else if(d->vendor==0x1022&&d->device==0x2000)pcnet(d);
  else kprintf("Netzwerk: Karte %04x:%04x wird noch nicht unterstützt\n",d->vendor,d->device);}
