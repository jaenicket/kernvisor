// Weboberfläche: HTTP-Anfragen, Anmeldung, Steuerung der VMs, Bildschirm und ISO-Übertragung
#include "net.h"
extern const u8 page[],page_end[];
#define ITER 20000u
#define NS 32
static struct{u8 id[16];u64 end;u8 user;char ip[46];}ses[NS];    // user: 0 = admin, sonst Nummer des Kontos; ip: Adresse bei der Anmeldung
static int fails;static u64 lockt;
void web_setpw(const char*p){                       // alle Sitzungen enden mit dem alten Passwort
  struct netcfg*n=&store.net;rnd_bytes(n->salt,16);n->iter=ITER;pbkdf2(p,n->salt,ITER,n->hash);n->pwset=1;memset(ses,0,sizeof ses);fails=0;lockt=0;}
static bool pw_ok(int u,const char*p){              // u<0: Konto unbekannt, dauert genauso lange
  u8 h[32];struct user*x=u>0?&store.user[u-1]:0;const u8*salt=x?x->salt:store.net.salt,*hash=x?x->hash:store.net.hash;pbkdf2(p,salt,MIN(x?x->iter:store.net.iter,1000000u),h);
  bool ok=equal_ct(h,hash,32);return u>=0&&store.net.pwset&&(!x||x->used)&&ok;}
static void kick_user(int u){for(int i=0;i<NS;i++)if(ses[i].end&&ses[i].user==u)memset(&ses[i],0,sizeof ses[i]);}
static void user_pw(int u,const char*p){struct user*x=&store.user[u-1];rnd_bytes(x->salt,16);x->iter=ITER;pbkdf2(p,x->salt,ITER,x->hash);kick_user(u);}
static int role(int s){int u=ses[s].user;return u?store.user[u-1].role:R_ADMIN;}
static u32 sees(int u){                                     // ein Bit je VM, die das Konto sieht. Wer alles verwaltet, sieht immer alle
  struct user*x=u?&store.user[u-1]:0;return !x||x->role==R_ADMIN||x->used==U_ALL?~0u:x->vms;}
static const char*uname(int u){return u?store.user[u-1].name:"admin";}

// ---- Antworten
static void answer(struct conn*c,int code,const char*type,const char*extra,const void*b,u32 n){
  const char*t=code==200?"OK":code==308?"Permanent Redirect":code==400?"Bad Request":code==401?"Unauthorized":code==403?"Forbidden":code==404?"Not Found":code==409?"Conflict":code==413?"Content Too Large":code==429?"Too Many Requests":"Error";
  c->hl=snprintf(c->hdr,sizeof c->hdr,"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
    "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src data:\r\nConnection: %s\r\n%s\r\n",code,t,type,n,c->close?"close":"keep-alive",extra?extra:"");
  c->body=b;c->bl=n;tcp_reply(c);}
struct out{char*p;u32 n;};
static void ap(struct out*o,const char*f,...) __attribute__((format(printf,2,3)));
static void ap(struct out*o,const char*f,...){va_list a;va_start(a,f);u32 k=vsnprintf(o->p+o->n,CBUF-o->n,f,a);va_end(a);o->n=MIN(o->n+k,CBUF-1);}
static void js(struct out*o,const char*s){ap(o,"\"");for(;*s;s++){u8 c=*s;if(c=='"'||c=='\\')ap(o,"\\%c",c);else if(c<32)ap(o,"\\u%04x",c);else ap(o,"%c",c);}ap(o,"\"");}
static void text(struct conn*c,int code,const char*s){struct out o={(char*)c->buf,0};ap(&o,"{\"text\":");js(&o,s);ap(&o,"}");answer(c,code,"application/json",0,o.p,o.n);}
static void good(struct conn*c){text(c,200,"");}
static void result(struct conn*c,const char*err){if(err)text(c,409,err);else good(c);}

// ---- Anfrage zerlegen
static u8 lo(u8 c){return c>='A'&&c<='Z'?c+32:c;}
static bool header(const char*h,const char*name,char*o,u32 cap){            // h: Kopfzeilen, mit 0 abgeschlossen
  u32 n=strlen(name);for(const char*p=h;(p=strstr(p,"\r\n"));){p+=2;u32 i=0;while(i<n&&lo(p[i])==(u8)name[i])i++;if(i<n||p[n]!=':')continue;
    p+=n+1;while(*p==' ')p++;for(i=0;p[i]&&p[i]!='\r'&&i+1<cap;i++)o[i]=p[i];o[i]=0;return true;}
  return false;}
static int hexv(u8 c){return c>='0'&&c<='9'?c-'0':lo(c)>='a'&&lo(c)<='f'?lo(c)-'a'+10:-1;}
static bool arg(const char*q,const char*k,char*o,u32 cap){                  // Werte aus der Adresse, nur einfache Zeichen
  u32 n=strlen(k);o[0]=0;while(*q){if(!memcmp(q,k,n)&&q[n]=='='){q+=n+1;u32 i=0;for(;*q&&*q!='&'&&i+1<cap;i++)o[i]=*q++;o[i]=0;return true;}while(*q&&*q!='&')q++;if(*q)q++;}return false;}
static u32 numarg(const char*q,const char*k,u32 def){char b[12];if(!arg(q,k,b,12)||!b[0])return def;u64 v=0;for(char*p=b;*p;p++){if(*p<'0'||*p>'9')return def;v=v*10+*p-'0';}return v>0xFFFFFFFF?def:v;}
static int session(const char*h){                                           // Nummer der Sitzung oder -1
  char k[600];u8 id[16];if(!header(h,"cookie",k,sizeof k))return -1;char*p=strstr(k,"kvsitzung=");if(!p)return -1;p+=10;
  for(int i=0;i<16;i++){int a=hexv(p[i*2]),b=a<0?-1:hexv(p[i*2+1]);if(b<0)return -1;id[i]=a<<4|b;}
  for(int i=0;i<NS;i++)if(ses[i].end>now_us()&&equal_ct(id,ses[i].id,16))return i;return -1;}
static int user_find(const char*n){                 // Nummer des Kontos oder -1. Groß- und Kleinschreibung ist gleich
  for(int u=0;u<=MAXUSER;u++){if(u&&!store.user[u-1].used)continue;const char*a=uname(u),*b=n;while(*a&&lo(*a)==lo(*b))a++,b++;if(!*a&&!*b)return u;}return -1;}
static void login(struct conn*c,char*pw){           // „Name, Zeilenwechsel, Passwort“. Ohne Zeilenwechsel ist admin gemeint
  int u=0;char*z=strstr(pw,"\n");if(z){*z=0;u=user_find(pw);pw=z+1;}
  u64 t=now_us();if(!store.net.pwset){text(c,403,"Lege zuerst am Bildschirm des Hosts mit W ein Passwort fest.");return;}
  if(t<lockt){text(c,429,"Bitte warte einen Moment und versuche es dann noch einmal.");return;}
  if(!pw_ok(u,pw)){fails++;lockt=now_us()+(fails>=5?30000000:500000);char a[46];conn_ip(c,a);kprintf("Web: Anmeldung von %s abgelehnt\n",a);text(c,403,"Mit diesen Angaben hat die Anmeldung nicht geklappt.");return;}
  fails=0;int s=0;for(int i=1;i<NS;i++)if(ses[i].end<ses[s].end)s=i;ses[s].user=u;
  rnd_bytes(ses[s].id,16);ses[s].end=now_us()+12ul*3600*1000000;conn_ip(c,ses[s].ip);char x[120],h[33];for(int i=0;i<16;i++)snprintf(h+i*2,3,"%02x",ses[s].id[i]);
  snprintf(x,sizeof x,"Set-Cookie: kvsitzung=%s; Path=/; HttpOnly; Secure; SameSite=Strict\r\n",h);char a[46];conn_ip(c,a);kprintf("Web: Anmeldung von %s (%s)\n",uname(u),a);answer(c,200,"application/json",x,"{}",2);}

