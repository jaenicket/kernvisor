// Nachbildung der Netzwerkkarte Intel 82540EM (PRO/1000 MT) für Systeme ohne virtio-Treiber, nach dem öffentlichen Entwicklerhandbuch
#include "vmdev.h"
enum{CTRL=0,STATUS=8,EECD=0x10,EERD=0x14,MDIC=0x20,ICR=0xC0,ICS=0xC8,IMS=0xD0,IMC=0xD8,RCTL=0x100,TCTL=0x400,
  RDBAL=0x2800,RDBAH=0x2804,RDLEN=0x2808,RDH=0x2810,RDT=0x2818,TDBAL=0x3800,TDBAH=0x3804,TDLEN=0x3808,TDH=0x3810,TDT=0x3818,RAL=0x5400,RAH=0x5404,TOP=0x6000};
struct e1k{u32 r[TOP/4];u16 rom[64],phy[32];u32 ee,bitin,bitout,val;bool rd;u32 ioa;
  u32 n,cd[4];bool have;u8 popt;bool tse,bad;u8 fr[70000];};      // fr: das Paket, das der Gast gerade zusammensetzt
#define R(o) (e->r[(o)/4])
static u16 be(const u8*p){return p[0]<<8|p[1];}static void pbe(u8*p,u16 x){p[0]=x>>8;p[1]=x;}
static u32 sum(const u8*p,u32 n,u32 s){for(u32 i=0;i+1<n;i+=2)s+=be(p+i);if(n&1)s+=p[n-1]<<8;while(s>>16)s=(s&0xFFFF)+(s>>16);return s;}
static void irq(struct vm*v,int card,u32 b){struct e1k*e=v->n[card].e1k;R(ICR)|=b;pline(v,P_NIC(card),(R(ICR)&R(IMS))!=0);}
static void phy_reset(struct e1k*e){memset(e->phy,0,sizeof e->phy);u16*p=e->phy;p[0]=0x1140;p[1]=0x796D;p[2]=0x0141;p[3]=0x0C20;p[4]=0x0DE1;p[5]=0x45E1;p[6]=1;p[9]=0x0E00;p[10]=0x3C00;p[15]=0x3000;p[16]=0x0068;p[17]=0xAC08;p[20]=0x0D60;}
void*e1k_mem(struct vm*v,int card,u32*n){if(!v->n[card].e1k)v->n[card].e1k=palloc((sizeof(struct e1k)+PAGE-1)/PAGE);*n=sizeof(struct e1k);return v->n[card].e1k;}
void e1k_reset(struct vm*v,int card){
  u32 z;struct e1k*e=e1k_mem(v,card,&z);memset(e,0,sizeof*e);const u8*m=port_mac(v->idx+card*MAXVM);
  for(int i=0;i<3;i++)e->rom[i]=m[i*2]|m[i*2+1]<<8;e->rom[4]=0xFFFF;e->rom[8]=0x3000;e->rom[9]=0x1000;e->rom[10]=0x6403;e->rom[11]=0x001E;e->rom[12]=0x8086;e->rom[13]=0x100E;e->rom[14]=0x8086;e->rom[15]=0x3040;
  u16 s=0;for(int i=0;i<63;i++)s+=e->rom[i];e->rom[63]=0xBABA-s;
  phy_reset(e);R(CTRL)=0x00140240;R(STATUS)=0x80080783;R(0x1000)=0x00100030;R(0x5820)=0x20;R(EECD)=0x100;R(RAL)=m[0]|m[1]<<8|m[2]<<16|(u32)m[3]<<24;R(RAH)=m[4]|m[5]<<8|1u<<31;}
