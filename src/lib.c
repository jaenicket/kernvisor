// Kleine C-Bibliothek des Kernels
#include "kv.h"
void *memset(void*d,int c,size_t n){void*r=d;asm volatile("rep stosb":"+D"(d),"+c"(n):"a"(c):"memory");return r;}
void *memcpy(void*d,const void*s,size_t n){void*r=d;asm volatile("rep movsb":"+D"(d),"+S"(s),"+c"(n)::"memory");return r;}
void *memmove(void*d,const void*s,size_t n){
  if((u64)d-(u64)s>=n)return memcpy(d,s,n);
  u8*a=d;const u8*b=s;while(n--){a[n]=b[n];barrier();}return d;}
int memcmp(const void*a,const void*b,size_t n){const u8*x=a,*y=b;for(;n--;x++,y++)if(*x!=*y)return *x-*y;return 0;}
size_t strlen(const char*s){size_t n=0;while(s[n]){n++;barrier();}return n;}
int strcmp(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return (u8)*a-(u8)*b;}
char *strstr(const char*h,const char*n){size_t l=strlen(n);for(;*h;h++)if(!memcmp(h,n,l))return (char*)h;return 0;}
void strlcpy(char*d,const char*s,size_t n){size_t i=0;for(;s[i]&&i+1<n;i++)d[i]=s[i];d[i]=0;}

int vsnprintf(char*o,size_t cap,const char*f,va_list ap){
  size_t n=0;
#define P(c) do{char _c=(c);if(n+1<cap)o[n]=_c;n++;}while(0)
  for(;*f;f++){
    if(*f!='%'){P(*f);continue;}
    f++; bool left=false,zero=false;int w=0,l=0;int prec=-1;
    for(;;f++){if(*f=='-')left=true;else if(*f=='0')zero=true;else break;}
    if(*f=='*'){w=va_arg(ap,int);f++;}else while(*f>='0'&&*f<='9')w=w*10+*f++-'0';
    if(*f=='.'){f++;prec=0;if(*f=='*'){prec=va_arg(ap,int);f++;}else while(*f>='0'&&*f<='9')prec=prec*10+*f++-'0';}
    while(*f=='l'){l++;f++;}
    char tmp[24];const char*s=tmp;int len=0;
    switch(*f){
    case 'c':tmp[0]=va_arg(ap,int);len=1;break;
    case 's':s=va_arg(ap,const char*);if(!s)s="(null)";while((prec<0||len<prec)&&s[len])len++;zero=false;break;
    case 'd':case 'u':case 'x':case 'X':{
      u64 v;bool neg=false;
      if(*f=='d'){i64 x=l?va_arg(ap,long):va_arg(ap,int);neg=x<0;v=neg?-(u64)x:(u64)x;}
      else v=l?va_arg(ap,unsigned long):va_arg(ap,unsigned);
      int b=*f=='x'||*f=='X'?16:10,p=24;
      do{tmp[--p]=(*f=='X'?"0123456789ABCDEF":"0123456789abcdef")[v%b];v/=b;}while(v);
      if(neg){if(zero){P('-');w--;}else tmp[--p]='-';}
      s=tmp+p;len=24-p;break;}
    case '%':tmp[0]='%';len=1;break;
    default:tmp[0]='?';len=1;
    }
    if(!left)for(int i=len;i<w;i++)P(zero?'0':' ');
    for(int i=0;i<len;i++)P(s[i]);
    if(left)for(int i=len;i<w;i++)P(' ');
  }
  if(cap)o[MIN(n,cap-1)]=0;
  return (int)n;
}
int snprintf(char*o,size_t c,const char*f,...){va_list a;va_start(a,f);int r=vsnprintf(o,c,f,a);va_end(a);return r;}

