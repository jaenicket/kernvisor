// Tastatur: PS/2, USB (über xhci.c) und serielle Konsole
#include "kv.h"
int kbd_layout;static int q[128];static u32 qh,qt;static bool shift,ctrl,altgr,caps,ps2;
static void push(int k){if(k&&qh-qt<128)q[qh++%128]=k;}
int key_get(void){return qt==qh?0:q[qt++%128];}
// Set-1-Scancodes 0x00..0x58; 0x56 ist die Taste neben der linken Umschalttaste
static const u16 us[2][0x3A]={
 {0,27,'1','2','3','4','5','6','7','8','9','0','-','=',8,9,'q','w','e','r','t','y','u','i','o','p','[',']','\r',0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '},
 {0,27,'!','@','#','$','%','^','&','*','(',')','_','+',8,9,'Q','W','E','R','T','Y','U','I','O','P','{','}','\r',0,'A','S','D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V','B','N','M','<','>','?',0,'*',0,' '}};
static const u16 de[3][0x3A]={
 {0,27,'1','2','3','4','5','6','7','8','9','0',0xDF,0xB4,8,9,'q','w','e','r','t','z','u','i','o','p',0xFC,'+','\r',0,'a','s','d','f','g','h','j','k','l',0xF6,0xE4,'^',0,'#','y','x','c','v','b','n','m',',','.','-',0,'*',0,' '},
 {0,27,'!','"',0xA7,'$','%','&','/','(',')','=','?','`',8,9,'Q','W','E','R','T','Z','U','I','O','P',0xDC,'*','\r',0,'A','S','D','F','G','H','J','K','L',0xD6,0xC4,0xB0,0,'\'','Y','X','C','V','B','N','M',';',':','_',0,'*',0,' '},
 {[3]=0xB2,[4]=0xB3,[8]='{',[9]='[',[10]=']',[11]='}',[12]='\\',[16]='@',[18]=0x20AC,[27]='~',[50]=0xB5}};
void (*raw_key)(u8,bool,bool);
bool char2sc(int k,u8*c,bool*ext,bool*sh,bool*ct){          // Zeichen der seriellen Konsole als US-Tastendruck
  *ext=*sh=*ct=false;
  static const struct{int k;u8 c;}sp[]={{K_UP,0x48},{K_DOWN,0x50},{K_LEFT,0x4B},{K_RIGHT,0x4D},{K_HOME,0x47},{K_END,0x4F},{K_PGUP,0x49},{K_PGDN,0x51},{K_DEL,0x53},{K_INS,0x52}};
  for(int i=0;i<10;i++)if(sp[i].k==k){*c=sp[i].c;*ext=true;return true;}
  if(k>=K_F1&&k<=K_F10){*c=0x3B+k-K_F1;return true;}if(k==K_F11||k==K_F12){*c=0x57+k-K_F11;return true;}
  for(int s=0;s<2;s++)for(int i=1;i<0x3A;i++)if(us[s][i]==k&&i!=0x37){*c=i;*sh=s;return true;}
  if(k>0&&k<27){*ct=true;for(int i=1;i<0x3A;i++)if(us[0][i]==k+96){*c=i;return true;}}return false;}
void input_scancode(u8 c,bool ext,bool up){
  if(raw_key){if(c==0x58&&!ext){if(!up)push(K_F12);return;}raw_key(c,ext,up);return;}
  if(c==0x2A||c==0x36){if(!ext)shift=!up;return;}
  if(c==0x1D){ctrl=!up;return;}
  if(c==0x38){if(ext)altgr=!up;return;}
  if(up)return;
  if(c==0x3A){caps=!caps;return;}
  if(c>=0x3B&&c<=0x44){push(K_F1+c-0x3B);return;}
  if(c==0x57||c==0x58){push(K_F11+c-0x57);return;}
  if(ext){switch(c){case 0x48:push(K_UP);return;case 0x50:push(K_DOWN);return;case 0x4B:push(K_LEFT);return;case 0x4D:push(K_RIGHT);return;
    case 0x47:push(K_HOME);return;case 0x4F:push(K_END);return;case 0x49:push(K_PGUP);return;case 0x51:push(K_PGDN);return;case 0x53:push(K_DEL);return;case 0x52:push(K_INS);return;
    case 0x1C:push('\r');return;case 0x35:push('/');return;}return;}
  if(c>=0x47&&c<=0x53){push("789-456+1230,"[c-0x47]);return;}        // Ziffernblock
  if(c==0x56){int k=kbd_layout?(shift?'|':'\\'):(altgr?'|':shift?'>':'<');push(k);return;}
  if(c>=0x3A)return;
  int k=kbd_layout?us[shift][c]:de[altgr?2:shift][c];
  if(caps){if(k>='a'&&k<='z')k-=32;else if(k>='A'&&k<='Z')k+=32;}
  if(ctrl&&k<128){if(k>='a'&&k<='z')k-=96;else if(k>='A'&&k<='_')k-=64;}
  push(k);
}
static bool kbw(u8 p,u8 v){for(int i=0;i<20000;i++){if(!(inb(0x64)&2)){outb(p,v);return true;}udelay(1);}return false;}
static int kbr(void){for(int i=0;i<20000;i++){if(inb(0x64)&1)return inb(0x60);udelay(1);}return -1;}
void input_init(void){
  if(inb(0x64)==0xFF){kprintf("PS/2: kein Controller\n");return;}
  for(int i=0;i<32&&(inb(0x64)&1);i++)inb(0x60);
  kbw(0x64,0xAD);kbw(0x64,0xA7);while(inb(0x64)&1)inb(0x60);
  kbw(0x64,0x20);int c=kbr();if(c>=0){kbw(0x64,0x60);kbw(0x60,(c&~0x33)|0x60);}   // Übersetzung an, Interrupts aus, Maus aus
  kbw(0x64,0xAE);kbw(0x60,0xF4);kbr();ps2=true;kprintf("PS/2: Tastaturcontroller bereit\n");
}
void input_poll(void){
  static bool e0;static int skip;
  if(ps2)for(int i=0;i<16;i++){u8 s=inb(0x64);if(!(s&1)||s==0xFF)break;u8 c=inb(0x60);if(s&0x20)continue;
    if(skip){skip--;continue;}
    if(c==0xE0){e0=true;continue;}if(c==0xE1){skip=5;continue;}
    if(c==0xFA||c==0xFE||c==0){e0=false;continue;}
    input_scancode(c&0x7F,e0,c>>7);e0=false;}
  xhci_poll();
  static u8 st,par;static u32 u;static int ul;static u64 esc;int c;
  while((c=serial_getc())>=0){
    if(st==1){if(c=='['||c=='O'){st=c=='['?2:3;par=0;continue;}push(27);st=0;}
    if(st>=2){if(c>='0'&&c<='9'){par=par*10+c-'0';continue;}st=0;
      switch(c){case 'A':push(K_UP);break;case 'B':push(K_DOWN);break;case 'C':push(K_RIGHT);break;case 'D':push(K_LEFT);break;case 'H':push(K_HOME);break;case 'F':push(K_END);break;
      case 'P':case 'Q':case 'R':case 'S':push(K_F1+c-'P');break;
      case '~':{static const u16 m[]={0,K_HOME,K_INS,K_DEL,K_END,K_PGUP,K_PGDN,K_HOME,K_END,0,0,K_F1,K_F2,K_F3,K_F4,K_F5,0,K_F6,K_F7,K_F8,K_F9,K_F10,0,K_F11,K_F12};if(par<25)push(m[par]);break;}}continue;}
    if(c==27){st=1;esc=now_us();continue;}
    if(c==127)c=8;if(c=='\n')c='\r';
    if(c>=0xC0){ul=c<0xE0?1:c<0xF0?2:3;u=c&(0x3F>>ul);continue;}
    if(c>=0x80){if(ul){u=u<<6|(c&63);if(!--ul)push(u);}continue;}
    push(c);}
  if(st==1&&now_us()-esc>50000){st=0;push(27);}
}
