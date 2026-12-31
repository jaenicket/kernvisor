// VMs von einem anderen KernVisor-Host übernehmen. Dieser Host meldet sich dort wie ein Browser an und holt die Sicherung der VM ab.
// Die Gegenstelle weist sich mit dem Fingerabdruck ihres Zertifikats aus. Das Passwort geht erst nach dessen Bestätigung auf die Reise.
// Beim Umziehen verschwindet das Original erst, wenn hier alles sicher gespeichert ist und es inzwischen nicht gelaufen ist.
#include "net.h"
#define CAP (FRAME-1)
struct pv{u8 i,state,sus,prio,cap,autost,snaps,live,vcpu,mac[6],mac2[6];bool two;u32 mem,runs,reserve,limit,netcap,macfree,promisc,order,sdelay;u64 disk;char name[20],note[96];};
static struct{u8 step,ip[16];bool want,job,del,was,here,bad,live,run,went;int tries,vm,cnt,cur;u64 nx,end,used;char user[20],pw[132],cook[33],msg[200],name[20];u8 fp[32];
  struct pv v[MAXVM];struct conn*c;u8*b;u32 n,hl;int st,cs;u64 left;char rq[768];}M;
static void wipe(void*p,u32 n){volatile u8*q=p;while(n--)*q++=0;}
static void drop(void){if(M.c){struct conn*c=M.c;M.c=0;tcp_abort(c);}M.want=false;}
static void unlive(void){if(M.job&&M.live&&M.here){M.here=false;if(M.step!=MV_DEL){bk_import_undo();kprintf("Übernahme: angefangene VM entfernt\n");}}}      // Umzug im Betrieb: Das Original läuft dort weiter, hier bleibt nichts zurück
void mv_end(void){drop();unlive();if(M.job&&M.step==MV_COPY)bk_import_abort("Übernahme abgebrochen");if(M.b)frame_free((u64)M.b);wipe(&M,sizeof M);}
static void say(const char*m,bool bad){strlcpy(M.msg,m,sizeof M.msg);M.bad=bad;if(m[0])kprintf("Übernahme: %s\n",m);}
// ---- Anfragen
static void ask(int step,bool post,const char*path,const char*body){char a[46],ip[50];net_str(M.ip,a);snprintf(ip,sizeof ip,strstr(a,":")?"[%s]":"%s",a);M.step=step;
  snprintf(M.rq,sizeof M.rq,"%s /api/%s HTTP/1.1\r\nHost: %s\r\nX-KernVisor: 1\r\nConnection: %s\r\nCookie: kvsitzung=%s\r\nContent-Length: %u\r\n\r\n%s",post?"POST":"GET",path,ip,step==MV_COPY&&M.live?"keep-alive":"close",M.cook,(u32)strlen(body),body);      // beim Umzug im Betrieb folgt später noch die Freigabe für die Pause
 
  drop();M.want=true;M.tries=0;M.nx=0;M.n=M.hl=0;M.st=M.cs=0;M.left=0;}
static void list(int step){ask(step,false,"state","");}
static void fail(const char*m){                      // nach einem Fehler zurück zur Liste oder zur Anmeldung
  if(M.job&&M.step==MV_DEL)m="Unklar ist, ob der andere Host das Original noch entfernt hat. Hier liegt die VM vollständig. Starte sie nur, wenn sie dort fehlt.";
  drop();unlive();if(M.job&&M.step==MV_COPY)bk_import_abort(m);bool back=M.job&&M.was&&!M.here&&M.step!=MV_START;M.job=back;say(m,true);
  if(back){char p[40];snprintf(p,sizeof p,"vm?op=start&i=%d",M.cur);ask(MV_START,true,p,"");return;}      // die VM war vorher eingeschaltet
  M.step=M.cook[0]?MV_READY:MV_LOGIN;}
