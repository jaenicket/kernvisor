// Nachbildung eines AHCI-/SATA-Controllers (HBA) für Gäste, nach der AHCI-1.3.1-Spezifikation.
// Zwei Ports mit je einer Festplatte; die eigentlichen Lese-/Schreibzugriffe laufen über disk_rw wie bei IDE.
// Für Systeme mit AHCI-Treiber (Windows, Linux) als moderne Alternative zur IDE-Festplatte.
#include "vmdev.h"
#define APORTS 2
#define ABUF 65536u
#define PREG(o) (0x100+(o))                          // Lage der Portregister im ABAR

static void ahci_irq(struct vm*v){struct ahci*a=&v->ah;u32 is=0;
  for(int p=0;p<APORTS;p++)if(a->p[p].is&a->p[p].ie)is|=1u<<p;
  a->is=is;pline(v,P_VBLK,(a->ghc&2)&&is);}

void ahci_reset(struct vm*v){struct ahci*a=&v->ah;u8*b=a->buf;u64 ab=a->abar;memset(a,0,sizeof*a);a->buf=b;a->abar=ab;   // abar bleibt: der GHC.HR-Softwarereset (Linux) setzt den HBA zurück, nicht die PCI-Adresse
  if(!a->buf)a->buf=palloc(ABUF/PAGE);
  for(int p=0;p<APORTS;p++){struct ahcip*pp=&a->p[p];pp->sig=0x00000101;pp->tfd=0x7F;      // noch kein Gerät bereit
    if(v->d[p].sect){pp->ssts=0x123;pp->sig=0x00000101;pp->tfd=0x50;}else pp->ssts=0;}}

// IDENTIFY-DEVICE-Daten für die Platte an einem Port
static void ahci_ident(struct vm*v,int dv,u16*w){memset(w,0,512);u64 n=v->d[dv].sect;u32 cy=MIN(n/1008,16383ul),l28=MIN(n,0xFFFFFFFul);
  static const char m[]="KernVisor SATA-Festplatte               ",f[]="0.10    ";char s[24];
  const u8*mac=store.vm[v->idx].mac;snprintf(s,sizeof s,"KV%02X%02X%02X%02X          ",mac[2],mac[3],mac[4],mac[5]);if(dv)memcpy(s+10,"-2",2);
#define SW(o,t,k) for(int i=0;i<k;i++)w[o+i]=t[i*2]<<8|t[i*2+1]
  w[0]=0x40;w[1]=w[54]=cy;w[3]=w[55]=16;w[6]=w[56]=63;SW(10,s,10);SW(23,f,4);SW(27,m,20);
  w[47]=0x8010;w[49]=0xF00;w[50]=0x4000;w[51]=w[52]=0x200;w[53]=7;*(u32*)(w+57)=cy*1008;w[59]=0x110;*(u32*)(w+60)=l28;
  w[63]=0x407;w[64]=3;for(int i=65;i<69;i++)w[i]=120;w[75]=0x1F;w[76]=0x10E;w[80]=0x7E;w[82]=0x4020;w[83]=0x7400;w[84]=0x4000;
  w[85]=0x4020;w[86]=0x3400;w[87]=0x4000;w[88]=0x3F;w[93]=0x600B;*(u64*)(w+100)=n;}

// Streut/sammelt die Nutzdaten über die PRDT-Einträge der Befehlstabelle (ctba+0x80)
static bool ahci_xfer(struct vm*v,int dv,u64 ctba,int prdtl,u64 lba,u32 secs,bool wr){
  u8*buf=v->ah.buf;u64 cur=lba;u32 left=secs;
  for(int e=0;e<prdtl&&left;e++){u8 pe[16];if(!gcopy(v,ctba+0x80+e*16,pe,16,false))return false;
    u64 adr=*(u32*)pe|(u64)*(u32*)(pe+4)<<32;u32 bytes=(*(u32*)(pe+12)&0x3FFFFF)+1;u32 moved=0;
    while(moved<bytes&&left){u32 nsec=MIN(left,ABUF/512);u32 chunk=MIN(bytes-moved,nsec*512);nsec=chunk/512;if(!nsec)break;
      if(wr){if(!gcopy(v,adr+moved,buf,nsec*512,false)||!disk_rw(v,dv,cur,nsec,buf,true))return false;}
      else{if(!disk_rw(v,dv,cur,nsec,buf,false)||!gcopy(v,adr+moved,buf,nsec*512,true))return false;}
      cur+=nsec;left-=nsec;moved+=nsec*512;}}
  return left==0;}