// ---- Zustand als JSON
static void state(struct conn*c,int u,int cs){
  struct out o={(char*)c->buf,0};char ip[48];net_status(ip,sizeof ip);
  ap(&o,"{\"version\":\"" KV_VERSION "\",\"cpu\":");js(&o,cpu_name);ap(&o,",\"virt\":");js(&o,hw?hw->name:hw_why);ap(&o,",\"hostname\":");js(&o,storex.hostname);
  ap(&o,",\"hw\":%d,\"cores\":%d,\"memfree\":%lu,\"memtotal\":%lu,\"memcommit\":%lu,\"clock\":%u,\"sid\":%u,\"khz\":%u,\"disk\":%d,\"dsfree\":%lu,\"dstotal\":%lu,\"up\":%lu,\"net\":",hw!=0,ncpu,mem_free()>>20,mem_total()>>20,mem_committed(),clock_local(clock_sec()),sus_id(),(u32)tsc_khz,store_blk!=0,store_blk?store_free_sectors()/2048:0,store_blk?store.sectors/2048:0,now_us()/1000000);js(&o,ip);
  ap(&o,",\"me\":{\"name\":");js(&o,uname(u));ap(&o,",\"role\":%d,\"only\":%d}",u?store.user[u-1].role:R_ADMIN,sees(u)!=~0u);
  if(!u||store.user[u-1].role==R_ADMIN){ap(&o,",\"users\":[");int z=0;for(int k=0;k<MAXUSER;k++)if(store.user[k].used){ap(&o,"%s{\"u\":%d,\"role\":%d,\"only\":%d,\"vms\":%u,\"name\":",z++?",":"",k+1,store.user[k].role,store.user[k].used==U_SOME,store.user[k].vms);js(&o,store.user[k].name);ap(&o,"}");}ap(&o,"]");
    ap(&o,",\"sessions\":[");z=0;u64 nn=now_us();for(int k=0;k<NS;k++)if(ses[k].end>nn){ap(&o,"%s{\"n\":%d,\"me\":%d,\"role\":%d,\"age\":%lu,\"name\":",z++?",":"",k,k==cs,ses[k].user?store.user[ses[k].user-1].role:R_ADMIN,(nn-(ses[k].end-12ul*3600*1000000))/1000000);js(&o,uname(ses[k].user));ap(&o,",\"ip\":");js(&o,ses[k].ip);ap(&o,"}");}ap(&o,"]");}
  {struct timecfg*z=&store.time;ap(&o,",\"time\":{\"off\":%d,\"dst\":%d,\"on\":%d,\"age\":%d,\"srv\":",z->off,z->dst,z->on,clock_age());js(&o,z->srv);ap(&o,"}");}
  ap(&o,",\"syslog\":{\"on\":%d,\"port\":%d,\"srv\":",storex.logon,storex.logport?storex.logport:514);js(&o,storex.logsrv);ap(&o,"}");
  {int nv,np,nj=nas_state(&nv,&np);bool se=nv>=0&&(sees(u)>>nv&1);ap(&o,",\"nas\":{\"on\":%d,\"vm\":%d,\"pct\":%d}",storex.nassrv[0]!=0,se?nv:-1,se?np:0);(void)nj;}
  ap(&o,",\"maint\":%d",storex.maint);{int k=ova_vm();if(k>=0&&(sees(u)>>k&1))ap(&o,",\"ova\":{\"i\":%d,\"pct\":%d,\"size\":%lu}",k,ova_pct(),ova_size());}
  ap(&o,",\"alarms\":[");{int z=0,sev,av;const char*at;u32 since;for(int k=0;alarm_get(k,&sev,&av,&at,&since);k++){if(av>=0&&!(sees(u)>>av&1))continue;ap(&o,"%s{\"sev\":%d,\"vm\":%d,\"since\":%u,\"text\":",z++?",":"",sev,av,since?clock_local(since):0);js(&o,at);ap(&o,"}");}}ap(&o,"]");
  ap(&o,",\"disks\":[");for(int k=0,z=0;k<nblks;k++){struct blk*b=blks[k];if(b->kind!=BK_DISK||b->gone)continue;ap(&o,"%s{\"n\":%d,\"bus\":\"%s\",\"mb\":%lu,\"block\":%u,\"store\":%d,\"mir\":%d,",z++?",":"",k+1,b->bus,b->sectors/2048,b->ssize,mir_role(b)==1,mir_role(b));
    if(b->h.ok)ap(&o,"\"bad\":%d,\"temp\":%d,\"used\":%d,\"hours\":%u,\"err\":%u,\"moved\":%u,",b->h.bad,b->h.temp,b->h.used,b->h.hours,b->h.err,b->h.wait);ap(&o,"\"name\":");js(&o,b->model);ap(&o,"}");}ap(&o,"]");
  {int p,s=mir_state(&p);ap(&o,",\"mir\":{\"st\":%d,\"pct\":%d,\"lost\":%d}",s,p,mir_lost()!=0);}
  ap(&o,",\"pools\":[");{int z=0;for(int p=0;p<MAXPOOL;p++){struct pool*l=&storex.pool[p];if(!l->name[0])continue;bool ok=sees(u)==~0u;for(int k=0;k<MAXVM;k++)ok|=store.vm[k].used&&(sees(u)>>k&1)&&!strcmp(storex.vmgroup[k],l->name);if(!ok)continue;
    u64 us,zu;pool_sum(l->name,&us,&zu);ap(&o,"%s{\"reserve\":%u,\"limit\":%u,\"used\":%lu,\"commit\":%lu,\"name\":",z++?",":"",l->reserve,l->limit,us,zu);js(&o,l->name);ap(&o,"}");}}ap(&o,"]");
  ap(&o,",\"nic\":");js(&o,uplink?uplink->name:"");
  ap(&o,",\"nics\":[");for(int k=0;k<nnics;k++){struct nic*n=nics[k];u8*m=n->mac;ap(&o,"%s{\"n\":%d,\"on\":%d,\"use\":%d,\"mac\":\"%02x:%02x:%02x:%02x:%02x:%02x\",\"name\":",k?",":"",k+1,n->on,n==uplink&&n->on,m[0],m[1],m[2],m[3],m[4],m[5]);js(&o,n->name);ap(&o,"}");}ap(&o,"]");
  ap(&o,",\"vms\":[");bool f=true;
  for(int i=0;i<MAXVM;i++){struct vmcfg*v=&store.vm[i];if(!v->used||!(sees(u)>>i&1))continue;const u8*m=v->mac;struct load ld;vm_load(i,&ld);
    ap(&o,"%s{\"i\":%d,\"name\":",f?"":",",i);f=false;js(&o,v->name);
    ap(&o,",\"state\":%d,\"prep\":%d,\"down\":%d,\"cpu\":%u,\"mem\":%u,\"disk\":%lu,\"auto\":%d,\"fw\":%d,\"uefi\":%d,\"tpm\":%d,\"sb\":%d,\"vcpu\":%d,\"sus\":%d,\"susp\":%d,\"runs\":%u,\"disk2\":%lu,\"net2\":%d,\"iso\":%d,\"net\":%d,\"prio\":%d,\"cap\":%d,\"reserve\":%d,\"limit\":%d,\"netcap\":%d,\"macfree\":%d,\"promisc\":%d,\"order\":%d,\"sdelay\":%d,\"bal\":%d,\"rep\":%d,\"used\":%lu,\"up\":%lu,\"rd\":%lu,\"wr\":%lu,\"rx\":%lu,\"tx\":%lu,\"mac\":\"%02x:%02x:%02x:%02x:%02x:%02x\",\"err\":",snap_pct(i)<0?vm_state(i):VM_RUN,vm_prep(i),vm_going_down(i),vm_load_pct(i),v->mem_mb,v->disk_sect/2048,v->autostart,FWK(v->fw),FWE(v->fw),FWT(v->fw),FWS(v->fw),NVC(v->fw),sus_state(i),sus_pct(i),vm_runs(i),store.dsk[i].disk_sect/2048,store.nic2[i].on?store.nic2[i].net:-1,v->iso,v->net,store.res[i].prio,store.res[i].cap?store.res[i].cap:100,storex.memr[i].reserve,storex.memr[i].limit,storex.netlim[i],storex.secpol[i]&1,(storex.secpol[i]>>1)&1,storex.bootorder[i],storex.bootdelay[i],bal_on(i)?(int)bal_mb(i):-1,bal_rep(i),vm_own_mb(i),vm_uptime(i),ld.rd,ld.wr,vm_traffic(i,false),vm_traffic(i,true),m[0],m[1],m[2],m[3],m[4],m[5]);js(&o,vm_state(i)==VM_HALTED||vm_state(i)==VM_ERROR?vm_err(i):"");{char ipb[16];ipb[0]=0;if(vm_ip4(i)&&vm_state(i)==VM_RUN)ip_str(vm_ip4(i),ipb);ap(&o,",\"ip\":");js(&o,ipb);}{const char*hn=vm_state(i)==VM_RUN?vm_host(i):"";ap(&o,",\"host\":");js(&o,hn);}ap(&o,",\"note\":");js(&o,storex.note[i]);ap(&o,",\"group\":");js(&o,storex.vmgroup[i]);if(snap_pct(i)>=0)ap(&o,",\"sn\":%d",snap_pct(i));if(snap_err(i)[0]){ap(&o,",\"sne\":");js(&o,snap_err(i));}if(store.nic2[i].on){m=store.nic2[i].mac;ap(&o,",\"mac2\":\"%02x:%02x:%02x:%02x:%02x:%02x\"",m[0],m[1],m[2],m[3],m[4],m[5]);}{struct plan*p=&store.plan[i];ap(&o,",\"plan\":[%d,%d,%d,%d]",p->days,p->hour,p->min,p->keep);}ap(&o,",\"snaps\":[");int z=0;
    for(int s=-1;(s=snap_newest(i,s<0?~0u:snaps[s].seq))>=0;){ap(&o,"%s{\"s\":%d,\"a\":%d,\"m\":%u,\"t\":%u,\"name\":",z++?",":"",s,snaps[s].byplan,snap_mem(s),clock_local(snaps[s].time));js(&o,snaps[s].name);ap(&o,"}");}{struct plan*p=&storex.bplan[i];ap(&o,"],\"bplan\":[%d,%d,%d,%d],\"bok\":%u,\"berr\":",p->days,p->hour,p->min,p->keep?p->keep:7,storex.bok[i]?clock_local(storex.bok[i]):0);js(&o,nas_err(i));ap(&o,"}");}}
  ap(&o,"],\"isos\":[");f=true;for(int i=0;i<MAXISO;i++)if(store.iso[i].used){ap(&o,"%s{\"i\":%d,\"ready\":%d,\"mb\":%lu,\"name\":",f?"":",",i+1,store.iso[i].used==1,store.iso[i].sect/2048);f=false;js(&o,store.iso[i].name);ap(&o,"}");}
  ap(&o,"],\"nets\":[");f=true;for(int i=0;i<MAXNET;i++)if(store.vnet[i].used){ap(&o,"%s{\"i\":%d,\"up\":%d,\"vlan\":%d,\"dhcp\":%d,\"name\":",f?"":",",i+1,store.vnet[i].up,store.vnet[i].vlan,storex.netdhcp[i]);f=false;js(&o,store.vnet[i].name);ap(&o,"}");}
  char a[16],m[16],g[16];ip_str(hnet.fixed?hnet.ip:host_ip,a);ip_str(hnet.mask,m);ip_str(hnet.gw,g);
  ap(&o,"],\"host\":{\"vlan\":%u,\"fixed\":%d,\"ip\":\"%s\",\"mask\":\"%s\",\"gw\":\"%s\",\"v6\":%d,\"back\":%u,\"ip6\":[",hnet.vlan,hnet.fixed,a,hnet.fixed?m:"",hnet.fixed&&hnet.gw?g:"",hnet.v6,net_backs);char x[46];for(int i=0;ip6_get(i,x);i++)ap(&o,"%s\"%s\"",i?",":"",x);ip6_str(storex.ip6,x);ap(&o,"],\"ip6f\":\"");if(hnet.v6==H6_FIXED){ip6_str(hnet.ip6,x);ap(&o,"%s/%u",x,hnet.plen);}else if(storex.plen)ap(&o,"%s/%u",x,storex.plen);{const u8*w=hnet.v6==H6_FIXED?hnet.gw6:storex.gw6;x[0]=0;for(int i=0;i<16;i++)if(w[i]){ip6_str(w,x);break;}}ap(&o,"\",\"gw6\":\"%s",x);ap(&o,"\",\"note6\":\"%s\"}}",ip6_note()?ip6_note():"");answer(c,200,"application/json",0,o.p,o.n);}

