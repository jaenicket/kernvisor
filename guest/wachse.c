// Passt die Dateisysteme auf /root und /daten an die Größe ihrer Festplatten an. Läuft bei jedem Start, ohne C-Bibliothek.
static long sc(long n,long a,long b,long c){long r;asm volatile("syscall":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c):"rcx","r11","memory");return r;}
static long fit(const char*dir,const char*dev){
  static long fs[32];static unsigned long size,blocks;long d=sc(2,(long)dir,0,0),b=sc(2,(long)dev,0,0);
  if(d<0||b<0||sc(16,b,0x80081272,(long)&size)||sc(138,d,(long)fs,0)||fs[1]<=0)return 1;
  blocks=size/fs[1];return sc(16,d,0x40086610,(long)&blocks)!=0;}   // BLKGETSIZE64, fstatfs, EXT4_IOC_RESIZE_FS
void _start(void){long r=fit("/root","/dev/vda");fit("/daten","/dev/vdb");sc(60,r,0,0);for(;;);}
