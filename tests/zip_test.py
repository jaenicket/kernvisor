"""Packen und Entpacken aus zip.c gegen zlib: echte, zufällige und beschädigte Daten, mit Prüfung aller Speichergrenzen.
Aufruf: zip_test.py   (braucht nur gcc)"""
import ctypes,random,subprocess,sys,zlib,os,time
H='''#include <stdint.h>
#include <string.h>
#include <stdbool.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;typedef int32_t i32;
#define MIN(a,b) ({__typeof__(a) _a=(a);__typeof__(b) _b=(b);_a<_b?_a:_b;})
'''
open('/tmp/zt.c','w').write(H+open('../src/zip.c').read().replace('#include "kv.h"','')+'''
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>
static u32 r32(void){static u64 s=88172645463325252ull;s^=s<<13;s^=s>>7;s^=s<<17;return s>>11;}
#define DIE(...) do{printf(__VA_ARGS__);puts("");exit(1);}while(0)
int main(int c,char**v){FILE*f=fopen(v[1],"rb");static u8 d[1<<26];u32 N=fread(d,1,sizeof d,f);u64 in=0,out=0,zo=0;int art[6]={0};
 for(u32 k=0;k<(N>>16)+3000;k++){u32 n=k<N>>16?65536:1+r32()%65536;u8*s=malloc(n);if(k<N>>16)memcpy(s,d+(k<<16),n);
  else{int t=k%6;art[t]++;for(u32 i=0;i<n;i++)s[i]=t==0?r32():t==1?0:t==2?r32()%3:t==3?(i*i>>7)+(r32()%97==0):t==4?(i&4095)<9?r32():0:(i>40000||i<7000?s[i>6999?i%7000:0]*0+(i%7000)*31>>3:r32());}
  u32 cap=n+64;u8*o=malloc(cap);u32 z=zip(s,n,o,cap);if(!z||z>n+16)DIE("packen %u %u",n,z);
  u8*b=malloc(n);uLongf m=n;if(uncompress(b,&m,o,z)!=Z_OK||m!=n||memcmp(b,s,n))DIE("zlib liest es nicht: %u Bytes, Stück %u",n,k);
  u8*e=malloc(z);memcpy(e,o,z);memset(b,0,n);if(unzip(e,z,b,n)!=(i32)n||memcmp(b,s,n))DIE("Rundreise %u",k);
  if(n>1&&unzip(e,z,b,n-1)!=-1)DIE("Puffergrenze");
  in+=n;out+=z;uLongf q=compressBound(n);u8*w=malloc(q);int lv=k%10;z_stream x={0};deflateInit2(&x,lv,8,15,8,k%5);x.next_in=s;x.avail_in=n;x.next_out=w;x.avail_out=q;
  if(k%3==0){x.avail_in=n/2;deflate(&x,k%2?Z_FULL_FLUSH:Z_SYNC_FLUSH);x.avail_in+=n-n/2;}
  if(deflate(&x,Z_FINISH)==Z_STREAM_END){q=x.total_out;zo+=q;u8*g=malloc(q);memcpy(g,w,q);memset(b,0,n);if(unzip(g,q,b,n)!=(i32)n||memcmp(b,s,n))DIE("zlib-Daten Stufe %d Art %d",lv,k%5);
   for(int y=0;y<6;y++){u8*h=malloc(q);memcpy(h,g,q);u32 l=q;if(y<4)h[r32()%q]^=1<<r32()%8;else l=r32()%q;u8*t=malloc(l+1);memcpy(t,h,l);t=realloc(t,l?l:1);uLongf mm=n;i32 a=unzip(t,l,b,n);int zz=uncompress(b,&mm,t,l);if(a>=0&&zz!=Z_OK&&l>=8&&a==(i32)n&&memcmp(b,s,n))DIE("Schaden nicht bemerkt");free(t);free(h);}
   free(g);}
  deflateEnd(&x);free(w);free(e);free(b);free(o);free(s);}
 printf("%.1f MB, gepackt auf %.1f %%, zlib gemischt %.1f %%\\n",in/1e6,out*100.0/in,zo*100.0/in);return 0;}''')
subprocess.run(['gcc','-O1','-w','-g','-fsanitize=address,undefined','-fno-sanitize=alignment','-o','/tmp/zt','/tmp/zt.c','-lz'],check=True)
b=b''.join(open(f,'rb').read() for f in ['../src/kernvisor.elf','../src/web.c','../src/page.html','../build/guest-kernel','../README.md'] if os.path.exists(f));open('/tmp/zt.bin','wb').write(b[:8<<20])
r=subprocess.run(['/tmp/zt','/tmp/zt.bin'],capture_output=True,text=True);print(r.stdout+r.stderr[:1500]);print('OK     Packen und Entpacken' if not r.returncode else 'FEHLER Packen und Entpacken');sys.exit(r.returncode!=0)