static void emit(struct vm*v,int card,u8*f,u32 n){if(n>=14&&n<=1514){v->ntx+=n;vm_send(v->idx+card*MAXVM,f,n);}}
static void frame_out(struct vm*v,int card){struct e1k*e=v->n[card].e1k;u32*c=e->cd,n=e->n;u32 is=c[0]&255,io=c[0]>>8&255,ie=c[0]>>16,ts=c[1]&255,to=c[1]>>8&255,te=c[1]>>16;
  if(e->bad)return;
  if(!e->tse){
    if((e->popt&2)&&ts<n&&to+2u<=n){u32 k=te&&te<n?te+1-ts:n-ts;if(ts+k<=n)pbe(e->fr+to,~sum(e->fr+ts,k,0));}
    if((e->popt&1)&&is<n&&io+2u<=n){u32 k=ie&&ie<n?ie+1-is:n-is;if(is+k<=n)pbe(e->fr+io,~sum(e->fr+is,k,0));}
    emit(v,card,e->fr,n);return;}
  // Große TCP-Blöcke in einzelne Pakete teilen
  u32 hl=c[3]>>8&255,mss=c[3]>>16;bool ip4=c[2]>>25&1,tcp=c[2]>>24&1;if(!mss||hl<34||hl>=n||hl+mss>1514||is+20>hl||ts+(tcp?20u:8u)>hl||to+2u>hl||io+2u>hl)return;
  static u8 o[1600];u32 seq=be(e->fr+ts+4)<<16|be(e->fr+ts+6);u16 id=be(e->fr+is+4),ph=be(e->fr+to);int k=0;
  for(u32 a=hl;a<n;a+=mss,k++){u32 m=MIN(mss,n-a),l=hl+m;memcpy(o,e->fr,hl);memcpy(o+hl,e->fr+a,m);
    if(ip4){pbe(o+is+2,l-is);pbe(o+is+4,id+k);}else pbe(o+is+4,l-is-40);
    if(tcp){u32 q=seq+(a-hl);pbe(o+ts+4,q>>16);pbe(o+ts+6,q);if(a+m<n)o[ts+13]&=~9;}else pbe(o+ts+4,l-ts);
    if(e->popt&2){pbe(o+to,sum(0,0,(u32)ph+(l-ts)));pbe(o+to,~sum(o+ts,l-ts,0));}
    if((e->popt&1)&&ip4){pbe(o+io,0);pbe(o+io,~sum(o+is,(ie?ie+1:hl)-is,0));}
    emit(v,card,o,l);}}
static void tx(struct vm*v,int card){struct e1k*e=v->n[card].e1k;static bool in;if(in||!(R(TCTL)&2))return;u32 nd=R(TDLEN)/16;if(!nd)return;in=true;u64 ba=(u64)R(TDBAH)<<32|(R(TDBAL)&~15u);u32 ev=2;int g=0;
  while(R(TDH)!=R(TDT)&&R(TDH)<nd&&g++<4096){u64 a=ba+R(TDH)*16;struct{u64 a;u32 l,u;}PACKED d;if(!gcopy(v,a,&d,16,false))break;
    bool dx=d.l>>29&1;int ty=d.l>>20&15;
    if(dx&&!ty)memcpy(e->cd,&d,16);
    else{u32 k=dx?d.l&0xFFFFF:d.l&0xFFFF;if(!e->n&&!e->have){e->have=true;e->bad=false;e->popt=dx?d.u>>8&3:0;e->tse=dx&&(d.l>>26&1);}
      if(k>sizeof e->fr-e->n||!gcopy(v,d.a,e->fr+e->n,k,false))e->bad=true;else e->n+=k;
      if(d.l>>24&1){if(!dx&&(d.l>>26&1)){u32 s=d.u>>8&255,o=d.l>>16&255;if(s<e->n&&o+2<=e->n&&!e->bad)pbe(e->fr+o,~sum(e->fr+s,e->n-s,0));}
        frame_out(v,card);e->n=0;e->have=false;}}
    if(d.l>>27&1){d.u|=1;gcopy(v,a+12,&d.u,4,true);ev|=1;}
    if(++R(TDH)>=nd)R(TDH)=0;}
  in=false;if(!e->have)irq(v,card,ev);}
