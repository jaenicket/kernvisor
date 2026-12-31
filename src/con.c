// Bildschirm: ein logisches Raster von 80x25 Zeichen, ausgegeben auf Framebuffer, VGA-Text und seriell
#include "kv.h"
#include "font.h"
static u16 want[ROWS*COLS],have[ROWS*COLS],shave[ROWS*COLS];
static int cx=-1,cy,hcx=-1,hcy;bool con_serial,con_early=true;
static u32 scale=1,ox,oy;static bool fbok;static int logy;
static const u32 pal[16]={0x101820,0x1F4E79,0x2E8B57,0x1C7C8C,0xB03A3A,0x7D3C98,0xB9770E,0xC8D0D8,0x5D6D7E,0x5DADE2,0x58D68D,0x48C9B0,0xF1948A,0xC39BD3,0xF7DC6F,0xFFFFFF};
extern const u16 cp437[128];

void serial_putc(char c){for(int i=0;i<100000&&!(inb(0x3FD)&0x20);i++);outb(0x3F8,c);}
int serial_getc(void){return con_serial&&(inb(0x3FD)&1)?inb(0x3F8):-1;}
u8 uni2cp(u32 u){if(u<128)return u;for(int i=0;i<128;i++)if(cp437[i]==u)return 128+i;
  if(u==0x2013||u==0x2014)return '-';if(u==0x201E||u==0x201C||u==0x201D)return '"';if(u==0x2026)return '.';return '?';}
static u32 dec(const char**s){const u8*p=(const u8*)*s;u32 c=*p++;int n=c<0x80?0:c<0xE0?1:c<0xF0?2:3;
  if(n)c&=0x3F>>n;while(n--&&(*p&0xC0)==0x80)c=c<<6|(*p++&0x3F);*s=(const char*)p;return c;}

void con_init(void){
  con_serial=strstr(boot.cmdline,"serial")!=0;
  if(con_serial){outb(0x3F9,0);outb(0x3FB,0x80);outb(0x3F8,1);outb(0x3F9,0);outb(0x3FB,3);outb(0x3FA,7);outb(0x3FC,3);
    if(inb(0x3FD)==0xFF)con_serial=false;else for(const char*p="\x1b[0m\x1b[2J";*p;p++)serial_putc(*p);}
  if(boot.fb&&boot.fbtype==1&&(boot.fbbpp==32||boot.fbbpp==24)){
    map_phys(boot.fb,(u64)boot.fbpitch*boot.fbh,MAP_WC);fbok=true;
    scale=MAX(1u,MIN(boot.fbw/640,boot.fbh/400));ox=(boot.fbw-640*scale)/2;oy=(boot.fbh-400*scale)/2;
    if(boot.fbw<640||boot.fbh<400)fbok=false;
    else for(u32 y=0;y<boot.fbh;y++)memset((void*)(boot.fb+y*boot.fbpitch),0,boot.fbw*boot.fbbpp/8);
  }
  for(int i=0;i<ROWS*COLS;i++)have[i]=shave[i]=0xFFFF;
  con_clear(7);
}
static void fbcell(int i,u16 c,bool cur){
  u32 px=ox+i%COLS*8*scale,py=oy+i/COLS*16*scale;u32 bp=boot.fbbpp/8;
  u32 fg=pal[c>>8&15],bg=pal[c>>12];
#define CV(v) (((v)>>16&255)<<boot.rpos|((v)>>8&255)<<boot.gpos|((v)&255)<<boot.bpos)
  fg=CV(fg);bg=CV(bg);
  for(int y=0;y<16;y++){u8 g=font8x16[c&255][y];if(cur&&y>=14)g=0xFF;
    for(u32 s=0;s<scale;s++){u8*p=(u8*)boot.fb+(py+y*scale+s)*(u64)boot.fbpitch+px*bp;
      for(int x=0;x<8;x++){u32 v=g>>(7-x)&1?fg:bg;for(u32 t=0;t<scale;t++,p+=bp){if(bp==4)*(u32*)p=v;else{p[0]=v;p[1]=v>>8;p[2]=v>>16;}}}}}
}
static bool gfx;static u32 gw,gh;
void con_image(u32 w,u32 h,void(*row)(void*,u32,u32*),void*ctx){
  if(!w||!fbok){if(gfx){gfx=false;gw=0;for(u32 y=0;y<boot.fbh;y++)memset((void*)(boot.fb+(u64)y*boot.fbpitch),0,boot.fbw*boot.fbbpp/8);for(int i=0;i<ROWS*COLS;i++)have[i]=0xFFFF;}return;}
  if(!gfx||gw!=w||gh!=h){for(u32 y=0;y<boot.fbh;y++)memset((void*)(boot.fb+(u64)y*boot.fbpitch),0,boot.fbw*boot.fbbpp/8);gfx=true;gw=w;gh=h;}
  u32 dw=w,dh=h;if(w>boot.fbw||h>boot.fbh){if((u64)w*boot.fbh>(u64)h*boot.fbw){dw=boot.fbw;dh=(u64)h*boot.fbw/w;}else{dh=boot.fbh;dw=(u64)w*boot.fbh/h;}}
  else{u32 k=MIN(boot.fbw/w,boot.fbh/h);dw=w*k;dh=h*k;}
  static u32 in[2560],out[8192];u32 x0=(boot.fbw-dw)/2,y0=(boot.fbh-dh)/2,last=~0u,bp=boot.fbbpp/8;if(dw>8192)return;
  for(u32 y=0;y<dh;y++){u32 sy=(u64)y*h/dh;if(sy!=last){row(ctx,sy,in);last=sy;u32 e=0,sx=0;for(u32 x=0;x<dw;x++){out[x]=CV(in[sx]);e+=w;while(e>=dw){e-=dw;sx++;}}}
    u8*p=(u8*)boot.fb+(u64)(y0+y)*boot.fbpitch+x0*bp;if(bp==4)memcpy(p,out,dw*4);else for(u32 x=0;x<dw;x++,p+=3){p[0]=out[x];p[1]=out[x]>>8;p[2]=out[x]>>16;}}}
