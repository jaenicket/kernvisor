// PC-Geräte für Gäste mit eigener Firmware: PCI, IDE-CD, VGA, Tastatur, fw_cfg
#include "vmdev.h"
#include "guestacpi.h"
#include "guestsmbios.h"
extern u32 mod_find(const char*);
// ---- PCI-Konfigurationsraum
#define C16(d,r) (*(u16*)(pcfg(v,d)+(r)))
#define C32(d,r) (*(u32*)(pcfg(v,d)+(r)))
static int pdev(struct vm*v){u32 a=v->pcia;if(!(a>>31)||(a>>16&0xFF))return -1;int s=a>>11&31,f=a>>8&7;
  if(s==0&&!f)return P_HOST;if((s==3||s==4)&&!f){if(v->fw==FW_AHCI)return s==3?P_VBLK:-1;return v->d[s-3].sect&&v->fw!=FW_COMPAT?P_DSK(s-3):-1;}if((s==5||s==6)&&!f)return v->n[s-5].on?P_NIC(s-5):-1;if(s==7&&!f&&v->b.on)return P_BAL;if(!v->fw)return -1;
  if(s==1&&f<2)return P_ISA+f;if(s==1&&f==3&&v->uefi)return P_PM;if(s==2&&!f)return P_VGA;return -1;}
static void id(struct vm*v,int d,u32 vd,u32 cls,u8 hdr){C32(d,0)=vd;C32(d,8)=cls;pcfg(v,d)[0xE]=hdr;C32(d,0x2C)=0x11001AF4;}
static void vga_map(struct vm*v){u32 b=(C16(P_VGA,4)&2)?C32(P_VGA,0x10)&0xFF000000:0;if(b==v->vbar)return;
  if(v->vbar)for(int i=0;i<8;i++)npt_map(v,v->vbar+i*FRAME,0);
  if(b>=v->mem&&b<0xFE000000)for(int i=0;i<8;i++)npt_map(v,b+i*FRAME,v->vram[i]);else b=0;
  v->vbar=b;npt_flush(v);}
static void nic_map(struct vm*v,int k){int d=P_NIC(k);u64 b=C16(d,4)&2?C32(d,0x10):0;if(b<v->mem||b>=0xFEC00000)b=0;v->n[k].bar=b;if(b&&!(v->vbar&&b>=v->vbar&&b<v->vbar+(16u<<20))){npt_map(v,b&~(FRAME-1),0);npt_flush(v);}}
static void ahci_map(struct vm*v){if(v->fw!=FW_AHCI)return;u64 b=(C16(P_VBLK,4)&2)?C32(P_VBLK,0x24)&~0x1FFFu:0;if(b<v->mem||b>=0xFEC00000)b=0;v->ah.abar=b;if(b){npt_map(v,b,0);npt_map(v,b+FRAME,0);npt_flush(v);}}      // ABAR (BAR5), 8 KB als MMIO
static int niop(struct vm*v,u16 p,u32*o){for(int k=0;k<2;k++){int d=P_NIC(k);u32 b=C32(d,0x14)&0xFFC0;if(v->n[k].on&&(pcfg(v,d)[4]&1)&&b&&p>=b&&p<b+64){*o=p-b;return k;}}return -1;}   // Intel-Karte an diesem Port
static u32 bmp(struct vm*v){return v->fw==FW_COMPAT&&(v->cfg[P_IDE][4]&1)?C32(P_IDE,0x20)&0xFFF0:0;}
static void pciw(struct vm*v,int d,int r,u8 x){
  if(r==4||r==5){pcfg(v,d)[r]=x&(r==4?7:4);}
  else if(r==0x0C||r==0x0D||r==0x3C||(r>=0x40&&d!=P_PM))pcfg(v,d)[r]=x;
  else if(FW_E1K(v->fw)&&(d==P_NET||d==P_NET2)&&r>=0x10&&r<0x18)pcfg(v,d)[r]=r<0x12?0:r==0x12?x&0xFE:r==0x13?x:r==0x14?(x&0xC0)|1:x;
  else if(v->fw==FW_COMPAT&&d==P_IDE&&r>=0x20&&r<0x24)pcfg(v,d)[r]=r==0x20?(x&0xF0)|1:x;
  else if(v->fw==FW_AHCI&&d==P_VBLK&&r>=0x24&&r<0x28)pcfg(v,d)[r]=r==0x24?0:r==0x25?(x&0xE0):x;      // ABAR, 8 KB ausgerichtet
  else if(r>=0x10&&r<0x14){if(d==P_VBLK||d==P_NET||d==P_VBLK2||d==P_NET2||d==P_BAL)pcfg(v,d)[r]=r==0x10?(x&0x80)|1:x;else if(d==P_VGA)pcfg(v,d)[r]=r==0x13?x:r==0x10?8:0;}}
// ---- IDE: ein oder zwei Festplatten am ersten Kanal, mit PIO und Busmaster-DMA. Wie bei echten Laufwerken landet jeder Registerzugriff bei beiden, Bit 4 von dh wählt das Laufwerk.
#define ABUF 65536u
static void hirq(struct vm*v,bool on){line(v,14,on&&!(v->ata.ctl&2));}
static void hend(struct vm*v,u8 err){struct ata*a=&v->ata;a->err=err;a->st=err?0x51:0x50;a->op=0;a->pos=a->end=a->left=0;a->dma=false;hirq(v,true);}
static bool hnone(struct vm*v){return (v->ata.dh&0x10)&&!v->d[1].sect;}                    // gewählt ist ein Laufwerk, das es nicht gibt
static u64 hsect(struct vm*v){return v->d[v->ata.dv].sect;}
static bool hrw(struct vm*v,u64 l,u32 n,bool wr){return l<hsect(v)&&n<=hsect(v)-l&&disk_rw(v,v->ata.dv,l,n,v->ata.buf,wr);}
static void hnext(struct vm*v){struct ata*a=&v->ata;         // nächster PIO-Block
  if(!a->left){hend(v,0);return;}u32 n=MIN(a->left,(u32)a->blk);if(a->op==1&&!hrw(v,a->lba,n,false)){hend(v,0x40);return;}a->pos=0;a->end=n*512;a->st=0x58;hirq(v,true);}
static void hwrote(struct vm*v){struct ata*a=&v->ata;u32 n=a->end/512;if(!hrw(v,a->lba,n,true)){hend(v,0x40);return;}a->lba+=n;a->left-=n;hnext(v);}
static void hdma(struct vm*v){struct ata*a=&v->ata;if(!a->dma||!(a->bm[0]&1))return;u64 t=*(u32*)(a->bm+4)&~3u;bool wr=a->op==2;u32 fill=0,use=0;
  for(int k=0;k<8192&&a->left;k++){struct{u32 a;u16 n,f;}PACKED d;if(!gcopy(v,t,&d,8,false))break;t+=8;u32 n=d.n?d.n:65536,g=d.a&~1u;
    while(n&&a->left){
      if(!wr&&use==fill){u32 s=MIN(a->left,ABUF/512);if(!hrw(v,a->lba,s,false)){a->bm[2]|=6;hend(v,0x40);return;}fill=s*512;use=0;}
      u32 lim=wr?MIN(a->left*512,ABUF)-use:fill-use,m=MIN(n,lim);if(!gcopy(v,g,a->buf+use,m,!wr))goto bad;g+=m;n-=m;use+=m;
      if(wr){u32 w=MIN(a->left*512,ABUF);if(use==w){if(!hrw(v,a->lba,w/512,true)){a->bm[2]|=6;hend(v,0x40);return;}a->lba+=w/512;a->left-=w/512;use=0;}}
      else if(use==fill){a->lba+=fill/512;a->left-=fill/512;}}
    if(d.f>>15)break;}
bad:if(a->left){a->bm[2]=(a->bm[2]&~1)|6;hend(v,4);return;}
  a->bm[2]=(a->bm[2]&~1)|4;hend(v,0);}
