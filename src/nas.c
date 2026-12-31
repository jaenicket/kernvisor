// Sicherungen auf ein Netzlaufwerk (NAS) über NFS Version 3: von Hand oder nach Zeitplan, mit Aufbewahrung, und von dort wieder zurück.
// Eine Sicherung entsteht unter einem vorläufigen Namen. Erst wenn der Server bestätigt hat, dass alles auf seinen Datenträgern liegt, bekommt sie ihren richtigen.
// Danach wird die Größe geprüft, und erst dann verschwinden überzählige ältere. Reißt die Verbindung kurz ab, geht es an derselben Stelle weiter.
#include "net.h"
#define CH 131072u
#define RB 0x80000u                                // Antworten in der ersten Hälfte eines MiB, dahinter Daten
#define SBCAP (FRAME-RB-64)
#define NQ 4
#define MAXF 512
#define EXT ".kvsicherung"
enum{J_NONE,J_TEST,J_LIST,J_SAVE,J_REST,J_DEL};
enum{S_PM1,S_PM2,S_MNT,S_INFO,S_STAT,S_TOUCH,S_UNTOUCH,S_LIST,S_CREATE,S_DATA,S_COMMIT,S_REN,S_CHECK,S_PRUNE,S_FIND,S_READ,S_KILL,S_CLEAN};
static struct{u8 job,st,fl[2];bool bad,plain,again,want,uns,eof,plan,made;int vm,tries;struct conn*c;u8*b;u16 mport,nport,cport;
  u8 mh[4];u32 mn,left,xid,rn,wmax,rmax,ndel;u64 ok,nx,hold,sent;u8 fh[2][64],wv[8],cv[8];u64 cookie;                      // fh[0]: Ordner, fh[1]: Datei
  u32 pages;u64 base,next,size,total,free,fill;u32 sn;struct{u8 s;u64 off,t;u32 len,got,xid;}q[NQ];u32 cxid;u8 cs;   // q.s: 1 unterwegs, 2 zu senden, 3 fertig
  char name[108],to[24],msg[220],why[220];}N;
static struct file{char n[96];u64 z;}F[MAXF];static int nf;static bool more,listed;
static char berr[MAXVM][200];static u8 tries[MAXVM];static u64 again[MAXVM];
static const char*nohost="Das Netzlaufwerk antwortet nicht. Prüfe die Adresse, und ob der NFS-Dienst dort eingeschaltet ist.";
// ---- Anfragen (ONC RPC, XDR)
static u8*w32(u8*p,u32 v){p32(p,v);return p+4;}static u8*w64(u8*p,u64 v){return w32(w32(p,v>>32),v);}
static u8*wop(u8*p,const void*d,u32 n){p=w32(p,n);memcpy(p,d,n);memset(p+n,0,(4-n%4)%4);return p+(n+3)/4*4;}
static u8*wstr(u8*p,const char*s){return wop(p,s,strlen(s));}static u8*wfh(u8*p,int k){return wop(p,N.fh[k],N.fl[k]);}
static u8*head(u32 prog,u32 proc){u8*p=(u8*)N.c->hdr+4;if(!N.xid)rnd_bytes(&N.xid,4);p=w32(p,++N.xid);p=w32(p,0);p=w32(p,2);p=w32(p,prog);p=w32(p,prog==100000?2:3);p=w32(p,proc);
  u8*l=w32(p,1);p=w32(l,0);p=w32(p,N.xid);p=wstr(p,"kernvisor");p=w32(p,storex.nasuid);p=w32(p,storex.nasgid);p=w32(p,0);p32(l,p-l-4);p=w32(p,0);return w32(p,0);}