static void ss(const char*s){while(*s)serial_putc(*s++);}
void con_render(void){
  bool any=hcx!=cx||hcy!=cy;int last=-2;int la=-1;
  int nc=cx>=0?cy*COLS+cx:-1,oc=hcx>=0?hcy*COLS+hcx:-1;
  if(boot.fbtype==2&&boot.fb){for(int i=0;i<ROWS*COLS;i++)if(have[i]!=want[i]){((volatile u16*)boot.fb)[i]=want[i];have[i]=want[i];}
    if(any){int p=nc>=0?nc:2000;outb(0x3D4,14);outb(0x3D5,p>>8);outb(0x3D4,15);outb(0x3D5,p);}}
  else if(fbok&&!gfx)for(int i=0;i<ROWS*COLS;i++)if(have[i]!=want[i]||(any&&(i==nc||i==oc))){fbcell(i,want[i],i==nc);have[i]=want[i];}
  if(con_serial){
    static const char a2v[]="04261537";char b[40];bool did=false;
    for(int i=0;i<ROWS*COLS;i++)if(shave[i]!=want[i]){
      u16 c=want[i];shave[i]=c;did=true;
      if(last!=i-1||i%COLS==0){snprintf(b,sizeof b,"\x1b[%d;%dH",i/COLS+1,i%COLS+1);ss(b);}
      if(la!=c>>8){la=c>>8;snprintf(b,sizeof b,"\x1b[0;%s3%c;4%cm",la&8?"1;":"",a2v[la&7],a2v[la>>4&7]);ss(b);}
      u32 u=(c&255)<128?c&255:cp437[(c&255)-128];if(u<32)u=' ';
      if(u<0x80)serial_putc(u);else if(u<0x800){serial_putc(0xC0|u>>6);serial_putc(0x80|(u&63));}
      else{serial_putc(0xE0|u>>12);serial_putc(0x80|(u>>6&63));serial_putc(0x80|(u&63));}
      last=i;}
    if(did||any){if(nc>=0){snprintf(b,sizeof b,"\x1b[0m\x1b[%d;%dH\x1b[?25h",cy+1,cx+1);ss(b);}else ss("\x1b[0m\x1b[?25l");}
  }
  hcx=cx;hcy=cy;
}
void con_cell(int x,int y,u8 ch,u8 a){if(x>=0&&y>=0&&x<COLS&&y<ROWS)want[y*COLS+x]=ch|a<<8;}
void con_clear(u8 a){con_fill(0,0,COLS,ROWS,a);cx=-1;logy=0;}
void con_fill(int x,int y,int w,int h,u8 a){for(int j=0;j<h;j++)for(int i=0;i<w;i++)con_cell(x+i,y+j,' ',a);}
int con_put(int x,int y,u8 a,const char*s){while(*s)con_cell(x++,y,uni2cp(dec(&s)),a);return x;}
int con_printf(int x,int y,u8 a,const char*f,...){char b[256];va_list v;va_start(v,f);vsnprintf(b,sizeof b,f,v);va_end(v);return con_put(x,y,a,b);}
void con_box(int x,int y,int w,int h,u8 a,const char*t){
  con_fill(x,y,w,h,a);
  for(int i=1;i<w-1;i++){con_cell(x+i,y,0xC4,a);con_cell(x+i,y+h-1,0xC4,a);}
  for(int i=1;i<h-1;i++){con_cell(x,y+i,0xB3,a);con_cell(x+w-1,y+i,0xB3,a);}
  con_cell(x,y,0xDA,a);con_cell(x+w-1,y,0xBF,a);con_cell(x,y+h-1,0xC0,a);con_cell(x+w-1,y+h-1,0xD9,a);
  if(t){con_cell(x+2,y,' ',a);int e=con_put(x+3,y,a,t);con_cell(e,y,' ',a);}
}
void con_cursor(int x,int y){cx=x;cy=y;}
void con_log(const char*s){                     // Startmeldungen
  if(!con_early)return;static int lx;
  while(*s){u32 u=dec(&s);if(u=='\n'){lx=0;logy++;}else if(lx<COLS)con_cell(lx++,logy,uni2cp(u),7);
    if(logy>=ROWS){memmove(want,want+COLS,(ROWS-1)*COLS*2);con_fill(0,ROWS-1,COLS,1,7);logy=ROWS-1;}}
  con_render();}

