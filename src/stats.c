// Auslastung: Prozessor, Festplatte und Netzwerk je VM und für den ganzen Host.
// Zwei Aufzeichnungen im Arbeitsspeicher: alle 5 Sekunden für die letzte Stunde und alle 5 Minuten für den letzten Tag.
#include "kv.h"
#define NR 2
static const struct{u32 sec,n,at;}ring[NR]={{5,720,0},{300,288,720}};
struct ser{struct sample s[1008];u32 cnt[NR],pos[NR];struct load last[NR];u32 mem[NR];};   // last: Zählerstand am Ende des vorigen Werts
static struct ser ser[MAXVM+1];                    // der letzte Eintrag gehört dem Host
static u64 due[NR],began[NR];
void stats_reset(int i){struct ser*s=&ser[i];struct load l;vm_load(i,&l);memset(s,0,sizeof*s);for(int r=0;r<NR;r++)s->last[r]=l;}
static u32 rate(u64 a,u64 b,u64 us){u64 d=a>b?a-b:0;u64 v=d>~0ul/1000000?~0u:d*1000000/us;return MIN(v,0xFFFFFFFFul);}
void stats_tick(u64 t){                            // etwa jede Sekunde
  static bool up;if(!up){up=true;for(int r=0;r<NR;r++){began[r]=t;due[r]=t+ring[r].sec*1000000ul;}for(int i=0;i<=MAXVM;i++)stats_reset(i);return;}
  static struct load now[MAXVM+1];
  for(int i=0;i<=MAXVM;i++){vm_load(i,&now[i]);for(int r=0;r<NR;r++)ser[i].mem[r]=MAX(ser[i].mem[r],now[i].mem);}
  for(int r=0;r<NR;r++){if(t<due[r])continue;u64 us=t-began[r];began[r]=t;due[r]+=ring[r].sec*1000000ul;if(due[r]<=t)due[r]=t+ring[r].sec*1000000ul;
    for(int i=0;i<=MAXVM;i++){struct ser*s=&ser[i];struct load*a=&now[i],*b=&s->last[r];struct sample*p=&s->s[ring[r].at+s->pos[r]];
      p->cpu=a->busy>b->busy?MIN((a->busy-b->busy)*1000/us/MAX(a->cpus,1u),1000ul):0;p->rd=rate(a->rd,b->rd,us);p->wr=rate(a->wr,b->wr,us);p->rx=rate(a->rx,b->rx,us);p->tx=rate(a->tx,b->tx,us);
      p->mem=s->mem[r];s->mem[r]=0;*b=*a;s->pos[r]=(s->pos[r]+1)%ring[r].n;s->cnt[r]=MIN(s->cnt[r]+1,ring[r].n);}}
}
u32 stats_get(int i,int r,u32*o){                  // Kopf aus vier Zahlen, dann die Werte vom ältesten zum neuesten. Rückgabe in Bytes
  struct ser*s=&ser[i];u32 n=s->cnt[r];o[0]=ring[r].sec;o[1]=n;o[2]=(now_us()-began[r])/1000000;o[3]=ring[r].n;struct sample*d=(void*)(o+4);
  for(u32 k=0;k<n;k++)d[k]=s->s[ring[r].at+(s->pos[r]+ring[r].n-n+k)%ring[r].n];
  return 16+n*sizeof*d;}