#define LOGSZ 65536
static struct lock ll;
char klog[LOGSZ];u32 klog_len;
// Warteschlange für den Versand ans Netz: fertige Zeilen als Bytestrom mit '\n', unter ll, ältestes fällt bei Platzmangel weg
#define FQ 16384
static u8 fq[FQ];static u32 fqh,fqt;                // frei laufende Zähler, Füllstand = fqh-fqt
static void fq_push(const char*p,u32 n){            // nur unter ll aufrufen; eine vollständige Zeile ohne Zeilenwechsel
  if(n>FQ-1)n=FQ-1;
  while(FQ-(fqh-fqt)<n+1){while(fqt!=fqh&&fq[fqt&(FQ-1)]!='\n')fqt++;if(fqt!=fqh)fqt++;}   // Platz schaffen: älteste Zeile verwerfen
  for(u32 i=0;i<n;i++)fq[fqh++&(FQ-1)]=p[i];fq[fqh++&(FQ-1)]='\n';}
int klog_pop(char*o,u32 max){                        // eine Zeile entnehmen, ohne Zeilenwechsel, 0-terminiert; -1 wenn leer
  lock(&ll);if(fqh==fqt){unlock(&ll);return -1;}
  u32 r=fqt,k=0;while(r!=fqh&&fq[r&(FQ-1)]!='\n'){if(k+1<max)o[k++]=fq[r&(FQ-1)];r++;}
  if(r!=fqh)r++;fqt=r;unlock(&ll);o[k]=0;return (int)k;}
void kprintf(const char*f,...){
  char b[512],ts[24];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);
  int tl=log_stamp(ts);lock(&ll);
  for(const char*s=b;*s;){                          // jede Zeile einzeln mit Zeitstempel ablegen
    const char*nl=s;while(*nl&&*nl!='\n')nl++;size_t seg=nl-s;bool eol=*nl=='\n';
    if(klog_len+tl+seg+2>=LOGSZ){u32 cut=LOGSZ/2;memmove(klog,klog+cut,klog_len-cut);klog_len-=cut;}
    memcpy(klog+klog_len,ts,tl);klog_len+=tl;memcpy(klog+klog_len,s,seg);klog_len+=seg;
    if(eol){klog[klog_len++]='\n';if(seg)fq_push(s,seg);}klog[klog_len]=0;s=eol?nl+1:nl;}
  con_log(b);unlock(&ll);
}
void klog_clear(void){lock(&ll);klog_len=0;klog[0]=0;unlock(&ll);}   // Protokoll leeren (die Warteschlange ans Netz bleibt)
void panic(const char*f,...){
  asm volatile("cli");smp_stop();
  char b[512];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);
  con_clear(0x4F);
  con_put(2,1,0x4F,"KernVisor wurde angehalten");
  int y=3;char*p=b;
  while(*p&&y<ROWS-3){char*q=p;int n=0;while(*q&&*q!='\n'&&n<76)q++,n++;char c=*q;*q=0;con_put(2,y++,0x4F,p);*q=c;p=c=='\n'?q+1:q;}
  con_put(2,ROWS-2,0x4F,"Bitte den Rechner neu starten.");
  con_render();
  if(con_serial)for(p=b;*p;p++)serial_putc(*p);
  for(;;)asm volatile("cli;hlt");
}
u32 crc32(const void*d,size_t n){
  static u32 t[256];if(!t[1])for(u32 i=0;i<256;i++){u32 c=i;for(int k=0;k<8;k++)c=c&1?0xEDB88320^(c>>1):c>>1;t[i]=c;}
  u32 c=~0u;const u8*p=d;while(n--)c=t[(c^*p++)&255]^(c>>8);return ~c;}
u64 rnd64(void){
  static u64 s;u32 r[4];cpuid(1,0,r);u64 x=0;
  if(r[2]>>30&1)for(int i=0;i<10;i++){u8 ok;asm volatile("rdrand %0;setc %1":"=r"(x),"=q"(ok));if(ok)break;}
  s+=x^(rdtsc()*0x9E3779B97F4A7C15ul)^0x1234567;
  u64 z=s;z=(z^(z>>30))*0xBF58476D1CE4E5B9ul;z=(z^(z>>27))*0x94D049BB133111EBul;return z^(z>>31);}