// Legt die Antwort-FIS (D2H) ab und schließt den Befehl in Slot ab
static void ahci_done(struct vm*v,int port,int slot,u8 st,u8 err){struct ahcip*pp=&v->ah.p[port];pp->tfd=err?0x51:st;
  if(pp->fb){u8 d[20];memset(d,0,sizeof d);d[0]=0x34;d[1]=0x40;d[2]=pp->tfd;d[3]=err;if(gcopy(v,pp->fb+0x40,d,20,true)){}}
  pp->is|=1|(err?1u<<30:0);pp->ci&=~(1u<<slot);pp->sact&=~(1u<<slot);ahci_irq(v);}

// Trägt die Zahl der übertragenen Bytes in den Befehlskopf ein (PRDBC). Die UEFI-Firmware prüft sie nach jedem Lesen im PIO-Verfahren und
// verwirft die Festplatte, wenn sie fehlt. Beim PIO-Verfahren kommt die PIO-Setup-FIS dazu.
static void ahci_moved(struct vm*v,int port,int slot,u32 n,bool pio,bool in){struct ahcip*pp=&v->ah.p[port];gcopy(v,pp->clb+(u64)slot*32+4,&n,4,true);
  if(!pio)return;u8 d[20];memset(d,0,sizeof d);d[0]=0x5F;d[1]=in?0x60:0x40;d[2]=0x58;d[15]=0x50;*(u16*)(d+16)=n>8192?8192:n;
  if(pp->fb)gcopy(v,pp->fb+0x20,d,20,true);pp->is|=2;}

static void ahci_cmd(struct vm*v,int port,int slot){struct ahcip*pp=&v->ah.p[port];int dv=port;
  if(!v->d[dv].sect){ahci_done(v,port,slot,0x51,4);return;}
  u8 h[32];if(!gcopy(v,pp->clb+(u64)slot*32,h,32,false)){ahci_done(v,port,slot,0x51,4);return;}
  int prdtl=h[2]|h[3]<<8;u64 ctba=*(u32*)(h+8)|(u64)*(u32*)(h+12)<<32;
  u8 fis[64];if(!gcopy(v,ctba,fis,64,false)||fis[0]!=0x27){ahci_done(v,port,slot,0x51,4);return;}
  u8 cmd=fis[2];bool ext=cmd==0x25||cmd==0x35||cmd==0x24||cmd==0x34||cmd==0x42||cmd==0xEA,pio=(cmd&0xEB)==0x20,wr=cmd==0x35||cmd==0xCA||cmd==0x30||cmd==0x34;
  u64 lba=fis[4]|(u64)fis[5]<<8|(u64)fis[6]<<16|(ext?(u64)fis[8]<<24|(u64)fis[9]<<32|(u64)fis[10]<<40:(u64)(fis[7]&0xF)<<24);
  u32 cnt=ext?(fis[12]|fis[13]<<8):fis[12];if(cnt==0)cnt=ext?65536:256;
  switch(cmd){
    case 0xEC:{u16 w[256];ahci_ident(v,dv,w);u8 pe[16];if(prdtl&&gcopy(v,ctba+0x80,pe,16,false)){u64 adr=*(u32*)pe|(u64)*(u32*)(pe+4)<<32;u32 n=MIN((*(u32*)(pe+12)&0x3FFFFF)+1,512u);gcopy(v,adr,w,n,true);ahci_moved(v,port,slot,n,true,true);}ahci_done(v,port,slot,0x50,0);break;}
    case 0x25:case 0xC8:case 0x20:case 0x24:case 0x35:case 0xCA:case 0x30:case 0x34:                                 // lesen und schreiben, DMA und PIO
      if(lba+cnt>v->d[dv].sect||!ahci_xfer(v,dv,ctba,prdtl,lba,cnt,wr)){ahci_done(v,port,slot,0x51,0x40);break;}
      ahci_moved(v,port,slot,cnt*512,pio,!wr);ahci_done(v,port,slot,0x50,0);break;
    case 0x40:case 0x42:if(lba+cnt>v->d[dv].sect)ahci_done(v,port,slot,0x51,0x10);else ahci_done(v,port,slot,0x50,0);break;   // nur prüfen
    case 0xE7:case 0xEA:disk_flush(v,dv);ahci_done(v,port,slot,0x50,0);break;
    case 0xEF:case 0xC6:case 0x06:case 0x91:case 0x10:ahci_done(v,port,slot,0x50,0);break;        // Merkmale setzen, Mehrfachblock, DSM, Parameter, Nullstellen: bestätigen
    default:ahci_done(v,port,slot,0x51,4);}                                                         // unbekannt: abgewiesen (ABRT)
}