bool e1k_rx(struct vm*v,int card,const u8*f,u32 n){struct e1k*e=v->n[card].e1k;u32 c=R(RCTL),nd=R(RDLEN)/16;if(!(c&2)||!nd||R(RDH)>=nd||n>1518)return false;
  u32 bs=2048>>(c>>16&3);if(c>>25&1)bs*=16;static u8 b[1600];memcpy(b,f,n);if(n<60){memset(b+n,0,60-n);n=60;}if(!(c>>26&1)){memset(b+n,0,4);n+=4;}
  u32 need=(n+bs-1)/bs,fre=(R(RDT)+nd-R(RDH))%nd;if(fre<need){irq(v,card,0x40);return false;}
  u64 ba=(u64)R(RDBAH)<<32|(R(RDBAL)&~15u);
  for(u32 o=0;o<n;){struct{u64 a;u16 l,cs;u8 st,er;u16 sp;}PACKED d;u64 a=ba+R(RDH)*16;if(!gcopy(v,a,&d,16,false))return false;u32 k=MIN(n-o,bs);if(!gcopy(v,d.a,b+o,k,true))return false;o+=k;
    d.l=k;d.cs=0;d.er=0;d.sp=0;d.st=5|(o>=n?2:0);gcopy(v,a+8,(u8*)&d+8,8,true);if(++R(RDH)>=nd)R(RDH)=0;}
  v->nrx+=n;irq(v,card,0x80|(fre-need<=nd>>((c>>8&3)+1)?0x10:0));return true;}
static void eecd(struct e1k*e,u32 x){u32 o=e->ee;e->ee=x;                 // serieller Zugriff auf den Einstellungsspeicher
  if(!(x&2)){e->bitin=e->val=0;e->rd=false;return;}if(!(o&2)){e->bitin=e->val=0;e->rd=false;}
  if(!((o^x)&1))return;if(!(x&1)){e->bitout++;return;}
  e->val=e->val<<1|(x>>2&1);if(++e->bitin==9&&!e->rd){e->bitout=((e->val&63)<<4)-1;e->rd=(e->val>>6&7)==6;}}
u32 e1k_r(struct vm*v,int card,u32 o){struct e1k*e=v->n[card].e1k;if(o>=TOP)return 0;o&=~3u;switch(o){
  case ICR:{u32 x=R(ICR);if(x)x|=1u<<31;R(ICR)=0;irq(v,card,0);return x;}case IMC:case ICS:return 0;
  case EECD:{u32 x=0x100|0x80|(e->ee&0x47);if(!e->rd||(e->rom[e->bitout>>4&63]>>((e->bitout&15)^15)&1))x|=8;return x;}}
  if(o>=0x4000&&o<0x5000)return 0;return R(o);}
void e1k_w(struct vm*v,int card,u32 o,u32 x){struct e1k*e=v->n[card].e1k;if(o>=TOP)return;o&=~3u;switch(o){
  case CTRL:if(x>>26&1){pline(v,P_NIC(card),false);e1k_reset(v,card);return;}R(CTRL)=x&~(1u<<31);if(x>>31)phy_reset(e);return;
  case STATUS:return;case EECD:eecd(e,x);return;
  case EERD:R(EERD)=x&1?(u32)e->rom[x>>8&63]<<16|0x10|(x&0xFF00):x;return;
  case MDIC:{u32 g=x>>16&31,op=x>>26&3;u32 q=(x&0x3FFFFFF)|op<<26|1u<<28;
    if((x>>21&31)!=1)q|=1u<<30;else if(op==2)q=(q&~0xFFFFu)|e->phy[g];else if(op==1){if(!g){if(x&0x8000)phy_reset(e);else e->phy[0]=x&~0x200;if(x&0x8200){R(MDIC)=q;irq(v,card,4);return;}}else if(g!=1&&g!=2&&g!=3&&g!=5&&g!=17)e->phy[g]=x;}
    R(MDIC)=q;if(x>>29&1)irq(v,card,0x200);return;}
  case ICR:R(ICR)&=~x;irq(v,card,0);return;case ICS:irq(v,card,x&0x1FFFF);return;case IMS:R(IMS)|=x;irq(v,card,0);return;case IMC:R(IMS)&=~x;irq(v,card,0);return;
  case TDT:R(TDT)=x&0xFFFF;tx(v,card);return;case TCTL:R(TCTL)=x;tx(v,card);return;case RDT:case RDH:case TDH:R(o)=x&0xFFFF;return;
  case RDLEN:case TDLEN:R(o)=x&0xFFF80;return;}
  if(o>=0x4000&&o<0x5000)return;R(o)=x;}
u32 e1k_ior(struct vm*v,int card,int o){struct e1k*e=v->n[card].e1k;return o==0?e->ioa:o==4&&e->ioa<TOP?e1k_r(v,card,e->ioa):0;}
void e1k_iow(struct vm*v,int card,int o,u32 x){struct e1k*e=v->n[card].e1k;if(o==0)e->ioa=x;else if(o==4)e1k_w(v,card,e->ioa,x);}
