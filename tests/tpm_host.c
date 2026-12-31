// Das TPM des Kernels als normales Programm: tpm_host <Datei für den dauerhaften Speicher> [Socket], Befehle über Standardeingabe oder Socket. tpm_host -r <Socket> verbindet tpm2-tools damit. REC=<Datei> zeichnet Befehle auf.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
#include <poll.h>
#include "kvtpm.h"
void kv_tpm_rnd(void*b,uint32_t n){getrandom(b,n,0);}
uint64_t kv_tpm_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000ull+t.tv_nsec/1000000;}
int _plat__IsCanceled(void){return 0;}
void _plat__Fail(void){extern uint32_t s_failFunction,s_failLine,s_failCode;extern const char*s_failFunctionName;fprintf(stderr,"TPM-Fehlerzustand %s:%u code %u\n",s_failFunctionName,s_failLine,s_failCode);abort();}
static int rd(void*b,size_t n){char*p=b;while(n){ssize_t r=read(0,p,n);if(r<=0)return 0;p+=r;n-=r;}return 1;}
static struct sockaddr_un sa={.sun_family=AF_UNIX};
static int relay(const char*p){int s=socket(AF_UNIX,SOCK_STREAM,0);strcpy(sa.sun_path,p);if(connect(s,(void*)&sa,sizeof sa))return 9;char b[8192];struct pollfd f[2]={{0,POLLIN},{s,POLLIN}};
  for(;;){poll(f,2,-1);if(f[1].revents){int n=read(s,b,sizeof b);if(n<=0)return 0;write(1,b,n);}if(f[0].revents){int n=read(0,b,sizeof b);if(n<=0)return 0;write(s,b,n);}}}
int main(int c,char**v){if(c==3&&!strcmp(v[1],"-r"))return relay(v[2]);static unsigned char nv[KV_NVSIZE],cmd[4096],rsp[4096];FILE*f=fopen(v[1],"rb");int ok=f&&fread(nv,1,sizeof nv,f)==sizeof nv;if(f)fclose(f);
  if(!kv_tpm_power(ok?nv:0))return 1;
  int ls=-1;signal(SIGPIPE,SIG_IGN);if(c==3){ls=socket(AF_UNIX,SOCK_STREAM,0);strcpy(sa.sun_path,v[2]);unlink(v[2]);if(bind(ls,(void*)&sa,sizeof sa)||listen(ls,9))return 8;}
again:if(ls>=0){int a=accept(ls,0,0);if(a<0)return 7;dup2(a,0);dup2(a,1);close(a);}
  while(rd(cmd,10)){uint32_t n=cmd[2]<<24|cmd[3]<<16|cmd[4]<<8|cmd[5];if(n<10||n>sizeof cmd||!rd(cmd+10,n-10))return 2;if(getenv("REC")){FILE*g=fopen(getenv("REC"),"ab");fwrite(cmd,1,n,g);fclose(g);}uint32_t r=kv_tpm_exec(cmd,n,rsp,sizeof rsp-128);if(write(1,rsp,r)!=(ssize_t)r)return 3;
    if(kv_nv_changed){kv_nv_changed=0;f=fopen(v[1],"wb");fwrite(kv_nv,1,KV_NVSIZE,f);fclose(f);}}
  if(ls>=0)goto again;return 0;}
