// Alarme: der Host prüft laufend einige Zustände und meldet, wenn etwas Aufmerksamkeit braucht.
// Jeder Alarm nimmt sich von selbst wieder zurück, sobald der Grund wegfällt. Auslösen und Entwarnung stehen im Protokoll.
#include "kv.h"

enum{AL_INFO=1,AL_WARN=2,AL_CRIT=3};
struct alarm{u8 on,sev;int vm;u32 since;char text[300];char subj[120];};
#define NAL (3*MAXVM+2+16+4+1)       // 0: Datenspeicher, 1: Wartungsmodus, 2..2+MAXVM-1: Fehler je VM, danach Snapshot je VM, danach Gesundheit je Datenträger, danach Verbindung je Netzwerkkarte, danach der Spiegel, danach Sicherungen je VM
static struct alarm A[NAL];

static void set(int k,bool want,u8 sev,int vm,const char*text,const char*subj){
  struct alarm*a=&A[k];
  if(want){
    if(!a->on){a->on=1;a->since=clock_sec();kprintf("Alarm: %s\n",text);}
    else if(a->sev!=sev)kprintf("Alarm: %s\n",text);        // Stufe hat sich geändert (z. B. Warnung wird kritisch)
    a->sev=sev;a->vm=vm;strlcpy(a->text,text,sizeof a->text);strlcpy(a->subj,subj,sizeof a->subj);
  }else if(a->on){a->on=0;kprintf("Entwarnung: %s\n",a->subj);}
}

void alarm_tick(u64 t){                                      // etwa jede Sekunde
  (void)t;char b[300],s[120];
  if(store_blk&&store.sectors){                              // Datenspeicher wird knapp
    u64 fr=store_free_sectors(),tot=store.sectors,pct=fr*100/tot;
    snprintf(b,sizeof b,"Der Datenspeicher ist fast voll: noch %lu MB von %lu MB frei.",fr/2048,tot/2048);
    set(0,pct<15,pct<5?AL_CRIT:AL_WARN,-1,b,"Der Datenspeicher hat wieder genug freien Platz.");
  }else set(0,false,0,-1,"","");
  set(1,storex.maint!=0,AL_INFO,-1,"Der Wartungsmodus ist eingeschaltet. Der Host startet keine VMs.","Der Wartungsmodus ist ausgeschaltet.");
  blk_health(t);static u8 hot[16];
  for(int i=0;i<nblks;i++){struct blk*d=blks[i];struct health*h=&d->h;const char*w=0;u8 sv=AL_WARN;
    int lim=d->bus[0]=='N'?75:60;hot[i]=h->ok&&((h->why&2)||h->temp>=lim-(hot[i]?5:0));       // erst 5 Grad darunter Entwarnung
    if(h->ok){
      if(h->bad){sv=AL_CRIT;w=h->why&8?"nimmt keine Daten mehr an. Sichere deine VMs und tausche ihn aus.":h->why&1?"hat kaum noch Reserveblöcke. Sichere deine VMs und tausche ihn bald aus.":"rechnet mit seinem baldigen Ausfall. Sichere deine VMs und tausche ihn aus.";}
      else if(h->err)w="hat Stellen, die er nicht mehr lesen kann. Sichere deine VMs und behalte ihn im Auge.";
      else if(h->used>=90)w="ist fast abgenutzt. Plane einen Austausch ein.";
      else if(hot[i])w="ist sehr warm. Prüfe die Kühlung.";}
    snprintf(b,sizeof b,"Datenträger %d (%s) %s",i+1,d->model,w?w:"");snprintf(s,sizeof s,"Datenträger %d (%s) ist wieder in Ordnung.",i+1,d->model);
    set(2+2*MAXVM+i,w!=0,sv,-1,b,s);}
  {const char*m=mir_lost();snprintf(b,sizeof b,"Der Datenspeicher ist nicht mehr gespiegelt: %s %s. Alle VMs laufen weiter. Richte im Überblick einen neuen Spiegel ein.",m&&m[0]?m:"Der zweite Datenträger",m&&m[0]?"ist ausgefallen oder fehlt":"fehlt");
   set(22+2*MAXVM,m!=0,AL_CRIT,-1,b,"Der Hinweis zum Spiegel des Datenspeichers ist erledigt.");}
  for(int i=0;i<nnics;i++){struct nic*n=nics[i];bool lost=n->was&&!n->on;            // nur Karten, die seit dem Start schon Verbindung hatten
    if(uplink&&uplink->on)snprintf(b,sizeof b,"Netzwerkkarte %d (%s) hat ihre Verbindung verloren. Das Netzwerk läuft über %s weiter. Prüfe das Kabel.",i+1,n->name,uplink->name);
    else snprintf(b,sizeof b,"Netzwerkkarte %d (%s) hat ihre Verbindung verloren. Prüfe das Kabel.",i+1,n->name);
    snprintf(s,sizeof s,"Netzwerkkarte %d (%s) hat wieder Verbindung.",i+1,n->name);set(18+2*MAXVM+i,lost,AL_WARN,-1,b,s);}
  for(int i=0;i<MAXVM;i++){
    bool used=store.vm[i].used;
    bool err=used&&vm_state(i)==VM_ERROR;                    // eine VM steckt in einem Fehler
    snprintf(b,sizeof b,"VM %d (%s) meldet einen Fehler: %s",i+1,store.vm[i].name,vm_err(i));
    snprintf(s,sizeof s,"VM %d (%s) meldet keinen Fehler mehr.",i+1,store.vm[i].name);
    set(2+i,err,AL_CRIT,i,b,s);
    const char*se=used?snap_err(i):"";                       // der letzte Snapshot ist nicht entstanden
    bool sf=se&&se[0];
    snprintf(b,sizeof b,"Der letzte Snapshot von VM %d (%s) ist nicht entstanden: %s",i+1,store.vm[i].name,se);
    snprintf(s,sizeof s,"Der Hinweis zum Snapshot von VM %d (%s) ist erledigt.",i+1,store.vm[i].name);
    set(2+MAXVM+i,sf,AL_WARN,i,b,s);
    const char*be=used?nas_err(i):"";                        // die letzte Sicherung auf das Netzlaufwerk ist nicht gelungen
    snprintf(b,sizeof b,"VM %d (%s) ließ sich nicht auf das Netzlaufwerk sichern: %s",i+1,store.vm[i].name,be);
    snprintf(s,sizeof s,"Der Hinweis zur Sicherung von VM %d (%s) ist erledigt.",i+1,store.vm[i].name);
    set(23+2*MAXVM+i,be[0]!=0,AL_WARN,i,b,s);
  }
}

int alarm_count(void){int n=0;for(int i=0;i<NAL;i++)n+=A[i].on;return n;}
bool alarm_get(int n,int*sev,int*vm,const char**text,u32*since){   // den n-ten aktiven Alarm holen
  for(int i=0;i<NAL;i++)if(A[i].on){if(!n--){*sev=A[i].sev;*vm=A[i].vm;*text=A[i].text;*since=A[i].since;return true;}}
  return false;}