// ---- Host-Einstellungen als lesbare JSON-Datei sichern (ohne Passwörter und Schlüssel)
static void config(struct conn*c){
  struct out o={(char*)c->buf,0};
  ap(&o,"{\"kernvisor-einstellungen\":1,\"version\":\"" KV_VERSION "\",\"hostname\":");js(&o,storex.hostname);
  {struct timecfg*z=&store.time;ap(&o,",\"time\":{\"off\":%d,\"dst\":%d,\"on\":%d,\"srv\":",z->off,z->dst,z->on);js(&o,z->srv);ap(&o,"}");}
  ap(&o,",\"nets\":[");bool f=true;for(int i=0;i<MAXNET;i++)if(store.vnet[i].used){ap(&o,"%s{\"up\":%d,\"vlan\":%d,\"dhcp\":%d,\"name\":",f?"":",",store.vnet[i].up,store.vnet[i].vlan,storex.netdhcp[i]);f=false;js(&o,store.vnet[i].name);ap(&o,"}");}
  ap(&o,"],\"users\":[");f=true;for(int k=0;k<MAXUSER;k++)if(store.user[k].used){ap(&o,"%s{\"role\":%d,\"only\":%d,\"name\":",f?"":",",store.user[k].role,store.user[k].used==U_SOME);f=false;js(&o,store.user[k].name);ap(&o,"}");}
  ap(&o,"],\"pools\":[");f=true;for(int p=0;p<MAXPOOL;p++)if(storex.pool[p].name[0]){ap(&o,"%s{\"reserve\":%u,\"limit\":%u,\"name\":",f?"":",",storex.pool[p].reserve,storex.pool[p].limit);f=false;js(&o,storex.pool[p].name);ap(&o,"}");}
  char a[16],m[16],g[16];ip_str(hnet.fixed?hnet.ip:host_ip,a);ip_str(hnet.mask,m);ip_str(hnet.gw,g);
  ap(&o,"],\"host\":{\"vlan\":%u,\"fixed\":%d,\"ip\":\"%s\",\"mask\":\"%s\",\"gw\":\"%s\",\"v6\":%d",hnet.vlan,hnet.fixed,a,hnet.fixed?m:"",hnet.fixed&&hnet.gw?g:"",hnet.v6);
  char x[46];ap(&o,",\"ip6f\":\"");if(hnet.v6==H6_FIXED){ip6_str(hnet.ip6,x);ap(&o,"%s/%u",x,hnet.plen);}else if(storex.plen){ip6_str(storex.ip6,x);ap(&o,"%s/%u",x,storex.plen);}
  {const u8*w=hnet.v6==H6_FIXED?hnet.gw6:storex.gw6;x[0]=0;for(int i=0;i<16;i++)if(w[i]){ip6_str(w,x);break;}}ap(&o,"\",\"gw6\":\"%s\"}}",x);
  answer(c,200,"application/json; charset=utf-8","Content-Disposition: attachment; filename=\"kernvisor-einstellungen.json\"\r\n",o.p,o.n);}

