"""Sperre zwischen den Prozessorkernen (kv.h): gegenseitiger Ausschluss, faire Reihenfolge und Fortschritt, wenn ein wartender Kern gerade nicht rechnen darf.
Der Quelltext der Sperre läuft dafür mit Threads: einmal so viele wie Prozessoren, einmal viermal so viele.   Aufruf: lock_test.py"""
import re,subprocess,sys,os,tempfile
h=open('../src/kv.h').read();s=h[h.index('struct lock{'):h.index('extern struct lock kl;')];d=tempfile.mkdtemp()
open(d+'/t.c','w').write('''#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
typedef uint32_t u32;typedef uint64_t u64;typedef int32_t i32;u64 tsc_khz=2000000;
static inline u64 rdtsc(void){u32 a,d;__asm__ volatile("lfence;rdtsc":"=a"(a),"=d"(d));return a|(u64)d<<32;}
#define cpu_relax() __asm__ volatile("pause")
#define barrier() __asm__ volatile("":::"memory")
#define asm __asm__
'''+s+'''
static struct lock L;static u64 sum,cnt[64];static volatile int in,bad,stop;
static void*w(void*a){long k=(long)a;while(!stop){lock(&L);if(in++)bad=1;sum++;for(int i=0;i<20;i++)barrier();if(--in)bad=1;unlock(&L);cnt[k]++;for(int i=0;i<200;i++)barrier();}return 0;}
int main(int c,char**v){int n=atoi(v[1]);pthread_t p[64];L.next=L.cur=(u32)-5000;for(long i=0;i<n;i++)pthread_create(p+i,0,w,(void*)i);sleep(4);stop=1;for(int i=0;i<n;i++)pthread_join(p[i],0);
 u64 t=0,mi=~0ul,ma=0;for(int i=0;i<n;i++){t+=cnt[i];if(cnt[i]<mi)mi=cnt[i];if(cnt[i]>ma)ma=cnt[i];}printf("%d %lu %lu %lu\\n",bad||t!=sum||L.held,t,mi,ma);}''')
subprocess.run(['gcc','-O2','-w','-pthread','-o',d+'/t',d+'/t.c'],check=True);bad=0
for n in(1,2,os.cpu_count(),4*os.cpu_count()):
    f,t,a,b=map(int,subprocess.run([d+'/t',str(n)],capture_output=True,text=True,timeout=120).stdout.split());ok=not f and t>20000 and a>0
    bad+=not ok;print('OK     ' if ok else 'FEHLER ',f'{n} Threads: {t} Durchläufe, je Thread {a} bis {b}',flush=True)
print('Fehler:',bad);sys.exit(bad>0)
