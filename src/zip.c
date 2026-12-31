// Deflate (RFC 1951) im zlib-Rahmen (RFC 1950) für VMDK-Dateien. Gepackt wird je Stück bis 64 KB, entpackt wird nur in einen festen Puffer.
// Beide Richtungen prüfen jede Grenze: Fremde Dateien dürfen beliebigen Inhalt haben.
#include "kv.h"
#define ZMAX 65536u
static const u16 LB[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},DB[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const u8 LX[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},DX[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13},ORD[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
static u32 adler(const u8*p,u32 n){u32 a=1,b=0;while(n){u32 k=MIN(n,5552u);n-=k;while(k--){a+=*p++;b+=a;}a%=65521;b%=65521;}return b<<16|a;}
// ---- Packen
struct bits{u8*p,*e;u64 v;u32 n;bool full;};
static void put(struct bits*b,u32 v,u32 n){b->v|=(u64)v<<b->n;b->n+=n;while(b->n>=8){if(b->p<b->e)*b->p++=(u8)b->v;else b->full=true;b->v>>=8;b->n-=8;}}
static void huff(const u32*f,int n,int max,u8*len,u16*code){      // Codelängen bis max und die Codes dazu, Bits schon in Senderichtung
  static struct{u32 f;u16 s;}a[288];static u32 w[576];static u16 up[576];int m=0;memset(len,0,n);
  for(int i=0;i<n;i++)if(f[i]){int j=m++;while(j&&a[j-1].f>f[i]){a[j]=a[j-1];j--;}a[j].f=f[i];a[j].s=i;}
  if(m==1)len[a[0].s]=1;
  if(m>1){int q=0,r=m,t=m;for(int i=0;i<m;i++)w[i]=a[i].f;                     // zwei Warteschlangen: Blätter q, Knoten r bis t
    while(t<2*m-1){u32 s=0;for(int k=0;k<2;k++){int x=q<m&&(r>=t||w[q]<=w[r])?q++:r++;s+=w[x];up[x]=t;}w[t++]=s;}
    static u8 d[576];u32 c[33]={0};d[2*m-2]=0;for(int i=2*m-3;i>=0;i--){d[i]=d[up[i]]+1;if(i<m)c[MIN((int)d[i],max)]++;}
    u32 k=0;for(int i=1;i<=max;i++)k+=c[i]<<(max-i);while(k>1u<<max){c[max]--;for(int i=max-1;i;i--)if(c[i]){c[i]--;c[i+1]+=2;break;}k--;}      // zu lange Codes kürzen, dafür kurze verlängern
    int j=0;for(int l=max;l;l--)for(u32 x=c[l];x;x--)len[a[j++].s]=l;}
  u32 cd=0;for(int l=1;l<=max;l++){for(int i=0;i<n;i++)if(len[i]==l){u32 r=0;for(int k=0;k<l;k++)r|=(cd>>k&1)<<(l-1-k);code[i]=r;cd++;}cd<<=1;}}
static int find(const u16*t,int n,u32 v){int l=0,h=n-1;while(l<h){int m=(l+h+1)/2;if(t[m]<=v)l=m;else h=m-1;}return l;}
u32 zip(const u8*s,u32 n,u8*o,u32 cap){                              // gepackte Länge, 0: passt nicht
  static u32 tok[ZMAX],fl[286],fd[30];static u16 head[8192];static u8 ls[320],ll[288],ld[32],lc[19];static u16 cl[288],cdd[32],cc[19];
  if(!n||n>ZMAX||cap<n+16)return 0;memset(fl,0,sizeof fl);memset(fd,0,sizeof fd);memset(head,0xFF,sizeof head);u32 m=0,i=0,miss=0;
  while(i<n){u32 L=0,D=0;
    if(i+4<=n){u32 v;memcpy(&v,s+i,4);u16*h=&head[v*2654435761u>>19];u32 p=*h,w;*h=(u16)i;
      if(p<i&&i-p<=32768){memcpy(&w,s+p,4);if(v==w){u32 mx=MIN(n-i,258u);L=4;while(L<mx&&s[p+L]==s[i+L])L++;D=i-p;}}}
    if(L){int a=find(LB,29,L),b=find(DB,30,D);tok[m++]=D<<16|L;fl[257+a]++;fd[b]++;                       // D höchstens 32768
      for(u32 k=i+1;k<i+L&&k+4<=n&&k<i+8;k++){u32 v;memcpy(&v,s+k,4);head[v*2654435761u>>19]=(u16)k;}i+=L;miss=0;}
    else{u32 st=1+(miss++>>6);for(;st&&i<n;st--){tok[m++]=s[i];fl[s[i++]]++;}}}                             // unpackbare Daten immer schneller überspringen
  fl[256]=1;if(!fd[0])fd[0]=1;struct bits b={o+2,o+cap-4,0,0,false};o[0]=0x78;o[1]=0x01;
  huff(fl,286,15,ll,cl);huff(fd,30,15,ld,cdd);int nl=286,nd=30;while(nl>257&&!ll[nl-1])nl--;while(nd>1&&!ld[nd-1])nd--;
  memcpy(ls,ll,nl);memcpy(ls+nl,ld,nd);u32 fc[19]={0};static u16 rl[320];int nr=0,tot=nl+nd;                 // Codelängen mit Wiederholungen
  for(int k=0;k<tot;){int r=1;while(k+r<tot&&ls[k+r]==ls[k])r++;int c=ls[k];k+=r;
    if(!c)while(r>2){int t=MIN(r,138);rl[nr++]=t<11?17|(t-3)<<5:18|(t-11)<<5;r-=t;}
    else{rl[nr++]=c;r--;while(r>2){int t=MIN(r,6);rl[nr++]=16|(t-3)<<5;r-=t;}}
    while(r-->0)rl[nr++]=c;}
  for(int k=0;k<nr;k++)fc[rl[k]&31]++;huff(fc,19,7,lc,cc);int nc=19;while(nc>4&&!lc[ORD[nc-1]])nc--;
  u64 sz=17+3*nc;for(int k=0;k<19;k++)sz+=(u64)fc[k]*(lc[k]+(k==16?2:k==17?3:k==18?7:0));for(int k=0;k<286;k++)sz+=(u64)fl[k]*(ll[k]+(k>256?LX[k-257]:0));for(int k=0;k<30;k++)sz+=(u64)fd[k]*(ld[k]+DX[k]);
  if(sz/8>=n){b.p=o+2;for(u32 k=0;k<n;){u32 t=MIN(n-k,65535u);*b.p++=k+t==n;*b.p++=t;*b.p++=t>>8;*b.p++=~t;*b.p++=~t>>8;memcpy(b.p,s+k,t);b.p+=t;k+=t;}}      // ungepackt ablegen
  else{put(&b,5,3);put(&b,nl-257,5);put(&b,nd-1,5);put(&b,nc-4,4);for(int k=0;k<nc;k++)put(&b,lc[ORD[k]],3);
    for(int k=0;k<nr;k++){int c=rl[k]&31;put(&b,cc[c],lc[c]);if(c>15)put(&b,rl[k]>>5,c==16?2:c==17?3:7);}
    for(u32 k=0;k<m;k++){u32 t=tok[k],D=t>>16,L=t&0xFFFF;if(!D){put(&b,cl[L],ll[L]);continue;}
      int a=find(LB,29,L),d=find(DB,30,D);put(&b,cl[257+a],ll[257+a]);if(LX[a])put(&b,L-LB[a],LX[a]);put(&b,cdd[d],ld[d]);if(DX[d])put(&b,D-DB[d],DX[d]);}
    put(&b,cl[256],ll[256]);if(b.n)put(&b,0,8-b.n);if(b.full)return 0;}
  u32 a=adler(s,n);for(int k=24;k>=0;k-=8)*b.p++=a>>k;return b.p-o;}
// ---- Entpacken
struct in{const u8*p,*e;u64 v;u32 n;bool bad;};
static void need(struct in*b,u32 n){while(b->n<n){if(b->p<b->e)b->v|=(u64)*b->p++<<b->n;else if(b->n+64<n||b->p>b->e+8){b->bad=true;return;}else b->p++;b->n+=8;}}      // höchstens acht gedachte Nullbytes hinter dem Ende
static u32 get(struct in*b,u32 n){if(!n)return 0;need(b,n);u32 r=b->v&((1u<<n)-1);b->v>>=n;b->n-=n;return r;}
#define FAST 10
struct tab{u16 fast[1<<FAST],cnt[16],sym[288];};                       // fast: Symbol<<4 | Länge
static bool table(struct tab*t,const u8*len,int n){
  memset(t,0,sizeof*t);u16 of[17];for(int i=0;i<n;i++)t->cnt[len[i]]++;t->cnt[0]=0;int left=1;
  for(int l=1;l<16;l++){left=left*2-t->cnt[l];if(left<0)return false;}
  of[1]=0;for(int l=1;l<16;l++)of[l+1]=of[l]+t->cnt[l];int used=of[16];if(left&&used>1)return false;                       // unvollständig nur mit einem einzigen Code erlaubt
  u32 cd=0,nx[16];for(int l=1;l<16;l++){nx[l]=cd;cd=(cd+t->cnt[l])<<1;}
  for(int i=0;i<n;i++){int l=len[i];if(!l)continue;t->sym[of[l]++]=i;u32 c=nx[l]++;if(l<=FAST){u32 r=0;for(int k=0;k<l;k++)r|=(c>>k&1)<<(l-1-k);for(;r<1u<<FAST;r+=1u<<l)t->fast[r]=i<<4|l;}}
  return true;}
static int sym(struct in*b,const struct tab*t){
  need(b,15);if(b->bad)return -1;u32 f=t->fast[b->v&((1<<FAST)-1)];if(f){b->v>>=f&15;b->n-=f&15;return f>>4;}
  int c=0,first=0,ix=0;for(int l=1;l<16;l++){c|=b->v>>(l-1)&1;int k=t->cnt[l];if(c-first<k){b->v>>=l;b->n-=l;return t->sym[ix+c-first];}ix+=k;first=(first+k)<<1;c<<=1;}return -1;}
i32 unzip(const u8*s,u32 n,u8*o,u32 cap){                             // entpackte Länge, -1: beschädigt oder zu groß
  if(n<8||(s[0]&15)!=8||(s[0]<<8|s[1])%31||s[1]&32)return -1;struct in b={s+2,s+n,0,0,false};u32 m=0;static struct tab L,D;static u8 len[320];bool last;
  do{last=get(&b,1);u32 k=get(&b,2);if(b.bad||k==3)return -1;
    if(!k){b.p-=b.n/8;b.v=0;b.n=0;if(b.p>b.e||b.e-b.p<4)return -1;u32 l=b.p[0]|b.p[1]<<8;if((l^0xFFFF)!=(u32)(b.p[2]|b.p[3]<<8))return -1;b.p+=4;if((u64)(b.e-b.p)<l||l>cap-m)return -1;memcpy(o+m,b.p,l);b.p+=l;m+=l;continue;}
    if(k==1){for(int i=0;i<288;i++)len[i]=i<144?8:i<256?9:i<280?7:8;table(&L,len,288);for(int i=0;i<32;i++)len[i]=5;table(&D,len,32);}
    else{u32 nl=get(&b,5)+257,nd=get(&b,5)+1,nc=get(&b,4)+4;if(nl>286||nd>30)return -1;memset(len,0,19);for(u32 i=0;i<nc;i++)len[ORD[i]]=get(&b,3);if(b.bad||!table(&L,len,19))return -1;
      for(u32 i=0;i<nl+nd;){int c=sym(&b,&L);if(c<0)return -1;if(c<16){len[i++]=c;continue;}if(c==16&&!i)return -1;u8 v=c==16?len[i-1]:0;u32 r=c==16?3+get(&b,2):c==17?3+get(&b,3):11+get(&b,7);if(i+r>nl+nd)return -1;while(r--)len[i++]=v;}
      if(!len[256]||!table(&L,len,nl)||!table(&D,len+nl,nd))return -1;}
    for(;;){int c=sym(&b,&L);if(c<0)return -1;if(c<256){if(m>=cap)return -1;o[m++]=c;continue;}if(c==256)break;c-=257;if(c>28)return -1;
      u32 l=LB[c]+get(&b,LX[c]);int d=sym(&b,&D);if(d<0||d>29)return -1;u32 g=DB[d]+get(&b,DX[d]);if(b.bad||g>m||l>cap-m)return -1;
      if(g>=l)memcpy(o+m,o+m-g,l);else if(g==1)memset(o+m,o[m-1],l);else for(u32 i=0;i<l;i++)o[m+i]=o[m+i-g];m+=l;}
  }while(!last);
  b.p-=b.n/8;if(b.p>b.e||b.e-b.p<4)return -1;return adler(o,m)==((u32)b.p[0]<<24|b.p[1]<<16|b.p[2]<<8|b.p[3])?(i32)m:-1;}