// ---- Einstellungen aus einer gesicherten Datei wieder einlesen (winziger JSON-Leser, nur für das eigene Format)
static const char*jws(const char*p){while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')p++;return p;}
static const char*jstr(const char*p,char*o,u32 cap){            // p an '"', o darf 0 sein; Zeiger hinter dem String oder 0
  if(*p!='"')return 0;p++;u32 i=0;
  for(;;){u8 ch=*p;if(!ch)return 0;if(ch=='"'){if(o)o[i]=0;return p+1;}p++;
    if(ch=='\\'){u8 e=*p++;if(!e)return 0;if(e=='u'){int vv=0;for(int k=0;k<4;k++){int h=hexv(*p++);if(h<0)return 0;vv=vv<<4|h;}ch=vv<32||vv>126?0:(u8)vv;}else ch=e=='n'?'\n':e=='t'?'\t':e=='r'?'\r':e;}
    if(ch&&ch>=0x20&&ch!=0x7f&&o&&i+1<cap)o[i++]=ch;}}
static const char*jskipval(const char*p){p=jws(p);                // überspringt einen beliebigen Wert, Strings korrekt
  if(*p=='"')return jstr(p,0,0);
  if(*p=='{'||*p=='['){char cl=*p=='{'?'}':']';p++;for(;;){p=jws(p);if(!*p)return 0;if(*p==cl)return p+1;
      if(cl=='}'){p=jstr(p,0,0);if(!p)return 0;p=jws(p);if(*p!=':')return 0;p++;}
      p=jskipval(p);if(!p)return 0;p=jws(p);if(*p==',')p++;else if(*p!=cl)return 0;}}
  while(*p&&*p!=','&&*p!='}'&&*p!=']'&&*p!=' '&&*p!='\t'&&*p!='\n'&&*p!='\r')p++;return p;}
static const char*jmember(const char*obj,const char*key){        // obj an '{'; Zeiger auf den Wert von key oder 0
  const char*p=jws(obj);if(*p!='{')return 0;p++;char k[32];
  for(;;){p=jws(p);if(*p=='}'||!*p)return 0;const char*ks=jstr(p,k,sizeof k);if(!ks)return 0;p=jws(ks);if(*p!=':')return 0;p=jws(p+1);
    if(!strcmp(k,key))return p;const char*nx=jskipval(p);if(!nx)return 0;p=jws(nx);if(*p==',')p++;else if(*p!='}')return 0;}}
static long jint(const char*p){p=jws(p);int s=1;if(*p=='-'){s=-1;p++;}long v=0;while(*p>='0'&&*p<='9')v=v*10+(*p++-'0');return v*s;}
static bool okname(const char*s);
static void import_config(struct conn*c,const u8*body){
  const char*j=(const char*)body,*mk=jmember(j,"kernvisor-einstellungen");
  if(!mk||jint(mk)!=1){text(c,409,"Das ist keine KernVisor-Einstellungsdatei.");return;}
  int nets=0;
  const char*hp=jmember(j,"hostname");if(hp&&*jws(hp)=='"')jstr(jws(hp),storex.hostname,sizeof storex.hostname);   // Bezeichnung
  const char*tp=jmember(j,"time");                                                                                // Zeit
  if(tp&&*jws(tp)=='{'){const char*op=jmember(tp,"off"),*dp=jmember(tp,"dst"),*onp=jmember(tp,"on"),*sp=jmember(tp,"srv");
    char srv[44]="";if(sp&&*jws(sp)=='"')jstr(jws(sp),srv,sizeof srv);
    if(op&&dp&&onp)clock_setup(jint(op),jint(dp),jint(onp)!=0,srv);}
  const char*np=jmember(j,"nets");                                                                                // virtuelle Netzwerke
  if(np){const char*p=jws(np);if(*p=='['){p++;for(;;){p=jws(p);if(*p==']'||!*p)break;
    if(*p=='{'){char name[20]="";const char*nmp=jmember(p,"name");if(nmp&&*jws(nmp)=='"')jstr(jws(nmp),name,sizeof name);
      const char*upp=jmember(p,"up"),*vp=jmember(p,"vlan"),*dhp=jmember(p,"dhcp");
      if(name[0]&&okname(name)&&!vnet_new(name,upp&&jint(upp),vp?jint(vp):0)){nets++;                              // vorhandener Name wird übersprungen
        if(dhp&&jint(dhp))for(int k=0;k<MAXNET;k++)if(store.vnet[k].used&&!strcmp(store.vnet[k].name,name)){storex.netdhcp[k]=1;break;}}}
    const char*nx=jskipval(p);if(!nx)break;p=jws(nx);if(*p==',')p++;else break;}}}
  const char*pp=jmember(j,"pools");int skip=0;                                                                     // Ressourcenpools
  if(pp){const char*p=jws(pp);if(*p=='['){p++;for(;;){p=jws(p);if(*p==']'||!*p)break;
    if(*p=='{'){char name[24]="";const char*nmp=jmember(p,"name"),*rp=jmember(p,"reserve"),*lp=jmember(p,"limit");if(nmp&&*jws(nmp)=='"')jstr(jws(nmp),name,sizeof name);
      long r=rp?jint(rp):0,l=lp?jint(lp):0;if(name[0]&&(r<0||l<0||r>983040||l>983040||pool_set(name,r,l)))skip++;}
    const char*nx=jskipval(p);if(!nx)break;p=jws(nx);if(*p==',')p++;else break;}}}
  bool ok=storex_save();if(ok)kprintf("Web: Einstellungen aus einer Datei eingelesen\n");
  struct out o={(char*)c->buf,0};ap(&o,"{\"text\":\"Einstellungen übernommen.%s\",\"nets\":%d}",skip?" Manche Pools passen nicht zum Arbeitsspeicher dieses Hosts und bleiben unverändert.":"",nets);answer(c,ok?200:409,"application/json",0,o.p,o.n);}

// ---- Bildschirm: nur veränderte Kacheln werden übertragen
#define TS 32
struct view{u32 who;int vm;u32 w,h;u64 t;u32 hash[4000];};
static struct view views[4];
static void screen(struct conn*c,int i,u32 who,bool full){
  struct view*w=&views[0];for(int k=0;k<4;k++){if(views[k].who==who){w=&views[k];break;}if(views[k].t<w->t)w=&views[k];}
  if(w->who!=who||w->vm!=i||full){w->who=who;w->vm=i;w->w=0;}w->t=now_us();
  u16*o=(u16*)c->buf;u32 gw=0,gh=0;int cx,cy;static u16 cell[ROWS*COLS];int k=vm_view(i,cell,&cx,&cy,&gw,&gh);
  o[0]=k;o[1]=gw;o[2]=gh;o[3]=cx;o[4]=cy;o[5]=0;u32 n=6;
  if(k==VW_TEXT){memcpy(o+6,cell,sizeof cell);n+=ROWS*COLS;w->w=0;}
  else if(k==VW_GFX){
    static u32 rows[TS][2560];if(w->w!=gw||w->h!=gh){memset(w->hash,0,sizeof w->hash);w->w=gw;w->h=gh;}
    u32 tx=(gw+TS-1)/TS,max=CBUF/2-TS*TS*2-8;static u32 pos;if(pos>=gh)pos=0;u32 y0=full?0:pos;y0-=y0%TS;u32 ny=(gh+TS-1)/TS;
    for(u32 r=0;r<ny&&n<max;r++){u32 y=y0+r*TS;if(y>=ny*TS)y-=ny*TS;u32 th=MIN(TS,gh-y);for(u32 q=0;q<th;q++)vm_row(i,y+q,rows[q]);
      for(u32 x=0;x<tx;x++){u32 tw=MIN(TS,gw-x*TS),h=2166136261u;for(u32 q=0;q<th;q++)for(u32 p=0;p<tw;p++)h=(h^rows[q][x*TS+p])*16777619u;if(!h)h=1;
        u32*hp=&w->hash[(y/TS*tx+x)%4000];if(*hp==h)continue;if(n>=max){pos=y;goto done;}*hp=h;
        o[n]=x;o[n+1]=y/TS;u32 m=n+3,run=0;u16 last=0;                       // Läufe gleicher Farbe: Anzahl, Farbe
        for(u32 q=0;q<th;q++)for(u32 p=0;p<tw;p++){u32 v=rows[q][x*TS+p];u16 z=(v>>8&0xF800)|(v>>5&0x7E0)|(v>>3&31);if(run&&z==last)run++;else{if(run){o[m++]=run;o[m++]=last;}run=1;last=z;}}
        o[m++]=run;o[m++]=last;o[n+2]=m-n-3;n=m;o[5]++;}}
    done:;}
  answer(c,200,"application/octet-stream",0,c->buf,n*2);}

// ---- ISO-Übertragung vom Browser direkt in den Datenspeicher
static struct{struct conn*c;int slot;u64 pos,len;u32 fill;}up;static char upname[40];static u8 ub[131072];static const char*uerr;
static void up_drop(const char*why){if(up.c){up.c->upl=0;up.c=0;memset(&store.iso[up.slot],0,sizeof store.iso[0]);if(why)kprintf("Web: ISO-Übertragung beendet: %s\n",why);}}
static bool up_flush(void){
  if(!up.fill)return true;u32 n=ALIGN_UP(up.fill,2048);memset(ub+up.fill,0,n-up.fill);
  if(up.pos==0&&(n<69632||ub[32768]!=1||memcmp(ub+32769,"CD001",5))){uerr="Diese Datei ist kein ISO-Abbild.";return false;}
  if(!up.pos){if(upname[0])strlcpy(store.iso[up.slot].name,upname,40);else iso_name(ub+32768,store.iso[up.slot].name);}
  if(!blk_rw(store_blk,store_lba+store.iso[up.slot].start+up.pos/512,n/512,ub,true)){uerr="Der Datenspeicher meldet einen Schreibfehler.";return false;}
  up.pos+=up.fill;up.fill=0;return true;}
static void up_begin(struct conn*c,u64 len){
  const char*e=0;int i=0;while(i<MAXISO&&store.iso[i].used)i++;u64 n=ALIGN_UP(len,2048)/512,at;
  if(!store_blk)e="Im Probebetrieb gibt es keinen Datenspeicher für ISOs.";else if(up.c)e="Es wird gerade schon eine ISO übertragen.";else if(i==MAXISO)e="Es sind bereits 8 ISO-Abbilder gespeichert.";
  else if(len<69632)e="Diese Datei ist kein ISO-Abbild.";else if(!store_alloc(n,&at))e="Im Datenspeicher ist nicht genug Platz.";
  if(e){c->close=true;text(c,409,e);return;}
  struct isocfg*s=&store.iso[i];memset(s,0,sizeof*s);s->used=2;s->start=at;s->sect=n;strlcpy(s->name,"Wird übertragen",40);up.c=c;up.slot=i;up.pos=0;up.fill=0;up.len=len;c->upl=len;}
static void up_data(struct conn*c,const u8*d,u32 n){
  while(n){u32 k=MIN(n,(u32)sizeof ub-up.fill);memcpy(ub+up.fill,d,k);up.fill+=k;d+=k;n-=k;c->upl-=k;
    if((up.fill==sizeof ub||!c->upl)&&!up_flush()){up_drop(uerr);c->close=true;text(c,409,uerr);return;}}
  if(!c->upl){int s=up.slot;blk_flush(store_blk);store.iso[s].used=1;
    if(!store_save()){up_drop("Speichern");text(c,409,"Die Einstellungen konnten nicht gespeichert werden.");return;}
    kprintf("Web: ISO %s übernommen\n",store.iso[s].name);up.c=0;good(c);}}
// ---- Sichern: die Datei entsteht beim Senden, ihre Länge steht vorher nicht fest (chunked)
static struct conn*exc,*imc;static bool exova;
void web_more(struct conn*c){
  u8*b=c->buf;i32 n=bk_next(b+16,CBUF-32);if(n==-2){c->bl=0;c->hl=0;c->want=true;return;}      // gerade nichts zu senden, gleich noch einmal
  if(n<0){c->more=false;c->close=true;c->bl=0;c->hl=c->ro=0;exc=0;bk_export_end(false);return;}   // ohne Schlusszeichen meldet der Browser den Abbruch
  if(exova){c->body=b+16;c->bl=n;c->hl=0;if(ova_done()){c->more=false;exc=0;bk_export_end(true);}return;}
  char h[12];int k=snprintf(h,sizeof h,"%x\r\n",n);c->body=b+16-k;memcpy(b+16-k,h,k);memcpy(b+16+n,"\r\n",2);c->bl=k+n+2;
  if(!n){c->bl=k+2;c->more=false;exc=0;bk_export_end(true);}}
static void export_ova(struct conn*c,int i){       // hier steht die Länge vorher fest, siehe ova.c
  const char*e=ova_take(i);if(e){text(c,409,e);return;}exc=c;exova=true;c->more=true;c->want=false;
  c->hl=snprintf(c->hdr,sizeof c->hdr,"HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lu\r\nContent-Disposition: attachment; filename=\"%s.ova\"\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: %s\r\n\r\n",ova_size(),store.vm[i].name,c->close?"close":"keep-alive");
  c->body=c->buf;c->bl=0;tcp_reply(c);}
static void export(struct conn*c,int i,bool live){
  const char*e=bk_export(i,live);if(e){text(c,409,e);return;}exc=c;exova=false;c->more=true;c->want=false;
  c->hl=snprintf(c->hdr,sizeof c->hdr,"HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nTransfer-Encoding: chunked\r\nContent-Disposition: attachment; filename=\"%s.kvsicherung\"\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: %s\r\n\r\n",store.vm[i].name,c->close?"close":"keep-alive");
  c->body=c->buf;c->bl=0;tcp_reply(c);}
// ---- Wiederherstellen
static void im_drop(const char*why){if(imc){imc->upl=0;imc=0;bk_import_abort(why);}}
static void im_data(struct conn*c,const u8*d,u32 n){
  c->upl-=n;const char*e=bk_import_data(d,n);if(!e&&!c->upl)e=bk_import_end();if(e){im_drop(e);c->close=true;text(c,409,e);return;}if(!c->upl){imc=0;good(c);}}
void web_closed(struct conn*c){if(up.c==c)up_drop("Verbindung getrennt");if(imc==c)im_drop("Verbindung getrennt");if(exc==c){exc=0;bk_export_end(false);}}

// ---- Befehle
static bool okname(const char*s){for(;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='-'||*s=='_'))return false;return true;}
static void create(struct conn*c,const char*q){
  struct vmcfg v;memset(&v,0,sizeof v);if(!arg(q,"name",v.name,20)||!okname(v.name)){text(c,400,"Der Name darf Buchstaben, Ziffern, - und _ enthalten.");return;}
  u32 g=numarg(q,"guest",0),d=numarg(q,"disk",0);v.mem_mb=numarg(q,"mem",0)&~1u;v.disk_sect=(u64)d*2048;u32 p=numarg(q,"vcpu",1);u32 dev=numarg(q,"dev",numarg(q,"compat",0));v.fw=!g?0:(dev==2?FW_AHCI:dev==1?FW_COMPAT:FW_VIRTIO)|((p-1)&7)<<4|(numarg(q,"uefi",0)?0x80|(numarg(q,"sec",0)&3)<<2:0);if(p<1||p>MAXVC){text(c,409,"Bitte 1 bis 8 Prozessoren wählen. Das mitgelieferte Linux nutzt einen.");return;}
  u32 w=numarg(q,"net",0);if(!vnet_ok(w)){text(c,409,"Dieses Netzwerk gibt es nicht mehr.");return;}v.net=w;
  if(g>=2){if(g-2>=MAXISO||store.iso[g-2].used!=1){text(c,409,"Diese ISO gibt es nicht mehr.");return;}v.iso=g-1;}
  const char*e=0;int i=vm_create(&v,&e);if(i<0){text(c,409,e);return;}struct out o={(char*)c->buf,0};ap(&o,"{\"i\":%d}",i);answer(c,200,"application/json",0,o.p,o.n);}
