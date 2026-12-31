// Verändert aufgezeichnete TPM-Befehle zufällig und lässt sie das TPM im Kernel ausführen, gebaut mit ASAN. Aufruf: tpm_fuzz <Aufzeichnung> <Startwert> <Sekunden>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "kvtpm.h"
static uint64_t x;static uint32_t rn(void){x^=x<<13;x^=x>>7;x^=x<<17;return x>>16;}
static jmp_buf j;static uint64_t ms;
void kv_tpm_rnd(void*b,uint32_t n){for(uint8_t*p=b;n--;)*p++=rn();}
uint64_t kv_tpm_ms(void){return ms+=rn()%50;}
int _plat__IsCanceled(void){return rn()%4096==0;}
extern int g_inFailureMode;static void kv_fuzz_clear(void){g_inFailureMode=0;}
extern const char*s_failFunctionName;extern uint32_t s_failLine;
void _plat__Fail(void){longjmp(j,1);}
int main(int c,char**v){static uint8_t cor[1<<20];static struct{uint8_t*p;uint32_t n;}m[9000];FILE*f=fopen(v[1],"rb");size_t z=fread(cor,1,sizeof cor,f),nm=0;fclose(f);x=atoi(v[2])*0x9E3779B97F4A7C15ull+1;
  for(size_t o=0;o+10<=z;){uint32_t n=cor[o+2]<<24|cor[o+3]<<16|cor[o+4]<<8|cor[o+5];m[nm].p=cor+o;m[nm++].n=n;o+=n;}
  time_t end=time(0)+atoi(v[3]);unsigned long run=0,ok=0,fail=0;struct{const char*f;uint32_t l,n;}seen[64]={0};
  while(time(0)<end){if(setjmp(j)){fail++;for(int i=0;i<64;i++)if(!seen[i].f||(seen[i].f==s_failFunctionName&&seen[i].l==s_failLine)){seen[i].f=s_failFunctionName;seen[i].l=s_failLine;seen[i].n++;break;}
      kv_fuzz_clear();}
    if(!kv_tpm_power(0))abort();static uint32_t hs[8],nh;nh=0;                                      // jede Folge beginnt mit einem fabrikneuen TPM
    size_t at=rn()%4?0:rn()%nm;for(int k=0;k<400&&time(0)<end;k++,at=rn()%8?(at+1)%nm:rn()%nm){
      static const uint8_t st[12]={0x80,1,0,0,0,12,0,0,1,0x44,0,0};uint8_t*cmd=malloc(3968+128),*rsp=malloc(4096);uint32_t n=k?m[at].n:12;memcpy(cmd,k?m[at].p:st,n);
      if(k&&rn()%4){int q=1+rn()%3;while(q--){uint32_t o=n>10?6+rn()%(n-6):6;switch(rn()%8){
        case 0:cmd[o]=rn();break;case 1:cmd[o]^=1<<rn()%8;break;case 2:cmd[o]=0xFF;break;case 3:cmd[o]=0;break;
        case 4:if(n>12)n-=rn()%(n-11);break;case 5:{uint32_t g=1+rn()%64;if(n+g<3968){memmove(cmd+o+g,cmd+o,n-o);n+=g;}break;}
        case 6:if(nh&&n>=14){uint32_t h=hs[rn()%nh];cmd[10]=h>>24;cmd[11]=h>>16;cmd[12]=h>>8;cmd[13]=h;}break;case 7:{static const uint16_t w[]={0,1,2,4,5,6,8,0xB,0xC,0xD,0x10,0x12,0x14,0x16,0x18,0x1A,0x23,0x25,0x43,0x3FFF,0x7FFF,0x8000,0xFFFF};uint16_t a=w[rn()%23];if(o+1<n){cmd[o]=a>>8;cmd[o+1]=a;}}}}}
      cmd[2]=n>>24;cmd[3]=n>>16;cmd[4]=n>>8;cmd[5]=n;cmd=realloc(cmd,n);                            // passend groß: jeder Zugriff dahinter fällt auf
      uint32_t r=kv_tpm_exec(cmd,n,rsp,3968);run++;if(r<10||r>3968)abort();if(!rsp[6]&&!rsp[7]&&!rsp[8]&&!rsp[9]){ok++;if(r>=14&&(rsp[10]==0x80||rsp[10]==2||rsp[10]==3)){hs[nh++%8]=rsp[10]<<24|rsp[11]<<16|rsp[12]<<8|rsp[13];if(nh>8)nh=8;}}
      free(cmd);free(rsp);}}
  printf("%lu Befehle, %lu davon angenommen, %lu mal Fehlerzustand\n",run,ok,fail);for(int i=0;i<64&&seen[i].f;i++)printf("  %s:%u %u mal\n",seen[i].f,seen[i].l,seen[i].n);return 0;}