// ---- VT100-Teilmenge
#define TR (ROWS-1)
static void clr(struct term*t,int y,int x0,int x1){for(int x=x0;x<x1;x++){t->ch[y][x]=' ';t->at[y][x]=7;}}
void term_reset(struct term*t){void*c=t->ctx;void(*r)(void*,const char*)=t->reply;memset(t,0,sizeof*t);t->ctx=c;t->reply=r;t->bot=TR-1;t->fg=7;t->cur=true;for(int y=0;y<TR;y++)clr(t,y,0,COLS);}
static void sup(struct term*t,int a,int b,int n){while(n-->0){for(int y=a;y<b;y++){memcpy(t->ch[y],t->ch[y+1],COLS);memcpy(t->at[y],t->at[y+1],COLS);}clr(t,b,0,COLS);}}
static void sdn(struct term*t,int a,int b,int n){while(n-->0){for(int y=b;y>a;y--){memcpy(t->ch[y],t->ch[y-1],COLS);memcpy(t->at[y],t->at[y-1],COLS);}clr(t,a,0,COLS);}}
static void lf(struct term*t){if(t->y==t->bot)sup(t,t->top,t->bot,1);else if(t->y<TR-1)t->y++;}
static u8 mk(struct term*t){u8 f=t->fg|(t->bold?8:0),b=t->bg;return t->rev?(f&7)<<4|b:f|b<<4;}
static void csi(struct term*t,u8 c){
  int*p=t->par;int n=MAX(p[0],1);static const u8 map[8]={0,4,2,6,1,5,3,7};
  switch(c){
  case 'A':t->y=MAX(t->y-n,0);break;case 'B':t->y=MIN(t->y+n,TR-1);break;
  case 'C':t->x=MIN(t->x+n,COLS-1);break;case 'D':t->x=MAX(t->x-n,0);break;
  case 'G':t->x=MIN(n,COLS)-1;break;case 'd':t->y=MIN(n,TR)-1;break;
  case 'H':case 'f':t->y=MIN(n,TR)-1;t->x=MIN(MAX(p[1],1),COLS)-1;break;
  case 'J':if(p[0]==0){clr(t,t->y,t->x,COLS);for(int y=t->y+1;y<TR;y++)clr(t,y,0,COLS);}
    else{int e=p[0]==1?t->y:TR;for(int y=0;y<e;y++)clr(t,y,0,COLS);if(p[0]==1)clr(t,t->y,0,t->x+1);}break;
  case 'K':clr(t,t->y,p[0]?0:t->x,p[0]==1?t->x+1:COLS);break;
  case 'L':n=MIN(n,TR);if(t->y<=t->bot)sdn(t,t->y,t->bot,n);break;case 'M':n=MIN(n,TR);if(t->y<=t->bot)sup(t,t->y,t->bot,n);break;
  case 'S':sup(t,t->top,t->bot,MIN(n,TR));break;case 'T':sdn(t,t->top,t->bot,MIN(n,TR));break;
  case 'P':n=MIN(n,COLS-t->x);memmove(&t->ch[t->y][t->x],&t->ch[t->y][t->x+n],COLS-t->x-n);memmove(&t->at[t->y][t->x],&t->at[t->y][t->x+n],COLS-t->x-n);clr(t,t->y,COLS-n,COLS);break;
  case '@':n=MIN(n,COLS-t->x);memmove(&t->ch[t->y][t->x+n],&t->ch[t->y][t->x],COLS-t->x-n);memmove(&t->at[t->y][t->x+n],&t->at[t->y][t->x],COLS-t->x-n);clr(t,t->y,t->x,t->x+n);break;
  case 'X':clr(t,t->y,t->x,MIN(t->x+n,COLS));break;
  case 'r':{int a=n-1,b=p[1]?MIN(p[1],TR)-1:TR-1;if(a<b){t->top=a;t->bot=b;t->x=t->y=0;}break;}
  case 's':t->sx=t->x;t->sy=t->y;break;case 'u':t->x=t->sx;t->y=t->sy;break;
  case 'h':case 'l':if(t->priv&&p[0]==25)t->cur=c=='h';break;
  case 'n':if(p[0]==6&&t->reply){char b[24];snprintf(b,sizeof b,"\x1b[%d;%dR",t->y+1,MIN(t->x,COLS-1)+1);t->reply(t->ctx,b);}break;
  case 'm':for(int i=0;i<=t->np&&i<8;i++){int v=p[i];
    if(!v){t->fg=7;t->bg=0;t->bold=t->rev=false;}else if(v==1)t->bold=true;else if(v==22)t->bold=false;else if(v==7)t->rev=true;else if(v==27)t->rev=false;
    else if(v>=30&&v<38)t->fg=map[v-30];else if(v==39)t->fg=7;else if(v>=40&&v<48)t->bg=map[v-40];else if(v==49)t->bg=0;
    else if(v>=90&&v<98)t->fg=map[v-90]|8;}break;
  }
  if(c!='m')t->wrap=false;
}
void term_putc(struct term*t,u8 c){
  if(t->st==1){t->st=0;switch(c){
    case '[':t->st=2;memset(t->par,0,sizeof t->par);t->np=0;t->priv=false;break;
    case ']':t->st=3;break;case '(':case ')':t->st=4;break;
    case '7':t->sx=t->x;t->sy=t->y;break;case '8':t->x=t->sx;t->y=t->sy;break;
    case 'M':if(t->y==t->top)sdn(t,t->top,t->bot,1);else if(t->y)t->y--;break;case 'D':lf(t);break;case 'c':term_reset(t);break;}return;}
  if(t->st==2){if(c>='0'&&c<='9'){if(t->np<8)t->par[t->np]=MIN(t->par[t->np]*10+c-'0',9999);}else if(c==';'){if(t->np<8)t->np++;}else if(c=='?')t->priv=true;
    else if(c>=0x40){t->st=0;csi(t,c);}return;}
  if(t->st==3){if(c==7)t->st=0;else if(c==27)t->st=4;return;}
  if(t->st==4){t->st=0;return;}
  switch(c){case 27:t->st=1;return;case '\r':t->x=0;t->wrap=false;return;case '\n':lf(t);t->wrap=false;return;
    case 8:if(t->x)t->x--;t->wrap=false;return;case 9:t->x=MIN((t->x|7)+1,COLS-1);return;}
  if(c<32||c==127)return;
  u32 u=c;
  if(c>=0xC0){t->ulen=c<0xE0?1:c<0xF0?2:3;t->u=c&(0x3F>>t->ulen);return;}
  if(c>=0x80){if(!t->ulen)return;t->u=t->u<<6|(c&63);if(--t->ulen)return;u=t->u;}
  if(t->wrap){t->x=0;lf(t);t->wrap=false;}
  t->ch[t->y][t->x]=uni2cp(u);t->at[t->y][t->x]=mk(t);
  if(t->x==COLS-1)t->wrap=true;else t->x++;
}
void term_draw(struct term*t,int y0){for(int y=0;y<TR;y++)for(int x=0;x<COLS;x++)con_cell(x,y0+y,t->ch[y][x],t->at[y][x]);if(t->cur)con_cursor(t->x,y0+t->y);else con_cursor(-1,0);}