static void hident(struct vm*v){struct ata*a=&v->ata;u16*w=(u16*)a->buf;memset(w,0,512);u64 n=hsect(v);u32 cy=MIN(n/1008,16383ul),l28=MIN(n,0xFFFFFFFul);
  static const char m[]="KernVisor Festplatte                    ",f[]="0.10    ";char s[24];snprintf(s,sizeof s,"KV%02X%02X%02X%02X          ",store.vm[v->idx].mac[2],store.vm[v->idx].mac[3],store.vm[v->idx].mac[4],store.vm[v->idx].mac[5]);if(a->dv)memcpy(s+10,"-2",2);
#define SW(o,t,n) for(int i=0;i<n;i++)w[o+i]=t[i*2]<<8|t[i*2+1]
  w[0]=0x40;w[1]=w[54]=cy;w[3]=w[55]=16;w[6]=w[56]=63;SW(10,s,10);SW(23,f,4);SW(27,m,20);w[47]=0x8010;w[49]=0xF00;w[50]=0x4000;w[51]=w[52]=0x200;w[53]=7;*(u32*)(w+57)=cy*1008;w[59]=0x100|a->mult[a->dv];*(u32*)(w+60)=l28;w[63]=0x407;w[64]=3;for(int i=65;i<69;i++)w[i]=120;
  w[80]=0x7E;w[82]=0x4020;w[83]=0x7400;w[84]=0x4000;w[85]=0x4020;w[86]=0x3400;w[87]=0x4000;w[88]=0x3F;w[93]=0x600B;*(u64*)(w+100)=n;
  a->op=1;a->left=1;a->lba=~0ul;a->pos=0;a->end=512;a->st=0x58;hirq(v,true);}
static void hcmd(struct vm*v,u8 c){struct ata*a=&v->ata;if(hnone(v))return;a->dv=a->dh>>4&1;a->err=0;bool x=c==0x24||c==0x25||c==0x29||c==0x34||c==0x35||c==0x39||c==0x42||c==0xEA||c==0x27;
  u32 n;if(x){n=a->ns?a->ns:65536;a->lba=(a->l[0]&255)|(a->l[1]&255)<<8|(a->l[2]&255)<<16|(u64)(a->l[0]>>8)<<24|(u64)(a->l[1]>>8)<<32|(u64)(a->l[2]>>8)<<40;}
  else{n=a->ns&255?a->ns&255:256;u32 s=a->l[0]&255,cy=(a->l[1]&255)|(a->l[2]&255)<<8;a->lba=a->dh&0x40?s|cy<<8|(a->dh&15u)<<24:(u64)(cy*16+(a->dh&15))*63+s-1;}
  int m=0;switch(c){
  case 0xEC:hident(v);return;
  case 0x20:case 0x21:case 0x24:case 0xC4:case 0x29:m=1;break;case 0x30:case 0x31:case 0x34:case 0xC5:case 0x39:m=2;break;
  case 0xC8:case 0xC9:case 0x25:m=5;break;case 0xCA:case 0xCB:case 0x35:m=6;break;
  case 0x40:case 0x41:case 0x42:hend(v,a->lba<hsect(v)&&n<=hsect(v)-a->lba?0:0x10);return;
  case 0xC6:if((a->ns&255)&&(a->ns&255)<=16&&!(a->ns&(a->ns-1)))a->mult[a->dv]=a->ns;else{hend(v,4);return;}hend(v,0);return;
  case 0xE7:case 0xEA:hend(v,disk_flush(v,a->dv)?0:4);return;
  case 0xF8:case 0x27:{u64 e=(c==0xF8?MIN(hsect(v),0xFFFFFFFul):hsect(v))-1;a->l[0]=(e&255)|(e>>24&255)<<8;a->l[1]=(e>>8&255)|(e>>32&255)<<8;a->l[2]=(e>>16&255)|(e>>40&255)<<8;if(c==0xF8)a->dh=(a->dh&0xF0)|(e>>24&15);hend(v,0);return;}
  case 0xEF:case 0x91:case 0x10:case 0x70:case 0xE0:case 0xE1:case 0xE2:case 0xE3:case 0xE6:hend(v,0);return;case 0xE5:a->ns=0xFF;hend(v,0);return;
  case 0x90:a->l[0]=1;a->ns=1;a->l[1]=a->l[2]=0;hend(v,0);a->err=1;return;
  default:hend(v,4);return;}
  if(a->lba>=hsect(v)||n>hsect(v)-a->lba){hend(v,0x10);return;}
  a->left=n;a->op=m&3;if(m&4){a->dma=true;a->st=0x58;hdma(v);return;}
  a->blk=c==0xC4||c==0x29||c==0xC5||c==0x39?a->mult[a->dv]:1;
  if(m==1)hnext(v);else{a->pos=0;a->end=MIN(n,(u32)a->blk)*512;a->st=0x58;}}
static void hread(struct vm*v){struct ata*a=&v->ata;if(a->lba==~0ul){a->op=0;a->left=0;a->pos=a->end=0;a->st=0x50;return;}a->lba+=a->end/512;a->left-=a->end/512;if(a->left)hnext(v);else{a->op=0;a->pos=a->end=0;a->st=0x50;}}
u32 pc_hdrw(struct vm*v,u64 g,u32 n,bool wr){struct ata*a=&v->ata;if(!v->dev||a->dma||a->op!=(wr?2:1)||a->pos>=a->end)return 0;n=MIN(n,a->end-a->pos);gcopy(v,g,a->buf+a->pos,n,!wr);a->pos+=n;if(a->pos>=a->end){if(wr)hwrote(v);else hread(v);}return n;}
static u32 hd_r(struct vm*v,int r,int sz){struct ata*a=&v->ata;if(!r){u32 x=0;if(a->op!=1||a->dma||a->pos>=a->end)return 0;memcpy(&x,a->buf+a->pos,sz);a->pos+=sz;if(a->pos>=a->end)hread(v);return x;}
  if(hnone(v)&&r!=6)return 0;int h=a->ctl&0x80?8:0;switch(r){case 1:return a->err;case 2:return (u8)(a->ns>>h);case 3:case 4:case 5:return (u8)(a->l[r-3]>>h);case 6:return a->dh|0xA0;default:hirq(v,false);return a->st;}}
static void hd_w(struct vm*v,int r,u32 x,int sz){struct ata*a=&v->ata;if(!r){if(a->op!=2||a->dma||a->pos>=a->end)return;memcpy(a->buf+a->pos,&x,sz);a->pos+=sz;if(a->pos>=a->end)hwrote(v);return;}
  a->ctl&=0x7F;switch(r){case 1:a->feat=x;break;case 2:a->ns=a->ns<<8|(x&255);break;case 3:case 4:case 5:a->l[r-3]=a->l[r-3]<<8|(x&255);break;case 6:a->dh=x;break;case 7:hirq(v,false);hcmd(v,x);}}