u32 ahci_r(struct vm*v,u32 o){struct ahci*a=&v->ah;
  if(o<0x100){switch(o){case 0x00:return (APORTS-1)|31u<<8|2u<<20|1u<<31;         // CAP: Ports, 32 Befehlsslots, 3 Gbit/s, 64-Bit-Adressen
    case 0x04:return a->ghc;case 0x08:return a->is;case 0x0C:return (1u<<APORTS)-1;case 0x10:return 0x00010301;default:return 0;}}
  int p=(o-0x100)/0x80,r=(o-0x100)%0x80;if(p>=APORTS)return 0;struct ahcip*pp=&a->p[p];
  switch(r){case 0x00:return pp->clb;case 0x04:return pp->clb>>32;case 0x08:return pp->fb;case 0x0C:return pp->fb>>32;
    case 0x10:return pp->is;case 0x14:return pp->ie;case 0x18:return (pp->cmd&~0xC000u)|((pp->cmd&1)?0x8000:0)|((pp->cmd&0x10)?0x4000:0);
    case 0x20:return pp->tfd;case 0x24:return pp->sig;case 0x28:return pp->ssts;case 0x2C:return pp->sctl;case 0x30:return pp->serr;case 0x34:return pp->sact;case 0x38:return pp->ci;default:return 0;}}

void ahci_w(struct vm*v,u32 o,u32 x){struct ahci*a=&v->ah;
  if(o<0x100){switch(o){case 0x04:if(x&1){ahci_reset(v);return;}a->ghc=x&0x80000002u;ahci_irq(v);break;case 0x08:/*RWC, Portbits*/break;}return;}
  int p=(o-0x100)/0x80,r=(o-0x100)%0x80;if(p>=APORTS)return;struct ahcip*pp=&a->p[p];
  switch(r){case 0x00:pp->clb=(pp->clb&~0xFFFFFFFFul)|(x&~0x3FFu);break;case 0x04:pp->clb=(u32)pp->clb|(u64)x<<32;break;
    case 0x08:pp->fb=(pp->fb&~0xFFFFFFFFul)|(x&~0xFFu);break;case 0x0C:pp->fb=(u32)pp->fb|(u64)x<<32;break;
    case 0x10:pp->is&=~x;ahci_irq(v);break;case 0x14:pp->ie=x;ahci_irq(v);break;case 0x18:pp->cmd=x;break;
    case 0x2C:pp->sctl=x;if((x&0xF)==0&&v->d[p].sect){pp->ssts=0x123;pp->serr=0;}break;
    case 0x30:pp->serr&=~x;break;case 0x34:pp->sact|=x;break;
    case 0x38:pp->ci|=x;if(pp->cmd&1)for(int s=0;s<32;s++)if((x>>s)&1)ahci_cmd(v,p,s);break;}}