// ---- JSON: nur so viel, wie der Zustand des anderen Hosts braucht. Der Text endet immer mit 0
static const char*ws(const char*p){while(*p==' '||*p=='\n'||*p=='\r'||*p=='\t')p++;return p;}
static const char*skip(const char*p){                // hinter einen Wert, 0 bei unvollständigem Text
  int d=0;p=ws(p);do{if(!*p)return 0;if(*p=='"'){for(p++;*p&&*p!='"';p++)if(*p=='\\'&&p[1])p++;if(!*p)return 0;p++;}else if(*p=='{'||*p=='['){d++;p++;}else if(*p=='}'||*p==']'){d--;p++;if(d<0)return 0;}
    else if(d&&(*p==','||*p==':'))p++;else{const char*s=p;while(*p&&*p!=','&&*p!='}'&&*p!=']'&&*p!=':'&&*p!='"'&&*p!='{'&&*p!='[')p++;if(p==s)return 0;}p=d?ws(p):p;}while(d);return p;}
static const char*get(const char*o,const char*key){  // Wert zu einem Namen im Objekt o
  if(!o||*(o=ws(o))!='{')return 0;u32 n=strlen(key);o=ws(o+1);while(*o=='"'){const char*k=o+1;if(!(o=skip(o)))return 0;bool hit=(u32)(o-1-k)==n&&!memcmp(k,key,n);o=ws(o);if(*o!=':')return 0;o=ws(o+1);if(hit)return o;if(!(o=skip(o)))return 0;o=ws(o);if(*o!=',')return 0;o=ws(o+1);}return 0;}
static u64 val(const char*o,const char*key,u64 def){const char*p=get(o,key);if(!p||*p<'0'||*p>'9')return def;u64 v=0;while(*p>='0'&&*p<='9'&&v<1ul<<56)v=v*10+*p++-'0';return v;}
static void str(const char*o,const char*key,char*d,u32 cap){const char*p=get(o,key);u32 i=0;if(p&&*p=='"')for(p++;*p&&*p!='"'&&i+1<cap;p++){if(*p=='\\'&&p[1])p++;d[i++]=*p;}d[i]=0;}
static bool macof(const char*o,const char*key,u8*m){char t[20];str(o,key,t,20);for(int i=0;i<6;i++){int v=0;for(int k=0;k<2;k++){char c=t[i*3+k];int x=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;if(x<0)return false;v=v*16+x;}m[i]=v;if(t[i*3+2]!=(i<5?':':0))return false;}return !(m[0]&1);}
static bool here(const u8*m){for(int i=0;i<MAXVM;i++)if(store.vm[i].used&&(!memcmp(store.vm[i].mac,m,6)||(store.nic2[i].on&&!memcmp(store.nic2[i].mac,m,6))))return true;return false;}
static bool parse(const char*b){                     // Liste der VMs
  u64 khz=val(b,"khz",0);bool fit=sus_same(val(b,"sid",0))&&khz<=tsc_khz+tsc_khz/50&&khz>=tsc_khz-tsc_khz/50;
  const char*p=get(b,"vms");if(!p||*p!='[')return false;struct pv t[MAXVM];memset(t,0,sizeof t);int n=0;p=ws(p+1);
  while(*p=='{'&&n<MAXVM){struct pv*v=&t[n];v->i=val(p,"i",99);v->state=val(p,"state",9);v->sus=val(p,"sus",0);v->prio=val(p,"prio",0);v->cap=val(p,"cap",100);v->reserve=val(p,"reserve",0);v->limit=val(p,"limit",0);v->netcap=val(p,"netcap",0);v->macfree=val(p,"macfree",0);v->promisc=val(p,"promisc",0);v->order=val(p,"order",0);v->sdelay=val(p,"sdelay",0);str(p,"note",v->note,96);v->autost=val(p,"auto",0);v->mem=val(p,"mem",0);v->runs=val(p,"runs",0);v->disk=val(p,"disk",0)+val(p,"disk2",0);str(p,"name",v->name,20);
    macof(p,"mac",v->mac);v->two=macof(p,"mac2",v->mac2);v->vcpu=val(p,"vcpu",1);v->live=fit&&v->runs&&((v->state==1&&!v->sus)||v->sus==SUS_HELD)&&v->vcpu<=ncpu&&!here(v->mac)&&!(v->two&&here(v->mac2));const char*s=get(p,"snaps");if(s&&*s=='[')for(s=ws(s+1);*s=='{'&&v->snaps<9;v->snaps++){if(!(s=skip(s)))break;s=ws(s);if(*s==',')s=ws(s+1);}
    for(char*q=v->name;*q;q++)if(!((*q>='a'&&*q<='z')||(*q>='A'&&*q<='Z')||(*q>='0'&&*q<='9')||*q=='-'||*q=='_'))*q='_';
    if(v->i<MAXVM&&v->name[0])n++;if(!(p=skip(p)))return false;p=ws(p);if(*p==',')p=ws(p+1);}
  memcpy(M.v,t,sizeof t);M.cnt=n;return true;}