static void hd_reset(struct ata*a){a->st=0x50;a->err=1;a->ns=1;a->l[0]=1;a->l[1]=a->l[2]=0;a->dh=0;a->op=0;a->dma=false;a->pos=a->end=a->left=0;a->mult[0]=a->mult[1]=16;}
static void bm_w(struct vm*v,u32 o,u32 x,int sz){u8*b=v->ata.bm;for(int i=0;i<sz&&o<16;i++,o++,x>>=8){u8 y=x;
  if((o&7)==0){b[o]=y&9;if(y&1)b[o+2]|=1;else b[o+2]&=~1;if(o==0)hdma(v);}else if((o&7)==2)b[o]=(b[o]&~0x60&~(y&6))|(y&0x60);else if((o&7)>=4)b[o]=y;}}
// ---- IDE: ein ATAPI-CD-Laufwerk am zweiten Kanal
static void ide_irq(struct vm*v,bool on){line(v,15,on&&!(v->ide.ctl&2));}
static void sig(struct ide*d){d->ns=d->lbal=1;d->cyl=0x14;d->cyh=0xEB;}
static void done(struct vm*v,u8 key,u8 asc){struct ide*d=&v->ide;d->key=key;d->asc=asc;d->err=key<<4;d->st=key?0x51:0x50;d->ns=3;d->pkt=false;d->pos=d->end=0;ide_irq(v,true);}
static void phase(struct vm*v){struct ide*d=&v->ide;          // nächster Datenblock zum Gast
  if(d->pos==d->fill){
    if(!d->left){done(v,0,0);return;}
    u32 n=MIN(d->left,16u);if(!v->cd||!blk_rw(v->cd,v->cdlba+d->lba*4,n*4,d->buf,false)){done(v,3,0x11);return;}
    d->lba+=n;d->left-=n;d->fill=n*2048;d->pos=0;}
  u32 k=MIN(d->fill-d->pos,(u32)d->lim);d->end=d->pos+k;d->cyl=k;d->cyh=k>>8;d->ns=2;d->st=0x58;ide_irq(v,true);}