static void out_(u8*p,const u8*d,u32 n){struct conn*c=N.c;u32 pad=(4-n%4)%4;c->hl=p-(u8*)c->hdr;c->body=d;c->bl=n+pad;p32(c->hdr,0x80000000u|(c->hl-4+c->bl));tcp_reply(c);}
static void hang(void){if(N.c){struct conn*c=N.c;N.c=0;tcp_abort(c);}N.rn=N.mn=0;for(int i=0;i<NQ;i++)if(N.q[i].s==1)N.q[i].s=2;if(N.cs==1)N.cs=0;}
static void dial(u16 port){hang();N.cport=port;N.want=true;N.nx=0;}
static void step(int st){N.st=st;N.cs=0;N.again=false;N.ok=now_us();}
// ---- Ende eines Auftrags
static void stop(void){hang();N.want=false;if(N.b)frame_free((u64)N.b);N.b=0;N.job=J_NONE;}
static void fin(bool good,const char*m){int j=N.job,i=N.vm;if(j==J_NONE)return;
  if(j==J_SAVE){if(good)bk_export_end(true);else bk_export_end(false);}else if(j==J_REST&&!good)bk_import_abort("Das Netzlaufwerk liefert keine Daten mehr");
  stop();N.bad=!good;strlcpy(N.msg,m,sizeof N.msg);
  if(j==J_SAVE){if(good){berr[i][0]=0;tries[i]=0;again[i]=0;storex.bok[i]=clock_sec();if(N.plan)storex.bplan[i].last=storex.bok[i];storex_save();kprintf("VM %d: Sicherung liegt auf dem Netzlaufwerk (%lu MB)\n",i+1,N.size>>20);}
    else{strlcpy(berr[i],m,sizeof berr[i]);kprintf("VM %d: Sicherung auf das Netzlaufwerk: %s\n",i+1,m);
      if(N.plan){if(++tries[i]>=3){tries[i]=0;storex.bplan[i].last=clock_sec();storex_save();}else again[i]=now_us()+600000000ul;}}}      // nach dem dritten Versuch erst wieder zum nächsten Termin
  else if(j!=J_LIST||!good)kprintf("Netzlaufwerk: %s\n",m);}
static void fail(const char*m){                     // Unfertiges möglichst noch entfernen
  if(N.job==J_SAVE&&N.made&&N.c&&N.st!=S_CLEAN){strlcpy(N.why,m,sizeof N.why);for(int i=0;i<NQ;i++)N.q[i].s=0;step(S_CLEAN);if(N.c->act)dial(N.nport);return;}
  fin(false,N.st==S_CLEAN?N.why:m);}
static const char*err(u32 e){static char t[90];switch(e){
  case 1:case 13:return N.st==S_MNT?"Das Netzlaufwerk lässt diesen Host nicht auf den Ordner zugreifen. Prüfe den vollständigen Pfad, und gib dort die Adresse dieses Hosts für NFS frei.":"In diesem Ordner darf der Host nicht schreiben. Erlaube es auf dem Netzlaufwerk, oder trage die Nummern eines Benutzers und seiner Gruppe ein, die es dürfen.";
  case 2:case 20:return N.st==S_MNT?"Diesen Ordner gibt es auf dem Netzlaufwerk nicht. Gemeint ist der vollständige Pfad, zum Beispiel /volume1/sicherungen.":"Diese Datei gibt es auf dem Netzlaufwerk nicht mehr.";
  case 28:case 69:return "Auf dem Netzlaufwerk ist kein Platz mehr.";case 30:return "Der Ordner auf dem Netzlaufwerk ist nur zum Lesen freigegeben.";case 27:return "Das Netzlaufwerk erlaubt keine so großen Dateien.";
  case 5:return "Das Netzlaufwerk meldet einen Fehler seiner Datenträger.";}snprintf(t,sizeof t,"Das Netzlaufwerk meldet den Fehler %u.",e);return t;}
