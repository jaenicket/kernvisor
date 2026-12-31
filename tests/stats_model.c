// Rechnet die Aufzeichnung der Auslastung über 30 Stunden durch.   cc -O1 -include stdio.h -o /tmp/stats_model stats_model.c && /tmp/stats_model
#define kprintf kv_kprintf
#include "../src/kv.h"
#undef strlcpy
int printf(const char*,...);
static u64 T;static struct load L[MAXVM+1];u64 now_us(void){return T;}void vm_load(int i,struct load*l){*l=L[i];}
#include "../src/stats.c"
int main(void){static u32 b[8192];int bad=0;for(int i=0;i<=MAXVM;i++)L[i].cpus=i==MAXVM?4:2;
#define CK(x,t) do{int o=(x);bad+=!o;printf("%s %s\n",o?"OK    ":"FEHLER",t);}while(0)
  T=1000000;stats_tick(T);u64 s=0;
  for(int k=0;k<30*3600;k++){T+=1000000+k%7;s++;L[3].busy+=1000000;L[3].wr+=2000000;L[3].rx+=(k/3600)*1000;L[3].mem=k>=28*3600?0:512;L[MAXVM].busy+=1000000;L[MAXVM].mem=700;stats_tick(T);if(k==17){u32 n=stats_get(3,0,b);CK(b[1]==3&&n==16+72&&b[2]<=3,"nach 18 Sekunden drei Werte");}
    if(k==100){stats_reset(5);stats_get(5,0,b);CK(!b[1],"Zurücksetzen leert eine VM");}}
  stats_get(3,0,b);struct sample*q=(void*)(b+4);CK(b[0]==5&&b[1]==720,"eine Stunde in 720 Werten");CK(q[719].cpu>=499&&q[719].cpu<=501&&q[719].wr>1990000&&q[719].wr<2010000&&!q[719].mem,"Mittelwerte je Sekunde");
  stats_get(3,1,b);CK(b[0]==300&&b[1]==288,"ein Tag in 288 Werten");CK(q[0].rx>=5900&&q[0].rx<=6100&&q[287].rx>=28900&&q[287].rx<=29100,"Reihenfolge vom ältesten zum neuesten");
  int off=0;for(int i=0;i<288;i++)off+=!q[i].mem;CK(off>=23&&off<=24,"Zeiten ohne Betrieb erkennbar");
  stats_get(MAXVM,1,b);CK(q[287].cpu>=249&&q[287].cpu<=251&&q[287].mem==700,"Host verteilt auf vier Kerne");
  L[3].wr=5;T+=6000000;stats_tick(T);stats_get(3,0,b);CK(q[719].wr==0,"kleinerer Zählerstand ergibt keine Sprünge");
  printf("Fehler: %d\n",bad);return bad;}
