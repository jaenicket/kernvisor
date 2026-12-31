// Prüft APIC, Interrupt-Sperre über CR8, Zeitgeber, I/O-APIC und die Befehle für Gerätezugriffe
typedef unsigned char u8;typedef unsigned short u16;typedef unsigned u32;typedef unsigned long u64;
extern u8 stubs[];volatile u32 cnt[256],eoi=1;static int row=1,col,bad;static volatile u8 rtc;
static void outb(u16 p,u8 v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}static u8 inb(u16 p){u8 v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static u32 inl(u16 p){u32 v;asm volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
#define LA(r) (*(volatile u32*)(0xFEE00000ul+(r)))
#define IOW(r,x) do{*(volatile u32*)0xFEC00000ul=(r);*(volatile u32*)0xFEC00010ul=(x);}while(0)
static u32 ior(u32 r){*(volatile u32*)0xFEC00000ul=r;return *(volatile u32*)0xFEC00010ul;}
static void ondev(u64 n);void irq(u64 n,u64*f){if(n<32){u16*s=(u16*)0xB8000;const char*t="AUSNAHME ";while(*t)*s++=0x4F00|*t++;*s++=0x4F30+n/10;*s++=0x4F30+n%10;for(int i=60;i>=0;i-=4)*s++=0x4F00|"0123456789ABCDEF"[f[0]>>i&15];for(;;)asm("hlt");}if(n>=0x90&&n<0xA0)ondev(n);else cnt[n]++;if(n==0x48){outb(0x70,12);rtc=inb(0x71);}if(eoi)LA(0xB0)=0;}
static void say(const char*t,int ok){u16*s=(u16*)0xB8000+row++*80+col;const char*k=ok?"OK     ":"FEHLER ";bad+=!ok;while(*k)*s++=(ok?0x200:0x400)|*k++;while(*t)*s++=0x700|(u8)*t++;}
static void cr8(u64 x){asm volatile("mov %0,%%cr8"::"r"(x));}static u64 gcr8(void){u64 x;asm volatile("mov %%cr8,%0":"=r"(x));return x;}
static void wait(u32 us){u32 a=inl(0x608);while((u32)(inl(0x608)-a)<us*3580ul/1000)asm("pause");}
static void ipi(u8 v){LA(0x300)=0x44000|v;}
// ---- mehrere Prozessoren
extern u8 ap[],ape[];static struct{u16 l;u64 a;}__attribute__((packed)) idtr;static volatile u32 seen,starts,go,shared,plain,sp,done,hit[8];
static void ondev(u64 n){asm volatile("lock incl %0":"+m"(hit[LA(0x20)>>24&7]));}
static void lk(void){u32 v;do{while(sp)asm("pause");v=1;asm volatile("xchgl %0,%1":"+r"(v),"+m"(sp));}while(v);}
static void work(int n){for(int i=0;i<20000;i++){asm volatile("lock incl %0":"+m"(shared));lk();plain++;asm volatile("":::"memory");sp=0;}asm volatile("lock incl %0":"+m"(done));}
void apmain(int n){asm volatile("lidt %0"::"m"(idtr));LA(0xF0)=0x1FF;LA(0x80)=0;asm volatile("lock orl %1,%0":"+m"(seen):"r"(1u<<n));asm volatile("lock incl %0":"+m"(starts));
  asm("sti");while(!go)asm("pause");work(n);for(;;)asm("hlt");}
static u32 ncpu(void){asm volatile("outw %0,%1"::"a"((u16)5),"Nd"((u16)0x510));return inb(0x511);}
static void icr(u32 dst,u32 x){LA(0x310)=dst<<24;LA(0x300)=x;}
#define T(x) do{if(!(x))no|=1u<<k_;k_++;}while(0)
void main(void){static struct{u16 a,s;u8 i,t;u16 b;u32 c,z;}__attribute__((packed)) idt[256];
  u16*s=(u16*)0xB8000;for(int i=0;i<2000;i++)s[i]=0x720;
  for(int i=0;i<256;i++){u64 a=(u64)stubs+i*16;idt[i].a=a;idt[i].s=8;idt[i].t=0x8E;idt[i].b=a>>16;idt[i].c=a>>32;}
  struct{u16 l;u64 a;}__attribute__((packed)) d={sizeof idt-1,(u64)idt};asm volatile("lidt %0"::"m"(d));idtr.l=d.l;idtr.a=d.a;
  outb(0x21,0xFF);outb(0xA1,0xFF);LA(0xF0)=0x1FF;LA(0x350)=0x10000;LA(0x80)=0;asm("sti");
  ipi(0x51);wait(3000);say("IPI an sich selbst",cnt[0x51]==1);
  cr8(5);ipi(0x51);wait(5000);say("CR8=5 sperrt Klasse 5",cnt[0x51]==1);say("CR8 erscheint im APIC",LA(0x80)==0x50&&gcr8()==5);
  ipi(0x61);wait(3000);say("Klasse 6 kommt durch",cnt[0x61]==1&&cnt[0x51]==1);
  cr8(4);wait(3000);say("CR8=4 gibt Klasse 5 frei",cnt[0x51]==2);
  cr8(15);ipi(0x51);ipi(0xE1);wait(5000);u32 a=cnt[0x51],b=cnt[0xE1];cr8(13);wait(3000);say("CR8=15, dann 13: nur Klasse 14",a==2&&!b&&cnt[0xE1]==1&&cnt[0x51]==2);cr8(0);wait(3000);say("CR8=0 gibt den Rest frei",cnt[0x51]==3);
  LA(0x80)=0x60;ipi(0x51);wait(3000);a=cnt[0x51];b=gcr8();LA(0x80)=0;wait(3000);say("Sperre über das APIC-Register",a==3&&b==6&&cnt[0x51]==4);
  asm("cli");ipi(0x52);wait(2000);a=cnt[0x52];asm("sti");wait(2000);say("cli und sti",!a&&cnt[0x52]==1);
  eoi=0;ipi(0x71);wait(1000);ipi(0x72);ipi(0x81);wait(2000);a=cnt[0x71]==1&&!cnt[0x72]&&cnt[0x81]==1;eoi=1;LA(0xB0)=0;LA(0xB0)=0;wait(3000);say("Vorrang ohne EOI",a&&cnt[0x72]==1);
  LA(0x3E0)=3;LA(0x320)=0x20040;LA(0x380)=25000000/16/100;for(int i=0;i<20;i++)asm("hlt");wait(200000);a=cnt[0x40];wait(500000);b=cnt[0x40]-a;LA(0x320)=0x10000;say("Zeitgeber 100 Hz",b>=47&&b<=53);
  LA(0x320)=0x41;LA(0x380)=25000000/16/50;wait(10000);a=cnt[0x41];wait(30000);say("Einmalzeitgeber 20 ms",!a&&cnt[0x41]==1&&LA(0x390)==0);
  LA(0x320)=0x40042;u32 lo,hi;asm("rdtsc":"=a"(lo),"=d"(hi));u64 t=((u64)hi<<32|lo);u32 q[4];asm("cpuid":"=a"(q[0]),"=b"(q[1]),"=c"(q[2]),"=d"(q[3]):"a"(0x15),"c"(0));u64 hz=(u64)q[2]*q[1]/q[0];t+=hz/50;asm("wrmsr"::"c"(0x6E0),"a"((u32)t),"d"((u32)(t>>32)));wait(10000);a=cnt[0x42];wait(30000);say("TSC-Frist 20 ms",!a&&cnt[0x42]==1);
  outb(0x43,0x34);outb(0x40,0xA9);outb(0x40,4);IOW(0x14,0x43);IOW(0x15,0);wait(100000);a=cnt[0x43];IOW(0x14,0x10043);b=cnt[0x43];wait(20000);say("PIT ueber I/O-APIC 1000 Hz",a>=90&&a<=110&&cnt[0x43]-b<=1);
  outb(0x70,12);inb(0x71);IOW(0x20,0x48);IOW(0x21,0);outb(0x70,11);outb(0x71,0x42);for(int i=0;i<50;i++){u32 c=cnt[0x48];while(cnt[0x48]==c)asm("pause");if(!(rtc&0x40))bad++;}a=inl(0x608);for(int i=0;i<256;i++){u32 c=cnt[0x48];while(cnt[0x48]==c)asm("pause");}b=(u32)(inl(0x608)-a)/3580;IOW(0x20,0x10048);outb(0x70,11);outb(0x71,2);say("Uhrenbaustein 1024 Hz",b>=230&&b<=300);
  // Befehlsformen
  volatile u32*r=&LA(0x310);u32 no=0,k_=0;*r=0x12000000;asm volatile("orl %1,%0":"+m"(*r):"r"(0x41000000u));T(*r==0x53000000);asm volatile("andl $0x0F000000,%0":"+m"(*r));T(*r==0x03000000);asm volatile("xorl %1,%0":"+m"(*r):"r"(0x30000000));T(*r==0x33000000);
  u32 x=0x77000000;asm volatile("xchgl %0,%1":"+r"(x),"+m"(*r));T(x==0x33000000&&*r==0x77000000);asm volatile("addl $0x01000000,%0":"+m"(*r));T(*r==0x78000000);asm volatile("subl %1,%0":"+m"(*r):"r"(0x08000000));T(*r==0x70000000);
  u8 z,c;asm("testl $0x10000000,%2;setz %0;cmpl $0x70000000,%2;sete %1":"=q"(z),"=q"(c):"m"(*r):"cc");T(!z&&c);asm("cmpl %2,%1;setb %0":"=q"(c):"m"(*r),"r"(0x80000000u):"cc");T(c);
  asm("movzbl (%1),%0":"=r"(x):"r"(0xFEE00313ul));T(x==0x70);asm("movb (%1),%%ah;movzbl %%ah,%0":"=c"(x):"d"(0xFEE00313ul):"rax");T(x==0x70);asm("movabs 0xFEE00310,%%eax;mov %%eax,%0":"=r"(x)::"rax");T(x==0x70000000);register u32 r9 asm("r9")=0x11000000;asm volatile("movl %1,(%0,%2,4)"::"r"(0xFEE00000ul),"r"(r9),"r"(0x310ul/4));T(*r==0x11000000);
  u32 k[4]={0x22000000,0,0,0};void*di=(void*)r;const void*si=k;u64 n=1;asm volatile("rep movsl":"+D"(di),"+S"(si),"+c"(n)::"memory");T(*r==0x22000000&&n==0&&si==k+1);di=k+1;si=(void*)0xFEE00310ul;asm volatile("movsl":"+D"(di),"+S"(si)::"memory");T(k[1]==0x22000000);di=(void*)r;asm volatile("stosl":"+D"(di):"a"(0x33000000):"memory");T(*r==0x33000000&&di==(void*)0xFEE00314ul);asm volatile("movl $0x44000000,%0":"=m"(*r));T(*r==0x44000000);
  u16*f=(u16*)0xB8000+row*80+60;for(int i=28;i>=0;i-=4)*f++=0x700|"0123456789ABCDEF"[no>>i&15];say("Befehlsformen am APIC",!no);say("I/O-APIC Version",(ior(1)&0xFF00FF)==0x170011);
  u32 nc=ncpu();if(nc>1){int r0=row;row=1;col=38;u32 all=(1u<<nc)-1,me=1;
    for(int i=0;i<ape-ap;i++)((volatile u8*)0x8000)[i]=ap[i];icr(0,0xC4500);wait(10000);icr(0,0xC4608);wait(200);icr(0,0xC4608);
    for(int i=0;i<300&&starts<nc-1;i++)wait(1000);say("alle Prozessoren gestartet",(seen|me)==all&&starts==nc-1);
    go=1;work(0);for(int i=0;i<20000&&done<nc;i++)wait(1000);say("gemeinsamer Zaehler und Sperre",done==nc&&shared==nc*20000&&plain==nc*20000);wait(20000);
    icr(0,0xC4091);wait(5000);a=!hit[0];for(u32 i=1;i<nc;i++)a&=hit[i]==1;say("IPI an alle anderen",a);
    icr(1,0x4092);wait(5000);a=hit[1]==2&&hit[0]==0;for(u32 i=2;i<nc;i++)a&=hit[i]==1;say("IPI an Prozessor 1",a);
    outb(0x43,0x34);outb(0x40,0xA9);outb(0x40,4);IOW(0x15,1u<<24);IOW(0x14,0x93);wait(100000);IOW(0x14,0x10093);wait(5000);b=hit[1]-2;say("PIT an Prozessor 1",hit[0]==0&&b>=85&&b<=112);
    icr(1,0x4500);wait(5000);a=hit[1];icr(1,0x4094);wait(5000);a=a==hit[1];go=0;icr(1,0x4608);wait(200);icr(1,0x4608);wait(100000);say("INIT haelt an, SIPI startet neu",a&&starts==nc);
    icr(1,0x4095);wait(5000);say("danach wieder erreichbar",hit[1]==(b+2)+1);row=r0;col=0;}
  row++;say(bad?"ERGEBNIS: Abweichungen":"ERGEBNIS: ALLES IN ORDNUNG",!bad);for(;;)asm("cli;hlt");}