// ---- Antworten lesen
struct rd{const u8*p,*e;bool bad;};
static u32 r32(struct rd*r){if(r->e-r->p<4){r->bad=true;return 0;}u32 v=g32(r->p);r->p+=4;return v;}static u64 r64(struct rd*r){u64 h=r32(r);return h<<32|r32(r);}
static const u8*rn(struct rd*r,u32 n){u64 k=((u64)n+3)&~3ul;if((u64)(r->e-r->p)<k){r->bad=true;return 0;}const u8*p=r->p;r->p+=k;return p;}
static u64 attr(struct rd*r){if(!r32(r))return ~0ul;const u8*a=rn(r,84);return a?(u64)g32(a+20)<<32|g32(a+24):~0ul;}      // Größe aus den Eigenschaften einer Datei
static void wcc(struct rd*r){if(r32(r))rn(r,24);attr(r);}
static bool getfh(struct rd*r,int k){u32 n=r32(r);const u8*p=n<=64?rn(r,n):0;if(!p||!n)return false;memcpy(N.fh[k],p,n);N.fl[k]=n;return true;}
static bool okn(const char*s){for(;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='-'||*s=='_'||*s=='.'||*s=='@'))return false;return true;}
static bool ends(const char*s,const char*e){u32 a=strlen(s),b=strlen(e);return a>=b&&!strcmp(s+a-b,e);}
static void prefix(int vm,char*o,u32 cap){char h[32];u32 j=0;for(const char*p=storex.hostname;*p&&j<31;p++)h[j++]=(*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'?*p:'-';h[j]=0;
  if(!j)snprintf(h,sizeof h,"host-%02x%02x%02x",host_mac[3],host_mac[4],host_mac[5]);snprintf(o,cap,"%s@%s_",store.vm[vm].name,h);}
static int prune(void){                             // nächste überzählige Datei dieser VM: vorläufige Reste zuerst, dann die ältesten nach Zeitplan. Von Hand angelegte bleiben
  char p[64];prefix(N.vm,p,sizeof p);u32 l=strlen(p);int c=0,o=-1;
  for(int i=0;i<nf;i++){if(memcmp(F[i].n,p,l)||strlen(F[i].n)<l+17)continue;if(ends(F[i].n,".teil")){if(strlen(F[i].n)<=l+17+5+12+5)return i;continue;}
    if(!ends(F[i].n+l,"-auto" EXT)||strlen(F[i].n)!=l+17+5+strlen(EXT))continue;c++;int d=1;if(o>=0)d=memcmp(F[i].n+l,F[o].n+l,17);if(o<0||d<0)o=i;}
  u32 k=storex.bplan[N.vm].keep;return storex.bplan[N.vm].days&&k&&c>(int)k?o:-1;}
static void done_save(void){char m[200];snprintf(m,sizeof m,"Die Sicherung von %s ist fertig: %lu MB.%s",store.vm[N.vm].name,N.size>>20,N.ndel?" Die älteste ist dafür entfernt.":"");fin(true,m);}
static void checked(void){                          // die Liste ist da: Ist unsere Datei vollständig?
  for(int i=0;i<nf;i++)if(!strcmp(F[i].n,N.name)){if(!N.plain&&F[i].z!=~0ul&&F[i].z!=N.size){fail("Die Datei auf dem Netzlaufwerk ist kürzer als die Sicherung.");return;}step(S_PRUNE);return;}
  if(more){step(S_PRUNE);return;}fail("Die fertige Sicherung ist auf dem Netzlaufwerk nicht zu finden.");}
static void lists(int st){step(st);N.cookie=N.pages=0;memset(N.cv,0,8);nf=0;more=false;}
static void ready(void){                            // verbunden, der Ordner ist erreichbar
  switch(N.job){case J_TEST:step(S_TOUCH);break;case J_LIST:lists(S_LIST);break;case J_DEL:step(S_KILL);break;case J_REST:step(S_FIND);break;
  case J_SAVE:step(S_CREATE);}}
static void part(struct rd*r,int k){                // Antwort auf ein Stück der Datei
  u32 e=r32(r);
  if(e==10008){N.q[k].s=2;N.hold=now_us()+2000000;N.ok=now_us();return;}if(e){fail(err(e));return;}
  if(N.st==S_DATA){wcc(r);u32 n=r32(r),how=r32(r);const u8*v=rn(r,8);if(r->bad||!n||n>N.q[k].len){fail("Das Netzlaufwerk antwortet unverständlich.");return;}
    if(how<2){if(N.uns&&memcmp(N.wv,v,8)){fail("Das Netzlaufwerk ist während der Sicherung neu gestartet.");return;}N.uns=true;memcpy(N.wv,v,8);}
    N.ok=now_us();N.q[k].off+=n;N.q[k].len-=n;N.q[k].s=N.q[k].len?2:0;return;}
  attr(r);u32 n=r32(r);r32(r);u32 l=r32(r);const u8*d=rn(r,l);if(r->bad||l!=n||!n||n>N.q[k].len-N.q[k].got){fail("Das Netzlaufwerk liefert keine vollständige Datei.");return;}
  N.ok=now_us();memcpy(N.b+RB+(N.q[k].off/CH%8)*CH+N.q[k].off%CH+N.q[k].got,d,n);N.q[k].got+=n;N.q[k].s=N.q[k].got<N.q[k].len?2:3;}
static void reply(const u8*b,u32 n){struct rd r={b,b+n,false};u32 x=r32(&r);if(r32(&r)!=1)return;int k=-1;
  for(int i=0;i<NQ;i++)if(N.q[i].s==1&&N.q[i].xid==x)k=i;if(k<0&&(N.cs!=1||x!=N.cxid))return;      // Antwort auf etwas Älteres
  if(r32(&r)){fail("Das Netzlaufwerk weist diesen Host ab. Gib dort die Adresse dieses Hosts für NFS frei.");return;}r32(&r);rn(&r,r32(&r));u32 as=r32(&r);
  if(as){fail(as==1||as==2?"Das Netzlaufwerk bietet NFS Version 3 nicht an. Schalte es dort ein.":"Das Netzlaufwerk antwortet unverständlich.");return;}
  if(k>=0){part(&r,k);return;}
  N.cs=0;N.ok=now_us();u32 e;
  if(N.st==S_PM1||N.st==S_PM2){e=r32(&r);if(!e||e>65535){if(N.st==S_PM2)e=2049;else{fail("Das Netzlaufwerk bietet NFS Version 3 nicht an. Schalte es dort ein.");return;}}if(N.st==S_PM1){N.mport=e;step(S_PM2);}else{N.nport=e;step(S_MNT);dial(N.mport);}return;}
  e=r32(&r);if(r.bad)goto odd;
  if(e==10008){N.hold=now_us()+2000000;return;}
  bool gone=e==2&&N.again;                           // die Anfrage kam schon beim ersten Mal an, nur die Antwort ging verloren
  switch(N.st){
  case S_MNT:if(e)break;if(!getfh(&r,0))goto odd;step(S_INFO);dial(N.nport);return;
  case S_INFO:if(e)break;attr(&r);N.rmax=r32(&r);r32(&r);r32(&r);N.wmax=r32(&r);if(r.bad)goto odd;N.rmax=N.rmax<4096?4096:MIN(N.rmax&~4095u,CH);N.wmax=N.wmax<4096?4096:MIN(N.wmax&~4095u,CH);step(S_STAT);return;
  case S_STAT:if(e)break;attr(&r);N.total=r64(&r);r64(&r);N.free=r64(&r);if(r.bad)goto odd;ready();return;
  case S_TOUCH:if(e)break;step(S_UNTOUCH);return;
  case S_UNTOUCH:if(e&&!gone)break;{char m[160];snprintf(m,sizeof m,"Das Netzlaufwerk ist bereit. Dort sind noch %lu GB frei.",N.free>>30);fin(true,m);}return;
  case S_CREATE:if(e)break;if(!r32(&r)||!getfh(&r,1)){step(S_FIND);return;}N.made=true;step(S_DATA);return;      // manche Server nennen die neue Datei nicht gleich
  case S_FIND:if(e)break;if(!getfh(&r,1))goto odd;if(N.job==J_SAVE){N.made=true;step(S_DATA);return;}
    N.size=attr(&r);if(N.size==~0ul)goto odd;{const char*m=bk_import(N.to,false);if(m){fin(false,m);return;}}step(S_READ);return;
  case S_COMMIT:if(e)break;wcc(&r);{const u8*v=rn(&r,8);if(!v)goto odd;if(N.uns&&memcmp(v,N.wv,8)){fail("Das Netzlaufwerk ist während der Sicherung neu gestartet.");return;}}step(S_REN);return;
  case S_REN:if(e&&!gone)break;N.made=false;lists(S_CHECK);return;
  case S_KILL:if(e&&!gone)break;for(int i=0;i<nf;i++)if(!strcmp(F[i].n,N.name)){F[i]=F[--nf];break;}fin(true,"Die Sicherung ist vom Netzlaufwerk entfernt.");return;
  case S_PRUNE:{int i=prune();if(i>=0)F[i]=F[--nf];else goto odd;if(e&&e!=2)kprintf("Netzlaufwerk: Eine ältere Sicherung ließ sich nicht entfernen: %s\n",err(e));else N.ndel++;step(S_PRUNE);return;}
  case S_CLEAN:fin(false,N.why);return;
  case S_LIST:case S_CHECK:if(e==10004&&!N.plain){N.plain=true;lists(N.st);return;}if(e)break;attr(&r);{const u8*v=rn(&r,8);if(!v)goto odd;memcpy(N.cv,v,8);}
    while(r32(&r)){char t[96];r64(&r);u32 l=r32(&r);const u8*s=rn(&r,l);u64 c=r64(&r),z=~0ul;if(!N.plain){z=attr(&r);if(r32(&r))rn(&r,r32(&r));}if(r.bad)goto odd;N.cookie=c;
      if(l<95&&l){memcpy(t,s,l);t[l]=0;if(okn(t)&&(ends(t,EXT)||(N.st==S_CHECK&&ends(t,EXT ".teil")))){if(nf<MAXF){strlcpy(F[nf].n,t,96);F[nf++].z=z;}else more=true;}}}
    if(!r32(&r)){N.again=false;if(!N.cookie||++N.pages>20000)goto odd;return;}if(N.st==S_CHECK){checked();return;}listed=true;fin(true,"");return;}
  fail(e?err(e):"Das Netzlaufwerk antwortet unverständlich.");return;
odd:fail("Das Netzlaufwerk antwortet unverständlich.");}
// ---- Senden
static void single(void){                           // die eine Anfrage, die zum jetzigen Schritt gehört
  u8*p;const u32 F3=100003;
  switch(N.st){
  case S_PM1:case S_PM2:p=head(100000,3);p=w32(p,N.st==S_PM1?100005:F3);p=w32(p,3);p=w32(p,6);p=w32(p,0);break;
  case S_MNT:p=wstr(head(100005,1),storex.naspath);break;
  case S_INFO:p=wfh(head(F3,19),0);break;case S_STAT:p=wfh(head(F3,18),0);break;
  case S_TOUCH:case S_CREATE:{char t[112];snprintf(t,sizeof t,"%s%s",N.name,N.st==S_CREATE?".teil":"");p=wstr(wfh(head(F3,8),0),t);}p=w32(p,0);p=w32(p,1);p=w32(p,0600);p=w32(p,0);p=w32(p,0);p=w32(p,1);p=w64(p,0);p=w32(p,0);p=w32(p,0);break;      // vorhandene Reste werden geleert
  case S_FIND:{char t[112];snprintf(t,sizeof t,"%s%s",N.name,N.job==J_SAVE?".teil":"");p=wstr(wfh(head(F3,3),0),t);break;}
  case S_COMMIT:p=w32(w64(wfh(head(F3,21),1),0),0);break;
  case S_REN:{char t[112];snprintf(t,sizeof t,"%s.teil",N.name);p=wstr(wfh(wstr(wfh(head(F3,14),0),t),0),N.name);break;}
  case S_PRUNE:{int i=prune();if(i<0){done_save();return;}p=wstr(wfh(head(F3,12),0),F[i].n);break;}
  case S_UNTOUCH:case S_KILL:p=wstr(wfh(head(F3,12),0),N.name);break;
  case S_CLEAN:{char t[112];snprintf(t,sizeof t,"%s.teil",N.name);p=wstr(wfh(head(F3,12),0),t);break;}
  default:p=wfh(head(F3,N.plain?16:17),0);p=w64(p,N.cookie);memcpy(p,N.cv,8);p+=8;if(!N.plain)p=w32(p,8192);p=w32(p,32768);}
  N.cxid=N.xid;N.cs=1;N.sent=now_us();out_(p,0,0);}
static void work(void){                             // senden, was gerade geht
  struct conn*c;u64 t=now_us();while(N.job&&(c=N.c)&&!c->act&&t>=N.hold){
    if(N.st!=S_DATA&&N.st!=S_READ){if(N.cs)return;single();continue;}
    int k=-1,f=-1;for(int i=0;i<NQ;i++){if(N.q[i].s==2&&(k<0||N.q[i].off<N.q[k].off))k=i;if(!N.q[i].s)f=i;}
    if(k<0){if(f<0)return;u32 n=0;
      if(N.st==S_DATA){u64 a=N.base+N.sn-N.next;n=MIN((u64)(N.wmax-N.next%N.wmax),a);if(!a||(!N.eof&&a<N.wmax))return;}
      else{u64 lo=N.fill,w=MIN(N.rmax,CH);if(N.next>=N.size||N.next-lo>=4*CH)return;n=MIN(w-N.next%w,N.size-N.next);}
      k=f;N.q[k].off=N.next;N.q[k].len=n;N.q[k].got=0;N.next+=n;}
    u8*p;if(N.st==S_DATA){p=wfh(head(100003,7),1);p=w64(p,N.q[k].off);p=w32(p,N.q[k].len);p=w32(p,0);p=w32(p,N.q[k].len);}else{p=wfh(head(100003,6),1);p=w64(p,N.q[k].off+N.q[k].got);p=w32(p,N.q[k].len-N.q[k].got);}
    N.q[k].xid=N.xid;N.q[k].s=1;N.q[k].t=t;out_(p,N.st==S_DATA?N.b+RB+(N.q[k].off-N.base):0,N.st==S_DATA?N.q[k].len:0);}}
void nas_data(struct conn*c,const u8*d,u32 n){
  while(n&&c==N.c&&N.b){                            // Stücke einer Antwort zusammensetzen: vier Bytes Länge, oberstes Bit beim letzten Stück
    if(N.mn<4){N.mh[N.mn++]=*d++;n--;if(N.mn<4)continue;N.left=g32(N.mh)&0x7FFFFFFF;if(N.left>RB-N.rn){fail("Das Netzlaufwerk antwortet unverständlich.");return;}}
    u32 k=MIN(n,N.left);memcpy(N.b+N.rn,d,k);N.rn+=k;d+=k;n-=k;N.left-=k;if(N.left)return;
    N.mn=0;if(N.mh[0]>>7){u32 l=N.rn;N.rn=0;reply(N.b,l);}}
  if(c==N.c)work();}
void nas_closed(struct conn*c){if(c!=N.c)return;N.c=0;if(!N.job)return;N.again|=N.cs==1;hang();N.want=true;N.nx=now_us()+1000000;}
// ---- Ablauf
static bool fillup(void){                           // Daten aus der VM nachlegen oder gelesene weitergeben
  if(N.st==S_DATA){u64 low=N.next;for(int i=0;i<NQ;i++)if(N.q[i].s)low=MIN(low,N.q[i].off);
    if(N.eof){if(low==N.base+N.sn){N.size=low;if(!N.c->act)step(S_COMMIT);}return false;}
    if(SBCAP-N.sn<3*(CH+24)){u32 k=low-N.base;if(k<4*CH||N.c->act)return false;memmove(N.b+RB,N.b+RB+k,N.sn-k);N.base+=k;N.sn-=k;}
    i32 n=bk_next(N.b+RB+N.sn,MIN(SBCAP-N.sn,5*(CH+24)));if(n<0){fail(bk_why());return true;}if(!n)N.eof=true;N.sn+=n;if(low==N.next)N.ok=now_us();work();return true;}
  bool any=false;for(int g=0;g<2;g++)for(int i=0;i<NQ;i++)if(N.q[i].s==3&&N.q[i].off==N.fill){const char*e=bk_import_data(N.b+RB+(N.fill/CH%8)*CH+N.fill%CH,N.q[i].len);if(e){fail(e);return true;}N.fill+=N.q[i].len;N.q[i].s=0;any=true;}
  if(N.fill==N.size){const char*e=bk_import_end();if(e)fail(e);else fin(true,"Die VM ist wieder da. Gleich ist auch ihre Festplatte vorbereitet.");return true;}
  if(any)work();return any;}
static const char*begin(int job){
  if(N.job)return N.job==J_SAVE?"Es läuft gerade schon eine Sicherung auf das Netzlaufwerk.":"Das Netzlaufwerk ist gerade noch beschäftigt.";if(!storex.nassrv[0])return "Bitte zuerst das Netzlaufwerk einrichten.";
  u8*b=(u8*)frame_alloc();if(!b)return "Es ist nicht genug Arbeitsspeicher frei.";int keep=N.xid;memset(&N,0,sizeof N);N.xid=keep;N.b=b;N.job=job;N.vm=-1;step(S_PM1);dial(111);return 0;}
static const char*save(int i,bool plan){char p[64];const char*e=bk_can_export(i);if(e)return e;if((e=begin(J_SAVE)))return e;if((e=bk_export(i,false))){stop();return e;}
  N.vm=i;N.plan=plan;prefix(i,p,sizeof p);u32 s=clock_local(clock_sec()),tod=s%86400,z=s/86400+719468,y0=z/146097,q=z%146097,y=(q-q/1460+q/36524-q/146096)/365,d=q-(365*y+y/4-y/100),w=(5*d+2)/153,mo=w<10?w+3:w-9;
  snprintf(N.name,sizeof N.name-6,"%s%04u-%02u-%02u_%02u%02u%02u%s" EXT,p,y0*400+y+(mo<3),mo,d-(153*w+2)/5+1,tod/3600,tod/60%60,tod%60,plan?"-auto":"");return 0;}
static void planned(void){static u64 nx;u64 n=now_us();if(n<nx||N.job||!store_blk||!storex.nassrv[0]||host_ending()||!bk_free())return;nx=n+3000000;u32 t=clock_sec();
  for(int i=0;i<MAXVM;i++){struct plan*p=&storex.bplan[i];if(!store.vm[i].used||!p->days||n<again[i])continue;if(p->last>t){p->last=t;storex_save();}
    if(plan_due(p,t)<=p->last||bk_can_export(i))continue;const char*e=save(i,true);if(!e)return;strlcpy(berr[i],e,sizeof berr[i]);again[i]=n+600000000ul;}}
bool nas_tick(u64 t0){
  planned();if(!N.job)return false;u64 t=now_us();(void)t0;
  if(host_ending()){fail("Der Host wurde währenddessen beendet.");if(N.job)fin(false,"Der Host wurde währenddessen beendet.");return false;}
  u64 lim=N.st==S_DATA||N.st==S_READ||N.st==S_COMMIT?180000000ul:20000000ul;if(t>N.ok&&t-N.ok>lim){if(N.st==S_CLEAN)fin(false,N.why);else{hang();fin(false,N.st<S_CREATE||N.st==S_FIND?nohost:"Die Verbindung zum Netzlaufwerk ist abgebrochen.");}return true;}
  if(N.want&&!N.c&&t>=N.nx){u8 a[16],mac[6];if(!net_num(storex.nassrv,a)){fail(nohost);return true;}N.nx=t+300000;if(!net_from(a))return false;int r=net_route(a,mac);if(!r){N.nx=t+50000;return false;}if(r<0){N.nx=t+1000000;return false;}
    N.nx=t+1000000;N.c=tcp_dial(a,mac,N.cport);if(!N.c)return false;N.want=false;work();return true;}
  if(!N.c)return false;
  u64 old=N.cs==1?N.sent:t;for(int i=0;i<NQ;i++)if(N.q[i].s==1)old=MIN(old,N.q[i].t);if(t-old>(N.st==S_COMMIT?150000000ul:45000000ul)){struct conn*c=N.c;nas_closed(c);tcp_abort(c);return true;}
  bool any=false;if(N.st==S_DATA||N.st==S_READ)any=fillup();if(N.job&&N.c)work();return any||((N.st==S_DATA||N.st==S_READ)&&N.job&&now_us()-N.ok<5000);}      // solange Antworten eintreffen, nicht bis zum nächsten Takt schlafen
// ---- Bedienung
const char*nas_set(const char*srv,const char*path,u32 uid,u32 gid){u8 a[16];if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(N.job)return "Das Netzlaufwerk ist gerade noch beschäftigt.";
  if(srv[0]){if(!net_num(srv,a)||!is4(a))return "Bitte die IPv4-Adresse des Netzlaufwerks eingeben, zum Beispiel 192.168.1.20.";if(net_is_me(a))return "Das ist die Adresse dieses Hosts.";
    if(path[0]!='/'||strlen(path)>89)return "Bitte den Ordner mit vollständigem Pfad eingeben, zum Beispiel /volume1/sicherungen.";for(const char*p=path;*p;p++)if((u8)*p<32)return "Bitte den Ordner mit vollständigem Pfad eingeben, zum Beispiel /volume1/sicherungen.";}
  strlcpy(storex.nassrv,srv,16);strlcpy(storex.naspath,srv[0]?path:"",90);storex.nasuid=srv[0]?uid:0;storex.nasgid=srv[0]?gid:0;nf=0;listed=false;N.msg[0]=0;if(!srv[0])for(int i=0;i<MAXVM;i++){storex.bplan[i].days=0;berr[i][0]=0;}
  if(!storex_save())return "Speichern fehlgeschlagen.";kprintf("Netzlaufwerk: %s\n",srv[0]?"neue Einstellungen":"entfernt");if(!srv[0])return 0;const char*e=begin(J_TEST);if(!e)snprintf(N.name,sizeof N.name,".kernvisor-test");return e;}
const char*nas_now(int vm){return save(vm,false);}
const char*nas_list(void){return begin(J_LIST);}
static struct file*known(const char*f){for(int i=0;i<nf;i++)if(!strcmp(F[i].n,f))return &F[i];return 0;}
const char*nas_restore(const char*f,const char*name){if(!known(f))return "Diese Sicherung steht nicht in der Liste.";for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&!strcmp(store.vm[k].name,name))return "Eine VM mit diesem Namen gibt es schon.";
  char n[96];strlcpy(n,f,96);const char*e=begin(J_REST);if(e)return e;strlcpy(N.name,n,96);strlcpy(N.to,name,20);return 0;}