static struct pv*pick(void){for(int k=0;k<M.cnt;k++)if(M.v[k].i==M.cur&&!strcmp(M.v[k].name,M.name))return &M.v[k];return 0;}
// ---- Ablauf
static void done(const char*m){M.job=false;say(m,false);list(MV_LIST);}
static void del(u32 runs){char p[40];snprintf(p,sizeof p,"vm?op=delete&i=%d&runs=%u",M.cur,runs);ask(MV_DEL,true,p,"");}
static void copied(void){                            // hier ist alles gespeichert
  if(M.live){del(M.end);return;}                     // der andere Host löscht nur, wenn die VM dort seitdem nicht weitergelaufen ist
  if(M.del){list(MV_CHECK);return;}if(M.was){char p[40];snprintf(p,sizeof p,"vm?op=start&i=%d",M.cur);ask(MV_START,true,p,"");return;}done("Die Kopie ist fertig. Das Original bleibt auf dem anderen Host.");}
static void reply(void){char*b=(char*)M.b+M.hl;M.b[M.n]=0;static char t[180];bool ok=M.st==200;struct pv*v;
  if(!ok){str(b,"text",t,sizeof t);if(!t[0])snprintf(t,sizeof t,"Der andere Host antwortet mit Fehler %d.",M.st);}
  if(M.st==401&&M.step!=MV_IN){M.cook[0]=0;fail("Die Anmeldung am anderen Host ist abgelaufen. Bitte melde dich dort neu an.");return;}
  switch(M.step){
  case MV_IN:{const char*k=strstr((char*)M.b,"kvsitzung=");if(!ok||!k||k>b){wipe(M.pw,sizeof M.pw);M.cook[0]=0;fail(ok?"Dort läuft kein passender KernVisor.":t);return;}
    for(int i=0;i<32;i++){char c=k[10+i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f'))){M.cook[0]=0;fail("Dort läuft kein passender KernVisor.");return;}M.cook[i]=c;}M.cook[32]=0;wipe(M.pw,sizeof M.pw);wipe(M.rq,sizeof M.rq);list(MV_LIST);return;}
  case MV_LIST:case MV_OFF:case MV_CHECK:
    if(ok&&!parse(b)){ok=false;strlcpy(t,"Der andere Host antwortet unverständlich.",sizeof t);}if(!ok){if(M.step==MV_CHECK){M.job=false;say(t,true);M.step=MV_READY;}else fail(t);return;}
    if(M.step==MV_LIST){M.step=MV_READY;return;}v=pick();
    if(M.step==MV_CHECK){static u32 runs;runs=v?v->runs:0;if(!v||v->state||v->sus||runs!=M.end){done("Das Original wurde inzwischen verwendet und bleibt deshalb auf dem anderen Host. Hier liegt eine Kopie.");return;}
      del(runs);return;}
    if(M.live&&v){if(!v->live){fail("Im laufenden Betrieb geht der Umzug dieser VM gerade nicht. Bitte versuche es noch einmal.");return;}
      const char*e=bk_import(M.name,true);if(e){fail(e);return;}M.end=v->runs;M.run=v->state==1;char p[40];snprintf(p,sizeof p,"export?i=%d&live=1",M.cur);ask(MV_COPY,false,p,"");return;}
    if(!v||v->sus){fail("Diese VM lässt sich gerade nicht übernehmen.");return;}
    if(v->state==1){if(!M.was){fail("Die VM wurde dort inzwischen eingeschaltet. Bitte versuche es noch einmal.");return;}      // die Liste im Browser war älter
      if(now_us()>M.end){fail("Die VM fährt nicht herunter. Schalte sie dort aus und versuche es noch einmal.");return;}M.nx=now_us()+2000000;M.step=MV_WAITOFF;return;}
    {const char*e=bk_import(M.name,false);if(e){fail(e);return;}M.end=v->runs;char p[40];snprintf(p,sizeof p,"export?i=%d",M.cur);ask(MV_COPY,false,p,"");return;}
  case MV_DOWN:if(!ok){fail(t);return;}M.end=now_us()+180000000;M.nx=now_us()+1000000;M.step=MV_WAITOFF;return;
  case MV_COPY:fail(ok?"Die Übertragung ist unvollständig.":t);return;
  case MV_START:M.job=false;if(!ok){char m[200];snprintf(m,sizeof m,"%.120s Das Original ist ausgeschaltet.",M.msg);say(m,true);}else if(!M.bad)say("Die Kopie ist fertig. Das Original läuft auf dem anderen Host weiter.",false);list(MV_LIST);return;
  case MV_DEL:{if(!ok&&M.live){M.step=MV_CHECK;unlive();M.job=false;char m[200];snprintf(m,sizeof m,"%.120s Sie bleibt auf dem anderen Host.",t);say(m,true);M.step=MV_READY;return;}if(!ok){M.job=false;say(t,true);M.step=MV_READY;return;}v=pick();struct vmcfg*c=&store.vm[M.vm];if(v&&c->used){               // die VM behält im Netzwerk ihre Adressen
      bool used=false;for(int i=0;i<MAXVM;i++)if(i!=M.vm&&store.vm[i].used&&(!memcmp(store.vm[i].mac,v->mac,6)||(v->two&&!memcmp(store.vm[i].mac,v->mac2,6))))used=true;
      static const u8 z[6];if(!used&&memcmp(v->mac,z,6))memcpy(c->mac,v->mac,6);if(!used&&v->two&&store.nic2[M.vm].on)memcpy(store.nic2[M.vm].mac,v->mac2,6);
      if(v->prio<3)store.res[M.vm].prio=v->prio;if(v->cap>=5&&v->cap<100)store.res[M.vm].cap=v->cap;
      storex.memr[M.vm].reserve=v->reserve<=c->mem_mb?v->reserve:c->mem_mb;storex.memr[M.vm].limit=v->limit<=c->mem_mb?v->limit:0;storex.netlim[M.vm]=v->netcap<=10000?v->netcap:0;storex.secpol[M.vm]=(v->macfree?1:0)|(v->promisc?2:0);storex.bootorder[M.vm]=v->order<=MAXVM?v->order:0;storex.bootdelay[M.vm]=v->sdelay<=600?v->sdelay:0;strlcpy(storex.note[M.vm],v->note,96);c->autostart=v->autost!=0;store_save();storex_save();}
    if(M.live){bool st=bk_state()==2;const char*e=0;if(M.run&&st){mv_go(M.vm);}done(e?"Die VM ist umgezogen und noch angehalten. Bitte setze sie hier von Hand fort.":!st?"Die VM ist umgezogen. Sie wurde dabei ausgeschaltet.":M.run?"Die VM ist umgezogen und läuft hier weiter.":"Die VM ist umgezogen und bleibt angehalten.");return;}
    const char*e=M.was?vm_start(M.vm):0;done(e?"Die VM ist umgezogen. Bitte starte sie hier von Hand.":M.was?"Die VM ist umgezogen und läuft jetzt hier.":"Die VM ist umgezogen.");return;}}}
static void finish(void){struct conn*c=M.c;M.c=0;if(c)c->close=true;if(M.step==MV_COPY&&M.st==200){M.vm=bk_vm();const char*e=bk_import_end();if(e){fail(e);return;}M.here=true;M.step=MV_FILL;return;}reply();}
static bool body(const u8*d,u32 n){                 // Inhalt der Antwort, false: abgebrochen
  if(M.step==MV_COPY&&M.st==200){const char*e=bk_import_data(d,n);if(e){fail(e);return false;}return true;}
  if(M.n+n>CAP){fail("Der andere Host antwortet unverständlich.");return false;}memcpy(M.b+M.n,d,n);M.n+=n;return true;}
void mv_data(struct conn*c,const u8*d,u32 n){
  while(n&&c==M.c){M.used=now_us();
    if(!M.hl){if(M.n>=4096){fail("Dort läuft kein passender KernVisor.");return;}M.b[M.n++]=*d++;n--;M.b[M.n]=0;if(M.n<4||memcmp(M.b+M.n-4,"\r\n\r\n",4))continue;
      const char*h=(char*)M.b,*p;if(memcmp(h,"HTTP/1.1 ",9)){fail("Dort läuft kein passender KernVisor.");return;}M.hl=M.n;M.st=(h[9]-'0')*100+(h[10]-'0')*10+h[11]-'0';
      if(strstr(h,"\r\nTransfer-Encoding: chunked\r\n")){M.cs=1;M.left=0;continue;}
      p=strstr(h,"\r\nContent-Length: ");if(!p){fail("Dort läuft kein passender KernVisor.");return;}for(p+=18;*p>='0'&&*p<='9'&&M.left<CAP;p++)M.left=M.left*10+*p-'0';if(!M.left){finish();return;}continue;}
    if(M.cs==1){u8 k=*d++;n--;int x=k>='0'&&k<='9'?k-'0':k>='a'&&k<='f'?k-'a'+10:-1;if(x>=0&&M.left<1u<<24){M.left=M.left*16+x;continue;}if(k=='\r')continue;if(k!='\n'){fail("Die Übertragung ist beschädigt.");return;}if(!M.left){finish();return;}M.cs=2;continue;}      // Größe des nächsten Stücks
    if(M.cs==3){u8 k=*d++;n--;if(k=='\n'){M.cs=1;M.left=0;}continue;}
    u32 k=MIN((u64)n,M.left);if(!body(d,k))return;d+=k;n-=k;M.left-=k;if(!M.left){if(M.cs)M.cs=3;else{finish();return;}}}}
void mv_closed(struct conn*c){if(c!=M.c)return;M.c=0;u8 f[32];bool k=tls_peer(c->tls,f);
  if(M.step==MV_PROBE){if(!k){say("Unter dieser Adresse antwortet kein KernVisor.",true);M.step=MV_NONE;return;}memcpy(M.fp,f,32);M.step=MV_LOGIN;return;}
  if(k&&memcmp(f,M.fp,32)){M.cook[0]=0;M.was=false;fail("Der andere Host zeigt ein anderes Zertifikat als vorher. Die Verbindung ist beendet.");return;}
  fail("Die Verbindung zum anderen Host ist abgebrochen.");}
void mv_tick(u64 t){
  if(!M.step)return;
  if(M.c&&(tls_state(M.c->tls)&TL_CLOSED)){struct conn*c=M.c;mv_closed(c);tcp_abort(c);return;}
  if(M.want&&!M.c&&t>=M.nx){u8 mac[6];int r=net_route(M.ip,mac);if(!r){M.nx=t+50000;return;}if(r<0||++M.tries>6){M.want=false;if(M.step==MV_PROBE){say("Unter dieser Adresse antwortet niemand.",true);M.step=MV_NONE;}else fail("Der andere Host ist nicht erreichbar.");return;}
    M.nx=t+1000000;
    M.c=tcp_open(M.ip,mac,443,M.step==MV_PROBE?0:M.fp);if(!M.c)return;M.want=false;M.used=t;M.c->hl=snprintf(M.c->hdr,sizeof M.c->hdr,"%s",M.rq);M.c->bl=0;tcp_reply(M.c);return;}
  if(M.step==MV_WAITOFF&&t>=M.nx)list(MV_OFF);
  if(M.step==MV_COPY&&M.live&&M.run&&!M.went&&M.c&&M.st==200&&!M.c->act&&bk_ready()){M.went=true;M.c->hdr[0]='G';M.c->hl=1;M.c->bl=0;tcp_reply(M.c);}      // die Festplatte ist bereit, jetzt darf die Pause kommen
  if(M.step==MV_FILL){if(!store.vm[M.vm].used){M.here=false;fail("Der Datenspeicher meldet einen Schreibfehler.");}else if(vm_prep(M.vm)<0&&!store.vm[M.vm].prep)copied();}
  if((M.step==MV_READY||M.step==MV_LOGIN)&&t-M.used>1800000000ul)mv_end();}
// ---- Bedienung
const char*mv_open(const char*ip){u8 a[16],m[6];if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher für VMs.";if(M.job)return "Es wird gerade schon eine VM übernommen.";if(!net_num(ip,a))return "Bitte die Adresse des anderen Hosts eingeben, zum Beispiel 192.168.1.60 oder fd00::60.";
  if(!net_from(a))return strstr(ip,":")?"Dieser Host hat noch keine passende IPv6-Adresse.":"Dieser Host hat noch keine IPv4-Adresse.";if(net_is_me(a))return "Das ist die Adresse dieses Hosts.";if(net_route(a,m)==-1)return "Diese Adresse liegt in einem anderen Netzwerk, und es ist kein Router eingetragen.";
  mv_end();M.b=(u8*)frame_alloc();if(!M.b)return "Es ist nicht genug Arbeitsspeicher frei.";memcpy(M.ip,a,16);M.used=now_us();ask(MV_PROBE,false,"","");return 0;}
const char*mv_login(const char*user,const char*pw){if(M.step!=MV_LOGIN&&M.step!=MV_READY)return "Bitte zuerst die Adresse des anderen Hosts eingeben.";if(M.job)return "Es wird gerade schon eine VM übernommen.";if(strlen(user)>19||strlen(pw)>128)return "Mit diesen Angaben hat die Anmeldung nicht geklappt.";
  M.msg[0]=0;M.bad=false;M.cook[0]=0;M.used=now_us();strlcpy(M.user,user,20);char b[160];snprintf(b,sizeof b,"%s\n%s",user,pw);ask(MV_IN,true,"login",b);wipe(b,sizeof b);return 0;}
const char*mv_get(u32 i,const char*name,bool del,bool live){
  if(M.job)return "Es wird gerade schon eine VM übernommen.";if(M.step!=MV_READY)return "Bitte zuerst am anderen Host anmelden.";M.cur=i;strlcpy(M.name,name,20);struct pv*v=pick();if(!v)return "Diese VM gibt es auf dem anderen Host nicht mehr.";
  if(del&&!v->runs)return "Zum Umziehen braucht der andere Host mindestens KernVisor 0.19. Kopieren geht auch so.";
  if(live&&(!del||!v->live))return "Diese VM lässt sich nicht im laufenden Betrieb übernehmen.";
  if(v->sus&&!live)return "Diese VM ist angehalten. Setze sie dort zuerst fort oder verwirf ihren Zustand.";for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&!strcmp(store.vm[k].name,name))return "Eine VM mit diesem Namen gibt es hier schon. Benenne eine der beiden um.";
  M.job=true;M.del=del;M.live=live;M.was=v->state==1&&!live;M.here=M.run=M.went=false;M.vm=-1;M.msg[0]=0;M.bad=false;M.end=now_us()+180000000;kprintf("Übernahme: %s vom anderen Host\n",name);
  if(M.was){char p[40];snprintf(p,sizeof p,"vm?op=down&i=%d",i);ask(MV_DOWN,true,p,"");}else list(MV_OFF);return 0;}
u32 mv_json(char*o,u32 cap){char ip[46],f[65];net_str(M.ip,ip);for(int i=0;i<32;i++)snprintf(f+i*2,3,"%02X",M.fp[i]);int pc=M.step==MV_COPY||M.step==MV_FILL?bk_got():-1;
  u32 n=snprintf(o,cap,"{\"step\":%d,\"ip\":\"%s\",\"fp\":\"%s\",\"job\":%d,\"del\":%d,\"live\":%d,\"st\":%d,\"pct\":%d,\"bad\":%d,\"name\":\"%s\",\"user\":\"",M.step,M.step?ip:"",M.step>MV_PROBE?f:"",M.job,M.del,M.live,M.step==MV_COPY?bk_state():0,pc,M.bad,M.job?M.name:"");
  for(const char*p=M.user;*p&&n+8<cap;p++)if(*p>=32&&*p!='"'&&*p!='\\')o[n++]=*p;
  n+=snprintf(o+n,cap-n,"\",\"msg\":\"");for(const char*p=M.msg;*p&&n+8<cap;p++)if((u8)*p>=32&&*p!='"'&&*p!='\\')o[n++]=*p;
  n+=snprintf(o+n,cap-n,"\",\"vms\":[");if(M.cook[0])for(int k=0;k<M.cnt&&n+220<cap;k++){struct pv*v=&M.v[k];n+=snprintf(o+n,cap-n,"%s{\"i\":%d,\"name\":\"%s\",\"state\":%d,\"sus\":%d,\"mem\":%u,\"disk\":%lu,\"live\":%d,\"snaps\":%d}",k?",":"",v->i,v->name,v->state,v->sus,v->mem,v->disk,v->live,v->snaps);}
  return n+snprintf(o+n,cap-n,"]}");}