static void reply(struct vm*v,u32 have,u32 alloc){struct ide*d=&v->ide;u32 n=MIN(have,alloc);if(!n){done(v,0,0);return;}d->fill=n;d->pos=0;d->left=0;phase(v);}
static u32 be32(const u8*p){return p[0]<<24|p[1]<<16|p[2]<<8|p[3];}static void pb32(u8*p,u32 x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static void packet(struct vm*v){struct ide*d=&v->ide;u8*c=d->cdb,*b=d->buf;u32 al=c[7]<<8|c[8],tot=v->cdsect/4;
  d->pkt=false;d->lim=d->cyl|d->cyh<<8;if(!d->lim||d->lim==0xFFFF)d->lim=0xFFFE;d->lim&=~1;
  if(c[0]!=0x03&&c[0]!=0x12&&d->ua){d->ua=false;done(v,6,0x28);return;}
  if(!v->cd&&(c[0]==0||c[0]==0x25||c[0]==0x28||c[0]==0xA8||c[0]==0x43||c[0]==0xBE||c[0]==0x51)){done(v,2,0x3A);return;}
  if(c[0]!=0x28&&c[0]!=0xA8)memset(b,0,2048);
  switch(c[0]){
  case 0x00:case 0x1B:case 0x1E:case 0x35:case 0xBB:done(v,0,0);break;
  case 0x03:b[0]=0x70;b[2]=d->key;b[7]=10;b[12]=d->asc;d->key=d->asc=0;reply(v,18,c[4]);break;
  case 0x12:b[0]=5;b[1]=0x80;b[2]=5;b[3]=0x32;b[4]=31;memcpy(b+8,"KERNVIS VIRTUAL CD-ROM  0.10",28);if(c[1]&1){done(v,5,0x24);break;}reply(v,36,c[4]);break;
  case 0x25:pb32(b,tot-1);pb32(b+4,2048);reply(v,8,8);break;
  case 0x28:case 0xA8:{u32 l=be32(c+2),n=c[0]==0x28?al:be32(c+6);if(l>=tot||n>tot-l){done(v,5,0x21);break;}if(!n){done(v,0,0);break;}d->lba=l;d->left=n;d->pos=d->fill=0;phase(v);break;}
  case 0x43:{bool msf=c[1]&2;int f=c[2]&15?c[2]&15:c[9]>>6;if(f==1){b[1]=10;b[2]=b[3]=1;b[5]=0x14;b[6]=1;if(msf)b[10]=2;reply(v,12,al);break;}if(f){done(v,5,0x24);break;}
    b[1]=18;b[2]=b[3]=1;b[5]=0x14;b[6]=1;b[13]=0x14;b[14]=0xAA;u32 e=tot;if(msf){b[10]=2;e+=150;b[17]=e/4500;b[18]=e/75%60;b[19]=e%75;}else pb32(b+16,e);reply(v,20,al);break;}
  case 0x46:pb32(b,8);b[7]=v->cd?8:0;b[8]=0;b[9]=0;b[10]=3;b[11]=4;b[13]=8;b[14]=v->cd?1:0;pb32(b,12);reply(v,16,al);break;
  case 0x4A:b[1]=6;b[2]=4;b[3]=0x10;b[5]=v->cd?2:0;reply(v,8,al);break;
  case 0x51:b[1]=32;b[2]=0x0E;b[3]=b[4]=b[5]=b[6]=1;reply(v,34,al);break;
  case 0x5A:if((c[2]&0x3F)==0x2A){b[1]=26;b[2]=0x70*0+1;b[8]=0x2A;b[9]=18;b[10]=3;b[14]=0x29;reply(v,28,al);}else done(v,5,0x24);break;
  default:done(v,5,0x20);}}
static void ident(struct vm*v){struct ide*d=&v->ide;u16*w=(u16*)d->buf;memset(w,0,512);w[0]=0x85C0;
  static const char m[]="KernVisor CD-ROM                        ",s[]="KV0001              ",f[]="0.10    ";
  SW(10,s,10);SW(23,f,4);SW(27,m,20);w[49]=0x200;w[53]=2;w[64]=3;w[67]=w[68]=120;w[80]=0x1E;
  d->pos=0;d->end=d->fill=512;d->left=0;d->quiet=true;d->st=0x58;d->ns=2;ide_irq(v,true);}
static void ide_cmd(struct vm*v,u8 c){struct ide*d=&v->ide;if(d->dh&0x10)return;d->err=0;
  switch(c){case 0xA0:d->quiet=false;d->pkt=true;d->pos=0;d->st=0x58;d->ns=1;return;case 0xA1:ident(v);return;
  case 0x08:sig(d);d->st=0;d->dh&=~0x10;d->pkt=false;d->pos=d->end=0;return;case 0x90:sig(d);d->err=1;d->st=0x50;ide_irq(v,true);return;
  case 0xEF:d->st=0x50;ide_irq(v,true);return;
  case 0xEC:case 0x20:case 0x21:sig(d);/* fallthrough */
  default:d->err=4;d->st=0x51;ide_irq(v,true);}}
static u32 ide_data(struct vm*v,int sz){struct ide*d=&v->ide;u32 x=0;if(d->pkt||d->pos>=d->end)return 0;memcpy(&x,d->buf+d->pos,sz);d->pos+=sz;
  if(d->pos>=d->end){if(d->pos>d->fill)d->pos=d->fill;if(d->quiet){d->quiet=false;d->st=0x50;d->pos=d->end=0;}else phase(v);}return x;}
u32 pc_cdread(struct vm*v,u64 gpa,u32 n){struct ide*d=&v->ide;if(d->pkt||d->quiet||d->pos>=d->end)return 0;n=MIN(n,d->end-d->pos);gcopy(v,gpa,d->buf+d->pos,n,true);d->pos+=n;if(d->pos>=d->end)phase(v);return n;}
static u32 ide_r(struct vm*v,int r,int sz){struct ide*d=&v->ide;if(!r)return ide_data(v,sz);if(d->dh&0x10&&r!=6)return 0;
  switch(r){case 1:return d->err;case 2:return d->ns;case 3:return d->lbal;case 4:return d->cyl;case 5:return d->cyh;case 6:return d->dh;default:ide_irq(v,false);return d->st;}}
static void ide_w(struct vm*v,int r,u32 x,int sz){struct ide*d=&v->ide;
  if(!r){if(d->pkt){memcpy(d->cdb+d->pos,&x,MIN(sz,(int)(12-d->pos)));d->pos+=sz;if(d->pos>=12)packet(v);}return;}
  switch(r){case 1:d->feat=x;break;case 2:d->ns=x;break;case 3:d->lbal=x;break;case 4:d->cyl=x;break;case 5:d->cyh=x;break;case 6:d->dh=x;break;
    case 7:ide_irq(v,false);ide_cmd(v,x);}}
void pc_media(struct vm*v){                                   // CD einlegen oder auswerfen
  struct vmcfg*c=&store.vm[v->idx];struct isocfg*i=c->iso&&c->iso<=MAXISO?&store.iso[c->iso-1]:0;struct blk*o=v->cd;u64 ol=v->cdlba;
  v->cd=0;if(i&&i->used){v->cd=iso_dev(c->iso-1,&v->cdlba);v->cdsect=i->sect;}if(!v->cd)v->cdsect=0;if(v->cd!=o||v->cdlba!=ol)v->ide.ua=true;}
// ---- Tastaturcontroller 8042
#define AUX 0x100                                           // Byte stammt von der Maus
static void kirq(struct vm*v){bool f=v->kh!=v->kt,m=f&&(v->kq[v->kt%64]&AUX);line(v,1,false);line(v,12,false);line(v,1,f&&!m&&(v->kctr&1));line(v,12,m&&(v->kctr&2));}
static void kput(struct vm*v,u16 c){if(v->kh-v->kt<64)v->kq[v->kh++%64]=c;kirq(v);}
static void kfront(struct vm*v,u8 c){v->kq[--v->kt%64]=c;kirq(v);}
// Tasten wandern wie bei echter Hardware einzeln und mit Abstand in den Controller. Läge dort schon beim Systemstart eine lange Schlange,
// hielte Linux den Controller für defekt und die Tastatur bliebe stumm.
void k_tick(struct vm*v,u64 t){if(v->th==v->tt||v->kh!=v->kt||(v->kctr&0x10)||v->kbwait||v->kwait||t<v->tnext)return;v->tnext=t+1000;kput(v,v->tq[v->tt++%256]);v->vc[0].idle=false;}
void vm_scancode(int i,u8 c,bool ext,bool up){struct vm*v=vms[i];if(!vm_takes(v)||!v->kscan||v->th-v->tt>250)return;if(ext)v->tq[v->th++%256]=0xE0;v->tq[v->th++%256]=c|(up?0x80:0);k_tick(v,now_us());}
// PS/2-Maus mit Rad. Bewegungen werden gesammelt, bis der Gast die vorigen Pakete gelesen hat.
static void mbyte(struct vm*v,u8 c){kput(v,AUX|c);}
static void m_def(struct mouse*m){m->rate=100;m->res=2;m->on=m->remote=false;m->wait=0;m->x=m->y=m->z=0;}
static void m_pkt(struct vm*v){struct mouse*m=&v->ms;int x=MAX(-255,MIN(255,m->x)),y=MAX(-255,MIN(255,m->y)),z=MAX(-7,MIN(7,m->z));m->x-=x;m->y-=y;m->z-=z;m->lbtn=m->btn;
  mbyte(v,8|m->btn|(x<0?16:0)|(y<0?32:0));mbyte(v,x);mbyte(v,y);if(m->id==3)mbyte(v,z);else m->z=0;}
static void m_flush(struct vm*v){struct mouse*m=&v->ms;if(m->on&&!m->remote&&!(v->kctr&0x20)&&(m->x||m->y||m->z||m->btn!=m->lbtn)&&v->kh-v->kt<8)m_pkt(v);}
void vm_mouse(int i,int dx,int dy,int b,int w){struct vm*v=vms[i];if(!vm_takes(v)||!v->fw)return;struct mouse*m=&v->ms;if(!m->on)return;
  if((b&7)!=m->btn&&m->btn!=m->lbtn&&v->kh-v->kt<12)m_pkt(v);          // kurze Klicks nicht verschlucken
  m->x=MAX(-4000,MIN(4000,m->x+dx));m->y=MAX(-4000,MIN(4000,m->y-dy));m->z=MAX(-50,MIN(50,m->z+w));m->btn=b&7;m_flush(v);v->vc[0].idle=false;}
static void m_data(struct vm*v,u8 x){struct mouse*m=&v->ms;
  if(m->wait){u8 w=m->wait;m->wait=0;mbyte(v,0xFA);if(w==0xE8)m->res=x&3;else{m->rate=x;if(m->k0==200&&m->k1==100&&x==80)m->id=3;m->k0=m->k1;m->k1=x;}return;}
  if(x!=0xEB)mbyte(v,0xFA);
  switch(x){case 0xFF:m_def(m);m->id=0;mbyte(v,0xAA);mbyte(v,0);break;case 0xF6:m_def(m);break;case 0xF5:m->on=false;break;case 0xF4:m->on=true;m->x=m->y=m->z=0;break;
  case 0xF3:case 0xE8:m->wait=x;break;case 0xF2:mbyte(v,m->id);break;case 0xF0:m->remote=true;break;case 0xEA:m->remote=false;break;
  case 0xE9:mbyte(v,(m->btn&1)<<2|(m->btn>>1&1)|(m->on?0x20:0)|(m->remote?0x40:0));mbyte(v,m->res);mbyte(v,m->rate);break;case 0xEB:mbyte(v,0xFA);m_pkt(v);break;}}
static void k_cmd(struct vm*v,u8 x){switch(x){case 0xA7:v->kctr|=0x20;break;case 0xA8:v->kctr&=~0x20;break;case 0xA9:kfront(v,0);break;case 0x20:kfront(v,v->kctr);break;case 0x60:case 0xD1:case 0xD2:case 0xD3:case 0xD4:v->kwait=x;break;
  case 0xAA:kfront(v,0x55);break;case 0xAB:kfront(v,0);break;case 0xAD:v->kctr|=0x10;break;case 0xAE:v->kctr&=~0x10;break;case 0xD0:kfront(v,3);break;
  default:if(x>=0xF0&&!(x&1))v->wantreset=true;}}
static void k_data(struct vm*v,u8 x){
  if(v->kwait){u8 w=v->kwait;v->kwait=0;if(w==0x60){v->kctr=x;kirq(v);}else if(w==0xD1&&!(x&1))v->wantreset=true;else if(w==0xD2)kput(v,x);else if(w==0xD3)kput(v,AUX|x);else if(w==0xD4)m_data(v,x);return;}
  v->kctr&=~0x10;
  if(v->kbwait){u8 w=v->kbwait;v->kbwait=0;kput(v,0xFA);if(w==0xF0&&!x)kput(v,0x41);return;}
  switch(x){case 0xED:case 0xF0:case 0xF3:v->kbwait=x;kput(v,0xFA);break;case 0xF2:kput(v,0xFA);kput(v,0xAB);kput(v,0x41);break;
  case 0xF4:case 0xF5:case 0xF6:v->tt=v->th;v->kscan=x!=0xF5;kput(v,0xFA);break;
  case 0xFF:v->kt=v->kh;v->tt=v->th;v->kscan=true;kput(v,0xFA);kput(v,0xAA);break;case 0xEE:kput(v,0xEE);break;default:kput(v,0xFA);}}
// ---- Uhrenbaustein: Zeit vom Host, dazu periodischer Interrupt, Sekundentakt und Alarm
static u8 hrtc(u8 r){outb(0x70,r);return inb(0x71);}
static void rtc_irq(struct vm*v,u8 f){v->cram[12]|=f;if(v->cram[12]&v->cram[11]&0x70)v->cram[12]|=0x80;line(v,8,v->cram[12]>>7);}
void rtc_tick(struct vm*v,u64 t){u8 b=v->cram[11];if(!(b&0x70)){v->rtcn=0;return;}
  if((b&0x40)&&(v->cram[10]&15)){int r=v->cram[10]&15;if(r<3)r+=7;u64 p=(1000000ul<<(r-1))>>15;if(!v->rtcn||v->rtcn+200000<t)v->rtcn=t+p;else if(t>=v->rtcn&&!(v->cram[12]&0x40)){v->rtcn+=p;rtc_irq(v,0x40);}}
  u32 s=t/1000000;if((b&0x30)&&s!=v->rtcs){v->rtcs=s;u8 f=0x10;bool m=true;for(int i=0;i<3;i++){u8 a=v->cram[i*2+1];if(a<0xC0&&a!=hrtc(i*2))m=false;}rtc_irq(v,f|(m?0x20:0));}}
static u8 rtc_r(struct vm*v,u8 i){switch(i){case 1:case 3:case 5:return v->cram[i];case 10:return (hrtc(10)&0x80)|(v->cram[10]&0x7F);case 11:return (v->cram[11]&~6)|(hrtc(11)&6);case 12:{u8 x=v->cram[12];v->cram[12]=0;line(v,8,false);return x;}case 13:return 0x80;}return hrtc(i);}
// ---- ACPI-Energieverwaltung an Port 600: Ereignisse, Ausschalten, Zeitgeber
#define PM_TMR 1
#define PM_PWR 0x100
static u32 pmt(struct vm*v){u64 u=now_us()-v->t0;return u/1000000*3579545+u%1000000*3579545/1000000;}
static void sci(struct vm*v){line(v,9,v->pmsts&v->pmen&(PM_TMR|PM_PWR));}
void pm_tick(struct vm*v,u64 t){bool b=pmt(v)>>31;if(b!=v->pmsb){v->pmsb=b;v->pmsts|=PM_TMR;sci(v);}if(v->downt&&t>v->downt)v->downt=0;}
bool pm_button(struct vm*v){if(!(v->pmen&PM_PWR))return false;v->pmsts|=PM_PWR;sci(v);return true;}   // nur wenn der Gast darauf hört
static u32 pm_r(struct vm*v,u32 o,int sz){u8 r[16]={0};memcpy(r,&v->pmsts,2);memcpy(r+2,&v->pmen,2);u16 c=v->pmcnt|1;memcpy(r+4,&c,2);u32 t=pmt(v),x=0;memcpy(r+8,&t,4);memcpy(&x,r+o,MIN((u32)sz,16-o));return x;}
static void pm_w(struct vm*v,u32 o,u32 x,int sz){for(int i=0;i<sz;i++,o++,x>>=8){u8 b=x;switch(o){
  case 0:v->pmsts&=~b;break;case 1:v->pmsts&=~(b<<8);break;case 2:v->pmen=(v->pmen&0xFF00)|b;break;case 3:v->pmen=(v->pmen&0xFF)|b<<8;break;
  case 4:v->pmcnt=(v->pmcnt&0xFF00)|b;break;case 5:v->pmcnt=(v->pmcnt&0xFF)|(b&0x1F)<<8;if((b&0x20)&&(b>>2&7)==5){v->state=VM_OFF;kprintf("VM %d hat sich heruntergefahren\n",v->idx+1);}break;}}
  sci(v);}
// ---- fw_cfg: so findet SeaBIOS die Grafik-Firmware
static const char*border(struct vm*v){return v->fw==FW_COMPAT?"/pci@i0cf8/ide@1,1/drive@0/disk@0\n/pci@i0cf8/ide@1,1/drive@1/disk@0":v->fw==FW_AHCI?"/pci@i0cf8/pci8086,2922@3/drive@0/disk@0\n/pci@i0cf8/pci8086,2922@3/drive@1/disk@0":"/pci@i0cf8/scsi@3/disk@0,0\n/pci@i0cf8/ide@1,1/drive@1/disk@0";}   // Startreihenfolge für OVMF
static u8 fw_byte(struct vm*v){u32 o=v->fwoff++;u32 m=mod_find("guest-vgabios");u32 rl=m==~0u?0:boot.mod[m].end-boot.mod[m].start;
  switch(v->fwsel){case 0:return o<4?"QEMU"[o]:0;case 1:return o==0;case 3:return o<8?(u8)((v->mem+v->hi)>>(o*8)):0;case 5:case 0xF:return o?0:v->nv;case 0xE:return o==0;
  case 0x19:{static u8 d[4+8*64];memset(d,0,sizeof d);pb32(d+4,rl);d[9]=0x20;memcpy(d+12,"pci1234,1111.rom",16);pb32(d+68,4);d[73]=0x21;memcpy(d+76,"etc/boot-menu-wait",18);
    struct{const char*n;u32 l;}a[3]={{"etc/table-loader",sizeof ga_loader},{"etc/acpi/tables",sizeof ga_tables},{"etc/acpi/rsdp",sizeof ga_rsdp}};bool t=v->uefi&&FWT(store.vm[v->idx].fw);if(t)a[0].l=sizeof gt_loader,a[1].l=sizeof gt_tables;
    for(int i=0;i<3;i++){u8*e=d+132+i*64;pb32(e,a[i].l);e[5]=0x22+i;memcpy(e+8,a[i].n,strlen(a[i].n));}
    int b=5;if(v->uefi||v->fw==FW_AHCI){u8*e=d+132+3*64;pb32(e,strlen(border(v))+1);e[5]=0x25;memcpy(e+8,"bootorder",9);b=6;}   // SeaBIOS findet die AHCI-Platte spät; ohne diese Reihenfolge startet sonst die CD
    u8*e=d+4+b*64;pb32(e,sizeof sm_anchor);e[5]=0x26;memcpy(e+8,"etc/smbios/smbios-anchor",24);
    e+=64;pb32(e,sizeof sm_tables);e[5]=0x27;memcpy(e+8,"etc/smbios/smbios-tables",24);d[3]=b+2;      // SMBIOS-/DMI-Angaben für den Gast
    return o<sizeof d?d[o]:0;}
  case 0x20:return o<rl?((u8*)boot.mod[m].start)[o]:0;case 0x21:return o<4?(u8)(1500u>>(o*8)):0;case 0x22:if(v->uefi&&FWT(store.vm[v->idx].fw))return o<sizeof gt_loader?gt_loader[o]:0;return o<sizeof ga_loader?ga_loader[o]:0;case 0x23:{bool t=v->uefi&&FWT(store.vm[v->idx].fw);u32 cp=t?GT_CPUS:GA_CPUS;if(o>=cp&&o<cp+MAXVC*8u&&(o-cp)/8>=(u32)v->nv){u32 k=(o-cp)%8;if(k==2)return 0xFF;if(k==4)return 0;}if(t)return o<sizeof gt_tables?gt_tables[o]:0;return o<sizeof ga_tables?ga_tables[o]:0;}    // MADT: überzählige Prozessoren abschalten
  case 0x24:if(v->uefi&&FWT(store.vm[v->idx].fw))return o<sizeof gt_rsdp?gt_rsdp[o]:0;return o<sizeof ga_rsdp?ga_rsdp[o]:0;case 0x25:return (v->uefi||v->fw==FW_AHCI)&&o<strlen(border(v))?border(v)[o]:0;
  case 0x26:return o<sizeof sm_anchor?sm_anchor[o]:0;
  case 0x27:{if(o>=SM_T4_CORE&&o<SM_T4_CORE+3)return v->nv;                                             // Kernzahl, aktive Kerne, Threads je VM
    if(o>=SM_T16_CAP&&o<SM_T16_CAP+4)return (u8)(((v->mem+v->hi)>>10)>>((o-SM_T16_CAP)*8));             // Höchstkapazität in KB
    if(o>=SM_T17_SIZE&&o<SM_T17_SIZE+2){u32 mb=(v->mem+v->hi)>>20;if(mb>0x7FFE)mb=0x7FFE;return (u8)(mb>>((o-SM_T17_SIZE)*8));}   // Größe in MB
    return o<sizeof sm_tables?sm_tables[o]:0;}}return 0;}
// ---- VGA mit Bochs-Erweiterung (linearer Bildspeicher)
static u16 dispi_r(struct vm*v){u16 i=v->dix;if(i>10)return 0;if(i==0)return v->dispi[0];if(i==10)return 256;
  if(v->dispi[4]&2){if(i==1)return 2560;if(i==2)return 1600;if(i==3)return 32;}return v->dispi[i];}
static void dispi_w(struct vm*v,u16 x){u16 i=v->dix,*d=v->dispi;if(i==0&&x>=0xB0C0&&x<=0xB0C5)d[0]=x;if(i==0||i>9)return;
  if(i==4){if((x&1)&&!(d[4]&1)){d[6]=d[1];d[8]=d[9]=0;if(!(x&0x80))for(int k=0;k<8;k++)memset((void*)v->vram[k],0,FRAME);}d[4]=x;return;}
  if(i==1&&x>2560)return;if(i==2&&x>1600)return;d[i]=x;if(i==6&&x<d[1])d[6]=d[1];
  if(i==6){u32 bp=(d[3]+7)/8;d[7]=bp&&d[6]?MIN(16u*1048576/(d[6]*bp),65535u):0;}}
static u32 vga_r(struct vm*v,u16 p){switch(p){case 0x3C0:return v->ai;case 0x3C1:return v->attr[v->ai&31];case 0x3C4:return v->si;case 0x3C5:return v->seq[v->si&7];case 0x3C6:return 0xFF;case 0x3C7:return 3;case 0x3C8:return v->dacw/3;
  case 0x3C9:{u8 x=v->dac[v->dacr];v->dacr=(v->dacr+1)%768;return x;}case 0x3CC:return v->misc;case 0x3CE:return v->gi;case 0x3CF:return v->gc[v->gi&15];case 0x3D4:return v->ci;case 0x3D5:return v->crtc[v->ci];
  case 0x3DA:{v->aff=false;u64 t=now_us()%16667;return t<1200?9:(t&31)<6?1:0;}}return 0xFF;}
static void vga_w(struct vm*v,u16 p,u8 x){switch(p){case 0x3C0:if(!v->aff)v->ai=x;else v->attr[v->ai&31]=x;v->aff=!v->aff;break;case 0x3C2:v->misc=x;break;case 0x3C4:v->si=x;break;case 0x3C5:v->seq[v->si&7]=x;break;
  case 0x3C7:v->dacr=x*3;break;case 0x3C8:v->dacw=x*3;break;case 0x3C9:v->dac[v->dacw]=x&63;v->dacw=(v->dacw+1)%768;break;case 0x3CE:v->gi=x;break;case 0x3CF:v->gc[v->gi&15]=x;break;case 0x3D4:v->ci=x;break;case 0x3D5:v->crtc[v->ci]=x;break;}}
static u32 dacrgb(struct vm*v,u8 i){u8*d=v->dac+i*3;return (d[0]*255/63)<<16|(d[1]*255/63)<<8|d[2]*255/63;}
static void row_lfb(void*c,u32 y,u32*o){struct vm*v=c;u16*d=v->dispi;u32 bp=(d[3]+7)/8,w=d[1];static u8 t[2560*4];
  u64 a=((u64)(y+d[9])*d[6]+d[8])*bp;u32 n=w*bp,k=0;while(k<n){u64 q=(a+k)%(16u<<20),m=MIN((u64)(n-k),FRAME-q%FRAME);memcpy(t+k,(u8*)v->vram[q/FRAME]+q%FRAME,m);k+=m;}
  for(u32 x=0;x<w;x++)switch(bp){case 4:o[x]=((u32*)t)[x];break;case 3:o[x]=t[x*3]|t[x*3+1]<<8|t[x*3+2]<<16;break;case 1:o[x]=dacrgb(v,t[x]);break;
    default:{u16 q=((u16*)t)[x];if(d[3]==15)o[x]=(q>>10&31)<<19|(q>>5&31)<<11|(q&31)<<3;else o[x]=(q>>11)<<19|(q>>5&63)<<10|(q&31)<<3;}}}
static void row_13(void*c,u32 y,u32*o){struct vm*v=c;u8 t[320];gcopy(v,0xA0000+y*320,t,320,false);for(int x=0;x<320;x++)o[x]=dacrgb(v,t[x]);}
bool vm_has_screen(int i){return vms[i]&&vms[i]->fw;}
// Bildschirminhalt einer VM, für die Konsole am Host und im Browser
void vm_row(int i,u32 y,u32*o){struct vm*v=vms[i];if(v->dispi[4]&1)row_lfb(v,y,o);else row_13(v,y,o);}
int vm_view(int i,u16*o,int*cx,int*cy,u32*w,u32*h){
  struct vm*v=vms[i];*cx=-1;*cy=0;if(!v||v->state==VM_OFF)return VW_NONE;
  if(!v->fw){struct term*t=&v->term;for(int k=0;k<ROWS*COLS;k++)o[k]=k<(ROWS-1)*COLS?t->ch[0][k]|t->at[0][k]<<8:0x720;if(t->cur){*cx=t->x;*cy=t->y;}return VW_TEXT;}
  u16*d=v->dispi;if((d[4]&1)&&d[1]&&d[2]&&d[3]>=8){*w=d[1];*h=d[2];return VW_GFX;}
  if(v->gc[6]&1){if(v->gc[5]&0x40){*w=320;*h=200;return VW_GFX;}
    for(int k=0;k<ROWS*COLS;k++)o[k]=0x720;static const char m[]="Dieser Grafikmodus (16 Farben) wird noch nicht angezeigt.";for(int k=0;m[k];k++)o[COLS+2+k]=0x700|(u8)m[k];return VW_TEXT;}
  u32 cols=v->crtc[1]+1,st=v->crtc[12]<<8|v->crtc[13],pit=v->crtc[0x13]*2;if(!pit)pit=80;if(cols>132)cols=80;u32 cur=v->crtc[14]<<8|v->crtc[15];
  u32 ch=(v->crtc[9]&31)+1,vh=(v->crtc[18]|(v->crtc[7]>>1&1)<<8|(v->crtc[7]>>6&1)<<9)+1,rows=MIN(vh/ch,60u);if(rows<25)rows=25;
  u32 y0=cur>=st?(cur-st)/pit:0,x0=cur>=st?(cur-st)%pit:0,top=0;if(rows>25&&y0>=25)top=MIN(y0-24,rows-25);
  static u16 t[256];for(u32 y=0;y<25;y++){u32 a=0xB8000+(((st+(y+top)*pit)*2)&0x7FFF);memset(t,0,sizeof t);gcopy(v,a,t,MIN(cols,80u)*2,false);
    for(u32 x=0;x<80;x++)o[y*80+x]=x<cols?(t[x]&((v->attr[16]&8)?0x7FFF:0xFFFF)):0x720;}
  if(!(v->crtc[10]&0x20)&&y0>=top&&y0-top<25&&x0<80){*cx=x0;*cy=y0-top;}return VW_TEXT;}
static void hrow(void*c,u32 y,u32*o){vm_row(((struct vm*)c)->idx,y,o);}
void vm_screen(int i){struct vm*v=vms[i];if(!v)return;static u16 t[ROWS*COLS];int x,y;u32 w,h;con_cursor(-1,0);int k=vm_view(i,t,&x,&y,&w,&h);
  if(k==VW_GFX){char b[60];snprintf(b,sizeof b,"%s: Grafik %ux%u",store.vm[i].name,w,h);con_clear(7);con_put(2,1,7,b);con_put(2,3,7,"Das Bild erscheint auf dem Monitor des Hosts. F12 oder Strg+] = zurück");con_image(w,h,hrow,v);return;}
  con_image(0,0,0,0);if(k==VW_NONE)return;for(int q=0;q<ROWS*COLS;q++)con_cell(q%COLS,q/COLS,t[q],t[q]>>8);con_cursor(x,y);}
// ---- Verteiler
bool pc_in(struct vm*v,u16 p,int sz,u32*r){
  if(p>=0xCFC&&p<0xD00){int d=pdev(v);u32 x=~0u;if(d>=0)memcpy(&x,pcfg(v,d)+(v->pcia&0xFC)+(p&3),MIN(sz,4-(p&3)));*r=x;return true;}
  if(p==0xCF8){*r=v->pcia;return true;}
  if(!v->fw)return false;
  if(p>=0x3C0&&p<0x3DB){*r=vga_r(v,p);if(sz==2)*r=(*r&0xFF)|vga_r(v,p+1)<<8;return true;}
  if(p>=0x170&&p<0x178){*r=ide_r(v,p&7,sz);return true;}
  if(p>=0x600&&p<0x610){*r=pm_r(v,p-0x600,sz);return true;}
  if(v->uefi&&!(v->fw==FW_COMPAT&&v->dev)&&((p>=0x1F0&&p<0x1F8)||p==0x3F6)){*r=0;return true;}   // leerer erster Kanal, OVMF wartet sonst minutenlang
  if(v->fw==FW_COMPAT){u32 b;
    if(v->dev&&p>=0x1F0&&p<0x1F8){*r=hd_r(v,p&7,sz);return true;}if(v->dev&&p==0x3F6){*r=hnone(v)?0:v->ata.st;return true;}
    if((b=bmp(v))&&p>=b&&p<b+16){*r=0;memcpy(r,v->ata.bm+(p-b),MIN((u32)sz,b+16-p));return true;}}
  if(FW_E1K(v->fw)){u32 b;int k=niop(v,p,&b);if(k>=0){*r=e1k_ior(v,k,b);return true;}}
  switch(p){case 0x376:*r=v->ide.dh&0x10?0:v->ide.st;return true;
  case 0x1CE:*r=v->dix;return true;case 0x1CF:case 0x1D0:*r=dispi_r(v);return true;
  case 0x60:{u8 x=0;if(v->kh!=v->kt)x=v->kq[v->kt++%64];kirq(v);m_flush(v);*r=x;return true;}
  case 0x64:*r=(v->kh!=v->kt)|(v->kh!=v->kt&&(v->kq[v->kt%64]&AUX)?0x20:0)|0x14;return true;
  case 0x402:*r=0xE9;return true;case 0x511:*r=fw_byte(v);return true;
  case 0x71:{u8 i=v->cmos&0x7F;if(i<0x0E){*r=rtc_r(v,i);return true;}if(i==0x5F){*r=v->nv-1;return true;}if(i!=0x32){*r=v->cram[i];return true;}return false;}
  case 0xB2:case 0xB3:*r=0;return true;}
  return false;}
bool pc_out(struct vm*v,u16 p,u32 x,int sz){
  if(p>=0xCFC&&p<0xD00){int d=pdev(v);if(d>=0){int r=(v->pcia&0xFC)+(p&3);u32 y=x;for(int i=0;i<sz&&(r+i)<256;i++,y>>=8)pciw(v,d,r+i,y);if(d==P_VGA)vga_map(v);if((d==P_NET||d==P_NET2)&&FW_E1K(v->fw)&&(r<8||(r>=0x10&&r<0x14)))nic_map(v,d==P_NET2);if(d==P_VBLK&&v->fw==FW_AHCI&&(r<8||(r>=0x24&&r<0x28)))ahci_map(v);}return true;}
  if(p==0xCF8){if(sz==4)v->pcia=x;return true;}
  if(!v->fw)return false;
  if(p>=0x3C0&&p<0x3DB){vga_w(v,p,x);if(sz==2)vga_w(v,p+1,x>>8);return true;}
  if(p>=0x170&&p<0x178){ide_w(v,p&7,x,sz);return true;}
  if(p>=0x600&&p<0x610){pm_w(v,p-0x600,x,sz);return true;}
  if(v->fw==FW_COMPAT){u32 b;
    if(v->dev&&p>=0x1F0&&p<0x1F8){hd_w(v,p&7,x,sz);return true;}if(v->dev&&p==0x3F6){if((x&4)&&!(v->ata.ctl&4)){hd_reset(&v->ata);v->ata.st=0x80;}if(!(x&4)&&(v->ata.ctl&4))v->ata.st=0x50;v->ata.ctl=x;return true;}
    if((b=bmp(v))&&p>=b&&p<b+16){bm_w(v,p-b,x,sz);return true;}}
  if(FW_E1K(v->fw)){u32 b;int k=niop(v,p,&b);if(k>=0){e1k_iow(v,k,b,x);return true;}}
  switch(p){case 0x376:{struct ide*d=&v->ide;if((x&4)&&!(d->ctl&4)){d->st=0x80;d->pkt=false;d->pos=d->end=0;}if(!(x&4)&&(d->ctl&4)){sig(d);d->err=1;d->st=0;d->dh=0;}d->ctl=x;return true;}
  case 0x1CE:v->dix=x;return true;case 0x1CF:case 0x1D0:dispi_w(v,x);return true;
  case 0x60:k_data(v,x);return true;case 0x64:k_cmd(v,x);return true;
  case 0x510:if(sz==2){v->fwsel=x;v->fwoff=0;}return true;case 0x511:return true;
  case 0x402:{static bool dbg,ini;static char l[120];static int n;if(!ini){ini=true;dbg=strstr(boot.cmdline,"debugbios")!=0;}if(dbg){if(x!='\n'&&n<118)l[n++]=x;else{l[n]=0;n=0;kprintf("bios: %s\n",l);}}return true;}
  case 0x71:{u8 i=v->cmos&0x7F;if(i>=0x0E||i==1||i==3||i==5||i==10)v->cram[i]=x;else if(i==11){v->cram[11]=x;v->rtcn=0;rtc_irq(v,0);}return true;}
  case 0x8900:if((x&255)=='n')v->state=VM_OFF;return true;                 // APM-Abschaltung durch SeaBIOS
  case 0x92:if(x&1)v->wantreset=true;return true;}
  return false;}
void pc_reset(struct vm*v){
  memset(v->cfg,0,sizeof v->cfg);v->pcia=0;v->pmsts=v->pmen=v->pmcnt=0;v->pmsb=false;v->downt=0;v->vbar=0;
  id(v,P_HOST,0x12378086,0x06000002,0);id(v,P_ISA,0x70008086,0x06010000,0x80);id(v,P_IDE,0x70108086,0x01018000,0);id(v,P_VGA,0x11111234,0x03000002,0);
  for(int k=0;k<2;k++){int d=P_DSK(k),n=P_NIC(k);id(v,d,0x10011AF4,0x01000000,0);id(v,n,0x10001AF4,0x02000000,0);C32(d,0x2C)=0x00021AF4;C32(n,0x2C)=0x00011AF4;pcfg(v,d)[0x3D]=v->cfg[n][0x3D]=1;pcfg(v,d)[0x3C]=11;v->cfg[n][0x3C]=10;C32(d,0x10)=0xC001+k*0x200;C32(n,0x10)=0xC081+k*0x200;}
  bal_reset(v);if(v->b.on){id(v,P_BAL,0x10021AF4,0x00FF0000,0);C32(P_BAL,0x2C)=0x00051AF4;v->b.cfg[0x3C]=11;v->b.cfg[0x3D]=1;C32(P_BAL,0x10)=0xC301;}
  C32(P_VGA,0x10)=8;v->cfg[P_IDE][0x41]=v->cfg[P_IDE][0x43]=0x80;
  id(v,P_PM,0x71138086,0x06800003,0);v->cfg[P_PM][0x3C]=9;v->cfg[P_PM][0x3D]=1;C32(P_PM,0x40)=0x601;v->cfg[P_PM][0x80]=1;      // Energieverwaltung des PIIX4, Ports ab 600 schon eingeschaltet
  v->n[0].bar=v->n[1].bar=0;memset(&v->ms,0,sizeof v->ms);m_def(&v->ms);memset(v->mtrr,0,sizeof v->mtrr);v->rtcn=0;
  if(FW_E1K(v->fw)){for(int k=0;k<2;k++){int d=P_NIC(k);if(!v->n[k].on)continue;id(v,d,0x100E8086,0x02000002,0);C32(d,0x2C)=0x001E8086;C32(d,0x10)=0;C32(d,0x14)=0xC081+k*0x200;e1k_reset(v,k);}}
  if(v->fw==FW_COMPAT){C32(P_IDE,0x20)=0xC101;
    if(!v->ata.buf)v->ata.buf=palloc(ABUF/PAGE);u8*b=v->ata.buf;memset(&v->ata,0,sizeof v->ata);v->ata.buf=b;hd_reset(&v->ata);v->ata.bm[2]=v->d[1].sect?0x60:0x20;v->ata.bm[10]=0x20;}
  if(v->fw==FW_AHCI){id(v,P_VBLK,0x29228086,0x01060100,0);C32(P_VBLK,0x2C)=0x29228086;C32(P_VBLK,0x10)=0;v->cfg[P_VBLK][0x3C]=11;v->cfg[P_VBLK][0x3D]=1;C32(P_VBLK,0x24)=0;v->ah.abar=0;ahci_reset(v);}      // AHCI-HBA (ICH9), Festplatten als Ports
  v->fwsel=v->fwoff=0;v->kh=v->kt=v->th=v->tt=0;v->tnext=0;v->kscan=true;v->kctr=0x41;v->kwait=v->kbwait=0;memset(v->dispi,0,sizeof v->dispi);v->dispi[0]=0xB0C5;memset(v->crtc,0,sizeof v->crtc);memset(v->gc,0,16);memset(v->attr,0,32);v->crtc[1]=79;v->crtc[0x13]=40;v->crtc[9]=15;v->aff=false;v->misc=1;
  if(!v->ide.buf)v->ide.buf=palloc(8);u8*b=v->ide.buf;memset(&v->ide,0,sizeof v->ide);v->ide.buf=b;sig(&v->ide);v->ide.st=0x50;v->ide.err=1;
  u8*c=v->cram;memset(c,0,128);u32 kb=MIN((u32)(v->mem>>10)-1024,63u*1024),hi=v->mem>(16ul<<20)?(v->mem-(16ul<<20))>>16:0;
  c[0x15]=0x80;c[0x16]=2;c[0x17]=c[0x30]=kb;c[0x18]=c[0x31]=kb>>8;c[0x34]=hi;c[0x35]=hi>>8;c[0x5B]=v->hi>>16;c[0x5C]=v->hi>>24;c[0x5D]=v->hi>>32;c[0x14]=6;c[0x3D]=0x32;c[0x38]=1;c[10]=0x26;c[11]=2;   // erst Festplatte, dann CD
}
const char*pc_setup(struct vm*v,u8*bios,u64 n){
  if(v->uefi?n!=2*FRAME:n<0x20000||n>0x40000||(n&0xFFFF))return "Die Gast-Firmware auf dem Medium ist unvollständig.";
  if(!v->rom&&!(v->rom=frame_alloc()))return "Es ist nicht genug Arbeitsspeicher frei.";
  for(int i=0;i<8;i++){if(!v->vram[i]&&!(v->vram[i]=frame_alloc()))return "Es ist nicht genug Arbeitsspeicher frei.";memset((void*)v->vram[i],0,FRAME);}
  if(v->uefi){const char*e=flash_setup(v,bios);if(e)return e;memcpy((void*)v->rom,bios+FRAME,FRAME);}
  else{memset((void*)v->rom,0xFF,FRAME);memcpy((u8*)v->rom+FRAME-n,bios,n);gcopy(v,0xE0000,bios+n-0x20000,0x20000,true);}
  if(v->junk)memset((void*)v->junk,0xFF,FRAME);
  npt_map(v,0xFFE00000,v->rom);pc_media(v);v->ide.ua=false;return 0;}
void pc_release(struct vm*v){if(v->rom)frame_free(v->rom);if(v->rom2)frame_free(v->rom2);if(v->junk)frame_free(v->junk);for(int i=0;i<8;i++){if(v->vram[i])frame_free(v->vram[i]);v->vram[i]=0;}v->rom=v->rom2=v->junk=0;}
// Alles, was außer struct vm zum Zustand der Geräte gehört. Fehlende Puffer entstehen dabei.
int pc_parts(struct vm*v,void**p,u32*n){int k=0;if(!v->fw)return 0;
  if(!v->ide.buf)v->ide.buf=palloc(8);p[k]=v->ide.buf;n[k++]=8*PAGE;
  if(v->fw==FW_COMPAT){if(!v->ata.buf)v->ata.buf=palloc(ABUF/PAGE);p[k]=v->ata.buf;n[k++]=ABUF;}
  if(v->fw==FW_AHCI){if(!v->ah.buf)v->ah.buf=palloc(ABUF/PAGE);p[k]=v->ah.buf;n[k++]=ABUF;}
  if(FW_E1K(v->fw))for(int i=0;i<2;i++)if(v->n[i].on){p[k]=e1k_mem(v,i,&n[k]);k++;}
  if((p[k]=tpm_mem(v,&n[k])))k++;
  if((p[k]=flash_mem(v,&n[k])))k++;
  return k;}
void pc_remap(struct vm*v){if(!v->fw)return;if(v->rom)npt_map(v,0xFFE00000,v->rom);v->vbar=0;vga_map(v);if(v->fw==FW_COMPAT)for(int k=0;k<2;k++)if(v->n[k].on)nic_map(v,k);if(v->uefi)flash_map(v);npt_flush(v);}