const char*nas_del(const char*f){if(!known(f))return "Diese Sicherung steht nicht in der Liste.";char n[96];strlcpy(n,f,96);const char*e=begin(J_DEL);if(e)return e;strlcpy(N.name,n,96);return 0;}
const char*nas_plan(int vm,u32 days,u32 hour,u32 min,u32 keep){struct plan o=storex.bplan[vm];if(!store_blk)return "Im Probebetrieb gibt es keinen Datenspeicher.";if(days&&!storex.nassrv[0])return "Bitte zuerst das Netzlaufwerk einrichten.";
  if(days>127||hour>23||min>59)return "Bitte Wochentage und eine Uhrzeit wählen.";if(keep<1||keep>30)return "Behalten lassen sich 1 bis 30 Sicherungen.";
  storex.bplan[vm]=(struct plan){days,hour,min,keep,clock_sec()};tries[vm]=0;again[vm]=0;if(!days)berr[vm][0]=0;if(!storex_save()){storex.bplan[vm]=o;return "Speichern fehlgeschlagen.";}return 0;}
const char*nas_err(int vm){return berr[vm];}void nas_forget(int vm){berr[vm][0]=0;tries[vm]=0;again[vm]=0;}
void nas_stop(void){if(N.job)fail("Von Hand abgebrochen.");}
int nas_state(int*vm,int*pct){*vm=N.job==J_SAVE?N.vm:-1;*pct=N.job==J_SAVE?bk_done():N.job==J_REST&&N.size?(int)(N.fill*100/N.size):0;return N.job;}
u32 nas_json(char*o,u32 cap){int v,p,j=nas_state(&v,&p);u32 n=snprintf(o,cap,"{\"srv\":\"%s\",\"path\":\"",storex.nassrv);
  for(const char*s=storex.naspath;*s;s++){if(*s=='"'||*s=='\\')o[n++]='\\';o[n++]=*s;}
  n+=snprintf(o+n,cap-n,"\",\"uid\":%u,\"gid\":%u,\"job\":%d,\"vm\":%d,\"pct\":%d,\"bad\":%d,\"msg\":\"%s\",\"free\":%lu,\"total\":%lu,\"more\":%d,\"listed\":%d,\"files\":[",storex.nasuid,storex.nasgid,j,v,p,N.bad,j?"":N.msg,N.free>>20,N.total>>20,more,listed);
  if(!(j==J_LIST||(j==J_SAVE&&N.st>=S_CHECK)))for(int i=0,z=0;i<nf&&n+160<cap;i++)if(ends(F[i].n,EXT))n+=snprintf(o+n,cap-n,"%s{\"n\":\"%s\",\"z\":%ld}",z++?",":"",F[i].n,F[i].z==~0ul?-1l:(long)F[i].z);
  return n+snprintf(o+n,cap-n,"]}");}