static const char*user_vms(struct user*x,bool only,const char*b){           // je Zeile die MAC-Adresse einer VM: Ein Platz kann inzwischen einer anderen VM gehören
  u32 set=0;struct user old=*x;
  while(only&&*b){char t[18];u32 k=0;while(b[k]&&b[k]!='\n')k++;int i=0;
    for(;i<MAXVM;i++){const u8*m=store.vm[i].mac;snprintf(t,sizeof t,"%02x:%02x:%02x:%02x:%02x:%02x",m[0],m[1],m[2],m[3],m[4],m[5]);if(store.vm[i].used&&k==17&&!memcmp(b,t,17))break;}
    if(i==MAXVM)return "Eine der ausgewählten VMs gibt es nicht mehr.";
    set|=1u<<i;b+=k;if(*b)b++;}
  x->used=only?U_SOME:U_ALL;x->vms=set;if(!store_save()){*x=old;return "Speichern fehlgeschlagen.";}
  int n=0;for(int i=0;i<MAXVM;i++)n+=set>>i&1;if(only)kprintf("Web: Konto %s sieht %d ausgewählte VM%s\n",x->name,n,n==1?"":"s");else kprintf("Web: Konto %s sieht alle VMs\n",x->name);return 0;}
static void gname(char*d,const u8*b,u32 n){u32 j=0;for(u32 k=0;k<n&&j<23;k++)if(b[k]>=0x20&&b[k]!=0x7f)d[j++]=b[k];d[j]=0;}   // Name einer Gruppe, ohne Steuerzeichen
static void route(struct conn*c,bool post,const char*path,const char*q,const char*h,u8*body,u32 n){
  char op[12];u32 i=numarg(q,"i",~0u);
  if(!post&&!strcmp(path,"/")){answer(c,200,"text/html; charset=utf-8",0,page,page_end-page);return;}
  if(memcmp(path,"/api/",5)){text(c,404,"Diese Seite gibt es nicht.");return;}path+=5;
  if(post&&!header(h,"x-kernvisor",op,12)){text(c,403,"Anfrage abgelehnt.");return;}     // Schutz vor fremden Webseiten
  if(post&&!strcmp(path,"login")){login(c,(char*)body);return;}
  int s=session(h);if(s<0){text(c,401,store.net.pwset?"Bitte melde dich an.":"Lege zuerst am Bildschirm des Hosts mit W ein Passwort fest.");return;}
  int me=ses[s].user,ro=role(s),need=R_ADMIN;                               // welche Rolle die Anfrage braucht
  if(!strcmp(path,"state")||!strcmp(path,"stats")||!strcmp(path,"logout")||!strcmp(path,"password"))need=R_VIEW;
  else if(!strcmp(path,"log")||!strcmp(path,"screen")||!strcmp(path,"keys")||!strcmp(path,"mouse")||!strcmp(path,"text"))need=R_OPER;
  else if(!strcmp(path,"vm")){arg(q,"op",op,12);if(!strcmp(op,"start")||!strcmp(op,"stop")||!strcmp(op,"down")||!strcmp(op,"cd")||!strcmp(op,"hold")||!strcmp(op,"discard"))need=R_OPER;}
  if(ro<need){text(c,403,"Dafür reichen die Rechte deines Kontos nicht aus.");return;}
  if(sees(me)!=~0u){                                                       // Konto nur für bestimmte VMs: Die übrigen gibt es für dieses Konto nicht
    if(!strcmp(path,"log")){text(c,403,"Das Protokoll betrifft den ganzen Host und ist nur für Konten mit Zugriff auf alle VMs da.");return;}
    if(i<MAXVM&&!(sees(me)>>i&1)){text(c,409,"Diese VM gibt es nicht mehr.");return;}}
  net_confirm();                                                           // wer angemeldet ist, hat den Host unter den neuen Einstellungen erreicht
  if(!post){
    if(!strcmp(path,"state")){state(c,me,s);return;}
    if(!strcmp(path,"log")){answer(c,200,"text/plain; charset=utf-8",0,klog,klog_len);return;}
    if(!strcmp(path,"peer")){answer(c,200,"application/json",0,c->buf,mv_json((char*)c->buf,8192));return;}
    if(!strcmp(path,"nas")){answer(c,200,"application/json",0,c->buf,nas_json((char*)c->buf,CBUF));return;}
    if(!strcmp(path,"stats")){u32 r=numarg(q,"r",0);if(i>MAXVM||r>1||(i<MAXVM&&!store.vm[i].used)){text(c,409,"Diese VM gibt es nicht mehr.");return;}answer(c,200,"application/octet-stream",0,c->buf,stats_get(i,r,(u32*)c->buf));return;}
    if(!strcmp(path,"export")&&i<MAXVM&&store.vm[i].used){if(numarg(q,"ova",0))export_ova(c,i);else export(c,i,numarg(q,"live",0)!=0);return;}
    if(!strcmp(path,"config")){config(c);return;}
    if(!strcmp(path,"screen")&&i<MAXVM){screen(c,i,numarg(q,"v",0),numarg(q,"full",0));return;}
    text(c,404,"Diese Seite gibt es nicht.");return;}
  if(!strcmp(path,"logout")){memset(&ses[s],0,sizeof ses[s]);good(c);return;}
  if(!strcmp(path,"logclear")){klog_clear();kprintf("Web: Protokoll von %s geleert\n",uname(me));good(c);return;}
  if(!strcmp(path,"hostname")){char*d=storex.hostname;u32 j=0;for(u32 k=0;k<n&&j<31;k++){u8 ch=body[k];if(ch>=0x20&&ch!=0x7f)d[j++]=ch;}d[j]=0;   // Bezeichnung aus dem Anfragekörper, ohne Steuerzeichen
    bool ok=storex_save();if(ok)kprintf("Web: Bezeichnung des Hosts geändert\n");result(c,ok?0:"Speichern fehlgeschlagen.");return;}
  if(!strcmp(path,"config")){import_config(c,body);return;}
  if(!strcmp(path,"session")){u32 k=numarg(q,"n",~0u);arg(q,"op",op,12);
    if(strcmp(op,"end")||k>=NS||!ses[k].end){text(c,409,"Diese Sitzung gibt es nicht mehr.");return;}
    if((int)k==s){text(c,409,"Die eigene Sitzung beendest du mit „Abmelden\".");return;}
    kprintf("Web: Sitzung von %s beendet\n",uname(ses[k].user));memset(&ses[k],0,sizeof ses[k]);good(c);return;}
  if(!strcmp(path,"pool")){char d[24];gname(d,body,n);result(c,pool_set(d,numarg(q,"reserve",0),numarg(q,"limit",0)));return;}
  if(!strcmp(path,"maint")){storex.maint=numarg(q,"on",0)!=0;bool ok=storex_save();
    if(ok){kprintf("Web: Wartungsmodus %s\n",storex.maint?"eingeschaltet":"beendet");
      if(storex.maint&&numarg(q,"hold",0)){int cnt=0;for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&vm_state(k)==VM_RUN&&!vm_suspend(k,false))cnt++;if(cnt)kprintf("Web: %d laufende VM%s werden angehalten\n",cnt,cnt==1?"":"s");}}
    result(c,ok?0:"Speichern fehlgeschlagen.");return;}
  if(!strcmp(path,"mirror")){u32 k=numarg(q,"n",~0u);const char*e=!k?mir_del():k>(u32)nblks?"Diesen Datenträger gibt es nicht.":mir_add(blks[k-1]);result(c,e);return;}   // n: Datenträger, 0: Spiegel entfernen
  if(!strcmp(path,"nas")){char s[46];arg(q,"srv",s,46);result(c,nas_set(s,(char*)body,numarg(q,"uid",0),numarg(q,"gid",0)));return;}      // der Ordner steht im Anfragekörper
  if(!strcmp(path,"nasop")){char nm[20];arg(q,"op",op,12);arg(q,"name",nm,20);const char*e="Unbekannter Befehl.";      // Dateiname im Anfragekörper
    if(!strcmp(op,"list"))e=nas_list();else if(!strcmp(op,"stop")){nas_stop();e=0;}else if(!strcmp(op,"del"))e=nas_del((char*)body);
    else if(!strcmp(op,"restore"))e=nm[0]&&okname(nm)?nas_restore((char*)body,nm):"Der Name darf Buchstaben, Ziffern, - und _ enthalten.";
    result(c,e);return;}
  if(!strcmp(path,"syslog")){char s[46];arg(q,"srv",s,46);u32 on=numarg(q,"on",0),port=numarg(q,"port",514);u8 a[16];
    if(on&&!net_num(s,a)){text(c,409,"Bitte die IP-Adresse des Servers eingeben.");return;}
    if(port<1||port>65535)port=514;strlcpy(storex.logsrv,s,46);storex.logport=port;storex.logon=on!=0;
    bool ok=storex_save();if(ok)kprintf("Web: Protokoll-Server %s\n",storex.logon?storex.logsrv:"ausgeschaltet");result(c,ok?0:"Speichern fehlgeschlagen.");return;}
  if(!strcmp(path,"new")){create(c,q);return;}
  if(!strcmp(path,"password")){char*b=(char*)body,*z=strstr(b,"\n");if(!z||strlen(z+1)<8){text(c,400,"Das neue Passwort braucht mindestens 8 Zeichen.");return;}*z=0;
    u64 t=now_us();if(t<lockt||!pw_ok(me,b)){if(t>=lockt)lockt=now_us()+1000000;text(c,403,"Das bisherige Passwort passt nicht.");return;}if(me)user_pw(me,z+1);else web_setpw(z+1);result(c,store_save()?0:"Speichern fehlgeschlagen.");return;}
  if(!memcmp(path,"user",4)){const char*e=0;u32 u=numarg(q,"u",0),rl=numarg(q,"role",9);struct user*x=u&&u<=MAXUSER&&store.user[u-1].used?&store.user[u-1]:0;
    if(!strcmp(path,"usernew")){char nm[20];arg(q,"name",nm,20);for(u=1;u<=MAXUSER&&store.user[u-1].used;)u++;
      if(!nm[0]||!okname(nm))e="Der Name darf Buchstaben, Ziffern, - und _ enthalten.";else if(user_find(nm)>=0)e="Dieses Konto gibt es schon.";else if(rl>R_ADMIN)e="Bitte eine Rolle wählen.";
      else if(n<8)e="Das Passwort braucht mindestens 8 Zeichen.";else if(u>MAXUSER)e="Es sind bereits 8 weitere Konten angelegt.";
      else{x=&store.user[u-1];memset(x,0,sizeof*x);strlcpy(x->name,nm,20);x->role=rl;user_pw(u,(char*)body);x->used=numarg(q,"only",0)?U_SOME:U_ALL;if(!store_save()){memset(x,0,sizeof*x);e="Speichern fehlgeschlagen.";}else kprintf("Web: Konto %s angelegt\n",nm);}}
    else if(!x)e="Dieses Konto gibt es nicht mehr.";
    else if(!strcmp(path,"userpw")){if(n<8)e="Das Passwort braucht mindestens 8 Zeichen.";else{user_pw(u,(char*)body);e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(u==(u32)me)e="Dein eigenes Konto kann nur eine andere Person mit Verwaltungsrechten ändern.";
    else if(!strcmp(path,"userrole")){if(rl>R_ADMIN)e="Bitte eine Rolle wählen.";else{x->role=rl;e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(path,"uservms"))e=user_vms(x,numarg(q,"only",0)!=0,(char*)body);
    else if(!strcmp(path,"userdel")){kick_user(u);kprintf("Web: Konto %s gelöscht\n",x->name);memset(x,0,sizeof*x);e=store_save()?0:"Speichern fehlgeschlagen.";}
    else e="Unbekannter Befehl.";result(c,e);return;}
  if(!strcmp(path,"netnew")){char nm[24];arg(q,"name",nm,20);result(c,okname(nm)?vnet_new(nm,numarg(q,"up",0)!=0,numarg(q,"vlan",0)):"Der Name darf Buchstaben, Ziffern, - und _ enthalten.");return;}
  if(!strcmp(path,"netname")){char nm[24];arg(q,"name",nm,20);result(c,okname(nm)?vnet_rename(numarg(q,"n",0),nm):"Der Name darf Buchstaben, Ziffern, - und _ enthalten.");return;}
  if(!strcmp(path,"hostnet")){struct hostnet hn={numarg(q,"fixed",0)!=0,MIN(numarg(q,"v6",0),9u),MIN(numarg(q,"vlan",9999),9999u),0,0,0,0,{0},{0}};char s6[48],g6[48],a[17],m[17],g[17];arg(q,"ip",a,17);arg(q,"mask",m,17);arg(q,"gw",g,17);const char*e=net_check(&hn,a,m,g);arg(q,"ip6",s6,48);arg(q,"gw6",g6,48);if(!e)e=net_check6(&hn,s6,g6);
    int nv,np;if(!e&&(up.c||imc||exc||nas_state(&nv,&np)))e="Es läuft gerade noch eine Übertragung. Bitte warte, bis sie fertig ist.";
    if(!e&&hn.fixed==hnet.fixed&&hn.v6==hnet.v6&&hn.vlan==hnet.vlan&&hn.ip==(hn.fixed?hnet.ip:0)&&hn.mask==(hn.fixed?hnet.mask:0)&&hn.gw==(hn.fixed?hnet.gw:0)&&(hn.v6!=H6_FIXED||(hn.plen==hnet.plen&&!memcmp(hn.ip6,hnet.ip6,16)&&!memcmp(hn.gw6,hnet.gw6,16))))e="Diese Einstellungen gelten bereits.";
    if(!e)net_try(&hn);result(c,e);return;}
  if(!strcmp(path,"peer")){char a[48];arg(q,"ip",a,48);result(c,mv_open(a));return;}                       // anderer Host: Adresse, Anmeldung, VM holen, vergessen
  if(!strcmp(path,"peerlogin")){char*b=(char*)body,*z=strstr(b,"\n");if(!z){text(c,400,"Anfrage nicht verstanden.");return;}*z=0;result(c,mv_login(b,z+1));memset(body,0,n);return;}
  if(!strcmp(path,"peerget")){char nm[20];arg(q,"name",nm,20);result(c,mv_get(i,nm,numarg(q,"del",0)!=0,numarg(q,"live",0)!=0));return;}
  if(!strcmp(path,"peerend")){mv_end();good(c);return;}
  if(!strcmp(path,"time")){char nm[60];arg(q,"srv",nm,60);result(c,clock_setup((i32)numarg(q,"off",9999)-720,numarg(q,"dst",9),numarg(q,"on",0)!=0,nm));return;}      // off ist um 720 verschoben, damit es nie negativ ist
  if(!strcmp(path,"netdel")){result(c,vnet_del(numarg(q,"n",0)));return;}
  if(!strcmp(path,"netdhcp")){u32 nn=numarg(q,"n",0);if(nn<1||nn>MAXNET||!store.vnet[nn-1].used||store.vnet[nn-1].up){result(c,"Adressvergabe gibt es nur für interne Netzwerke.");return;}storex.netdhcp[nn-1]=numarg(q,"to",0)!=0;result(c,storex_save()?0:"Speichern fehlgeschlagen.");return;}
  if(!strcmp(path,"isodel")){
    if(i<1||i>MAXISO||store.iso[i-1].used!=1){text(c,409,"Diese ISO gibt es nicht mehr.");return;}
    for(int k=0;k<MAXVM;k++)if(store.vm[k].used&&store.vm[k].iso==i){text(c,409,"Diese ISO liegt noch im CD-Laufwerk einer VM. Bitte erst auswerfen.");return;}
    memset(&store.iso[i-1],0,sizeof store.iso[0]);result(c,store_save()?0:"Speichern fehlgeschlagen.");return;}
  if(!strcmp(path,"host")){arg(q,"op",op,12);int k=!strcmp(op,"reboot")?HE_REBOOT:!strcmp(op,"off")?HE_OFF:HE_NONE;if(k){up_drop("Host wird beendet");im_drop("Host wird beendet");host_end(k,numarg(q,"hold",0)!=0);}result(c,k?0:"Unbekannter Befehl.");return;}
  if(i>=MAXVM||!store.vm[i].used){text(c,409,"Diese VM gibt es nicht mehr.");return;}
  struct vmcfg*v=&store.vm[i];
  if(!strcmp(path,"keys")){for(u32 k=0;k+1<n;k+=2)vm_scancode(i,body[k]&0x7F,body[k+1]&1,body[k]>>7);good(c);return;}
  if(!strcmp(path,"mouse")){for(u32 k=0;k+6<=n;k+=6){int16_t x,y;memcpy(&x,body+k,2);memcpy(&y,body+k+2,2);vm_mouse(i,x,y,body[k+4],(signed char)body[k+5]);}good(c);return;}
  if(!strcmp(path,"text")){vm_input(i,(char*)body,n);good(c);return;}
  if(!strcmp(path,"vm")){arg(q,"op",op,12);const char*e="Unbekannter Befehl.";
    if(!strcmp(op,"start")){e=vm_start(i);if(e&&vm_prep(i)>=0){text(c,200,e);return;}}
    else if(!strcmp(op,"stop")){e=0;if(vm_state(i)!=VM_OFF)vm_stop(i);}
    else if(!strcmp(op,"hold"))e=vm_suspend(i,false);
    else if(!strcmp(op,"discard"))e=sus_discard(i);
    else if(!strcmp(op,"backup"))e=bk_can_export(i);
    else if(!strcmp(op,"ova"))e=ova_begin(i);
    else if(!strcmp(op,"ovaend")){e=ova_vm()==(int)i?0:"Für diese VM läuft gerade kein Export.";if(!e){if(exc){exc->more=false;exc->close=true;exc=0;}bk_export_end(false);}}
    else if(!strcmp(op,"down"))e=vm_shutdown(i);
    else if(!strcmp(op,"delete")){char r[16];u32 want=numarg(q,"runs",0);e=arg(q,"runs",r,16)&&want!=vm_runs(i)?"Die VM wurde inzwischen verwendet.":0;if(!e&&mv_held(i))vm_stop(i);if(!e)e=vm_delete(i);}      // runs: Umzug auf einen anderen Host
    else if(!strcmp(op,"auto")){v->autostart=numarg(q,"to",0)!=0;e=store_save()?0:"Speichern fehlgeschlagen.";}
    else if(!strcmp(op,"note")){char*d=storex.note[i];u32 j=0;for(u32 k=0;k<n&&j<95;k++){u8 ch=body[k];if(ch>=0x20&&ch!=0x7f)d[j++]=ch;}d[j]=0;e=storex_save()?0:"Speichern fehlgeschlagen.";}   // freie Notiz aus dem Anfragekörper, ohne Steuerzeichen
    else if(!strcmp(op,"group")){char d[24];gname(d,body,n);e=pool_join(i,d);}   // Gruppe (Ordner) aus dem Anfragekörper, ohne Steuerzeichen
    else if(!strcmp(op,"order")){u32 x=numarg(q,"to",0);if(x>MAXVM)e="Bitte eine Reihenfolge bis 16 wählen.";else{storex.bootorder[i]=x;e=storex_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"sdelay")){u32 x=numarg(q,"to",0);if(x>600)e="Bitte eine Wartezeit bis 600 Sekunden wählen.";else{storex.bootdelay[i]=x;e=storex_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"snap")){char nm[36];arg(q,"name",nm,33);e=okname(nm)?numarg(q,"mem",0)?snap_ram(i,nm):snap_new(i,nm):"Der Name darf Buchstaben, Ziffern, - und _ enthalten.";}
    else if(!strcmp(op,"plan"))e=snap_setplan(i,numarg(q,"days",999),numarg(q,"h",99),numarg(q,"m",99),numarg(q,"keep",0));
    else if(!strcmp(op,"nas"))e=nas_now(i);
    else if(!strcmp(op,"bplan"))e=nas_plan(i,numarg(q,"days",999),numarg(q,"h",99),numarg(q,"m",99),numarg(q,"keep",0));
    else if(!strcmp(op,"revert"))e=snap_revert(i,numarg(q,"s",MAXSNAP),numarg(q,"mem",0));
    else if(!strcmp(op,"snapdel"))e=snap_delete(i,numarg(q,"s",MAXSNAP));
    else if(!strcmp(op,"prio")){u32 x=numarg(q,"to",9);if(x>2)e="Bitte eine Priorität wählen.";else{store.res[i].prio=x;e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"cap")){u32 x=numarg(q,"to",0);if(x<5||x>100)e="Bitte 5 bis 100 Prozent wählen.";else{store.res[i].cap=x==100?0:x;e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"reserve")){u32 x=numarg(q,"to",0);if(x>v->mem_mb)e="Die Reservierung darf den Arbeitsspeicher der VM nicht übersteigen.";else if(storex.memr[i].limit&&x>storex.memr[i].limit)e="Die Reservierung darf die Obergrenze nicht übersteigen.";else{storex.memr[i].reserve=x;e=storex_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"limit")){u32 x=numarg(q,"to",0);if(x&&x>v->mem_mb)e="Die Obergrenze darf den Arbeitsspeicher der VM nicht übersteigen.";else if(x&&x<storex.memr[i].reserve)e="Die Obergrenze darf die Reservierung nicht unterschreiten.";else{storex.memr[i].limit=x;e=storex_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"netcap")){u32 x=numarg(q,"to",0);if(x>10000)e="Bitte eine Bandbreite bis 10000 MBit/s wählen.";else{storex.netlim[i]=x;e=storex_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"macfree")){storex.secpol[i]=(storex.secpol[i]&~1)|(numarg(q,"to",0)!=0);e=storex_save()?0:"Speichern fehlgeschlagen.";}
    else if(!strcmp(op,"promisc")){storex.secpol[i]=(storex.secpol[i]&~2)|(numarg(q,"to",0)?2:0);e=storex_save()?0:"Speichern fehlgeschlagen.";}
    else if(!strcmp(op,"rename")){char nm[20];arg(q,"name",nm,20);e=okname(nm)?vm_rename(i,nm):"Der Name darf Buchstaben, Ziffern, - und _ enthalten.";}
    else if(!strcmp(op,"grow"))e=vm_grow(i,numarg(q,"k",0)==1,numarg(q,"to",0));
    else if(!strcmp(op,"disk2")){u32 m=numarg(q,"to",0);e=m<16?"Die Festplatte braucht mindestens 16 MB.":vm_disk2(i,m);}
    else if(!strcmp(op,"disk2del"))e=vm_disk2(i,0);
    else if(!strcmp(op,"net2"))e=vm_nic2(i,true,numarg(q,"to",~0u));
    else if(!strcmp(op,"net2del"))e=vm_nic2(i,false,0);
    else if(!strcmp(op,"clone")){char nm[20];e=0;if(!arg(q,"name",nm,20)||!nm[0]||!okname(nm))e="Der Name darf Buchstaben, Ziffern, - und _ enthalten.";else vm_clone(i,nm,&e);}
    else if(!strcmp(op,"compat")){if(!v->fw)e="Das mitgelieferte Linux nutzt immer virtio.";else if(vm_state(i)==VM_RUN)e="Bitte die VM zuerst ausschalten.";else if(vm_held(i))e=vm_held(i);else{u32 to=numarg(q,"to",0);v->fw=(v->fw&0xFC)|(to==2?FW_AHCI:to==1?FW_COMPAT:FW_VIRTIO);e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"uefi")){if(!v->fw)e="Das mitgelieferte Linux braucht keine Firmware.";else if(vm_state(i)==VM_RUN)e="Bitte die VM zuerst ausschalten.";else if(vm_held(i))e=vm_held(i);else if((v->fw&12)&&!numarg(q,"to",0))e="Mit BIOS gibt es kein TPM und kein Secure Boot. Schalte beides zuerst aus.";else{v->fw=(v->fw&0x7F)|(numarg(q,"to",0)?0x80:0);e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"mem")){u32 m=numarg(q,"to",0)&~1u;if(vm_state(i)==VM_RUN)e="Bitte die VM zuerst ausschalten.";else if(vm_held(i))e=vm_held(i);else if(m<64||m>MAXMEM)e="Bitte 64 bis 61440 MB Arbeitsspeicher wählen.";else{v->mem_mb=m;e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"sec")){u32 to=numarg(q,"to",0);e=to>3?"Unbekannte Anfrage.":vm_setfw(i,to);}
    else if(!strcmp(op,"vcpu")){u32 p=numarg(q,"to",0);if(!v->fw)e="Das mitgelieferte Linux nutzt einen Prozessor.";else if(vm_state(i)==VM_RUN)e="Bitte die VM zuerst ausschalten.";else if(vm_held(i))e=vm_held(i);else if(p<1||p>MAXVC||p>(u32)ncpu)e="So viele Prozessorkerne hat der Host nicht.";else{v->fw=(v->fw&0x8F)|(p-1)<<4;e=store_save()?0:"Speichern fehlgeschlagen.";}}
    else if(!strcmp(op,"net")){u32 w=numarg(q,"to",~0u);if(!vnet_ok(w))e="Dieses Netzwerk gibt es nicht mehr.";else{v->net=w;e=store_save()?0:"Speichern fehlgeschlagen.";}}      // wirkt auch bei laufender VM sofort
    else if(!strcmp(op,"cd")){u32 k=numarg(q,"to",0);if(!v->fw||k>MAXISO||(k&&store.iso[k-1].used!=1))e="Diese ISO gibt es nicht mehr.";else{v->iso=k;e=store_save()?0:"Speichern fehlgeschlagen.";vm_media(i);}}
    result(c,e);return;}
  text(c,404,"Diese Seite gibt es nicht.");}
static void next(struct conn*c){                    // vollständige Anfragen im Puffer bearbeiten
  while(c->rqn&&!c->act&&!c->close&&!c->upl){
    c->rq[c->rqn]=0;char*r=(char*)c->rq,*e=strstr(r,"\r\n\r\n");
    if(!e){if(c->rqn>=RQMAX||(memcmp(r,"GET ",MIN(c->rqn,4u))&&memcmp(r,"POST ",MIN(c->rqn,5u)))){c->close=true;text(c,400,"Anfrage nicht verstanden.");}return;}
    u32 hl=e+4-r;char b[24];u64 len=0;e[2]=0;                                // Kopf endet nach der letzten Zeile
    bool bad=header(r,"transfer-encoding",b,24);
    if(header(r,"content-length",b,24))for(char*p=b;*p;p++){if(*p<'0'||*p>'9'||len>1ul<<50){bad=true;break;}len=len*10+*p-'0';}
    if(!c->tls){                                                           // unverschlüsselt gibt es nur den Verweis auf HTTPS
      char ho[100],lx[140];if(!header(r,"host",ho,64)||!ho[0])ip_str(host_ip,ho);
      char*w=ho;if(*w=='['){w++;while(hexv(*w)>=0||*w==':')w++;if(*w==']'){w++;*w=0;}else ho[0]=0;}else
      for(char*p=ho;*p;p++)if(!((*p>='0'&&*p<='9')||(lo(*p)>='a'&&lo(*p)<='z')||*p=='.'||*p=='-')){*p=0;break;}
      snprintf(lx,sizeof lx,"Location: https://%s/\r\n",ho);c->close=true;c->rqn=0;answer(c,308,"text/plain",lx,"",0);return;}
    bool post=!memcmp(r,"POST ",5);if(!post&&memcmp(r,"GET ",4))bad=true;
    char tg[256];u32 i=0;char*p=r+(post?5:4);while(*p>32&&*p!='\r'&&i<255)tg[i++]=*p++;tg[i]=0;if(*p!=' '||(!post&&len))bad=true;
    if(bad){c->close=true;text(c,400,"Anfrage nicht verstanden.");return;}
    char*q=strstr(tg,"?");if(q)*q++=0;else q=tg+i;
    if(post&&!strcmp(tg,"/api/iso")){
      int s=session(r);if(s<0||!header(r,"x-kernvisor",b,24)){c->close=true;text(c,401,"Bitte melde dich an.");return;}
      if(role(s)<R_ADMIN){c->close=true;text(c,403,"Dafür reichen die Rechte deines Kontos nicht aus.");return;}
      if(!up.c){arg(q,"name",upname,40);for(char*p=upname;*p;p++)if(!((*p>='0'&&*p<='9')||(lo(*p)>='a'&&lo(*p)<='z')||*p=='.'||*p=='-'))*p='_';}
      up_begin(c,len);if(!c->upl)return;
      u32 k=c->rqn-hl;if(k>len)k=len;static u8 t[RQMAX];memcpy(t,c->rq+hl,k);c->rqn=0;if(k)up_data(c,t,k);return;}
    if(post&&!strcmp(tg,"/api/import")){
      int s=session(r);if(s<0||!header(r,"x-kernvisor",b,24)){c->close=true;text(c,401,"Bitte melde dich an.");return;}
      if(role(s)<R_ADMIN){c->close=true;text(c,403,"Dafür reichen die Rechte deines Kontos nicht aus.");return;}
      char nm[20];const char*e=!arg(q,"name",nm,20)||!okname(nm)?"Der Name darf Buchstaben, Ziffern, - und _ enthalten.":len<536?"Diese Datei ist weder eine KernVisor-Sicherung noch eine OVA.":bk_import(nm,false);u32 dv=numarg(q,"dev",0);if(!e)bk_dev(dv==1?FW_VIRTIO:dv==2?FW_COMPAT:dv==3?FW_AHCI:0);if(e){c->close=true;text(c,409,e);return;}
      imc=c;c->upl=len;u32 k=c->rqn-hl;if(k>len)k=len;static u8 t2[RQMAX];memcpy(t2,c->rq+hl,k);c->rqn=0;if(k)im_data(c,t2,k);return;}
    if(len>4096){c->close=true;text(c,413,"Die Anfrage ist zu groß.");return;}
    if(c->rqn<hl+len){e[2]='\r';return;}
    static u8 body[4097];memcpy(body,c->rq+hl,len);body[len]=0;
    if(header(r,"connection",b,24)&&!strcmp(b,"close"))c->close=true;
    static char hd[RQMAX+1];memcpy(hd,r,hl-1);u32 rest=c->rqn-hl-len;memmove(c->rq,c->rq+hl+len,rest);c->rqn=rest;
    route(c,post,tg,q,hd,body,len);}}
void web_data(struct conn*c,const u8*d,u32 n){if(c==exc&&bk_live()){bk_go();return;}
  if(c->close)return;
  if(c->upl){u32 k=MIN((u64)n,c->upl);if(imc==c)im_data(c,d,k);else up_data(c,d,k);d+=k;n-=k;if(!n||c->close)return;}
  if(n&&c->rqn+n<=RQMAX){memcpy(c->rq+c->rqn,d,n);c->rqn+=n;}
  next(c);}
