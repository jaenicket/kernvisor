// Uhr des Hosts: Weltzeit aus der Uhr des Rechners oder von einem Zeitserver (SNTP), dazu Zeitzone und Sommerzeit
#include "kv.h"
#define g16(p) __builtin_bswap16(*(const u16*)(p))
#define g32(p) __builtin_bswap32(*(const u32*)(p))
static bool synced;static u64 utc0,at0;            // Weltzeit in Mikrosekunden zum Zeitpunkt at0
u32 clock_sec(void){static u32 b;static u64 at;u64 n=now_us();if(synced)return (utc0+n-at0)/1000000;if(!b||n-at>60000000){b=rtc_sec();at=n;}return b+(n-at)/1000000;}
// ---- Zeitzone
static u32 sunday(u32 day){return day-(day+4)%7;}   // letzter Sonntag bis zu diesem Tag, der 1. Januar 1970 war ein Donnerstag
static i32 zone(const struct timecfg*c,u32 utc){
  i32 o=c->off*60;if(!c->dst)return o;u32 y=1970+utc/31556952;if(day_no(y+1,1,1)<=utc/86400)y++;else if(day_no(y,1,1)>utc/86400)y--;
  u32 a,e;if(c->dst==DST_EU){a=sunday(day_no(y,3,31))*86400+3600;e=sunday(day_no(y,10,31))*86400+3600;}
  else{a=sunday(day_no(y,3,14))*86400+7200-o;e=sunday(day_no(y,11,7))*86400+3600-o;}
  return utc>=a&&utc<e?o+3600:o;}
u32 clock_local(u32 utc){return utc+zone(&store.time,utc);}
int log_stamp(char o[24]){                          // Ortszeit als "[TT.MM.JJJJ HH:MM:SS] " – gleiche Rechnung wie die Snapshot-Liste
  u32 s=clock_local(clock_sec()),tod=s%86400,z=s/86400+719468,e=z/146097,p=z%146097,
      y=(p-p/1460+p/36524-p/146096)/365,d=p-(365*y+y/4-y/100),w=(5*d+2)/153,mo=w<10?w+3:w-9;
  return snprintf(o,24,"[%02u.%02u.%04u %02u:%02u:%02u] ",d-(153*w+2)/5+1,mo,y+e*400+(mo<3),tod/3600,tod/60%60,tod%60);}
u32 clock_utc(u32 local){u32 o=store.time.off*60,s=local-o-3600;return zone(&store.time,s)==(i32)o+3600?s:local-o;}      // die doppelte Stunde im Herbst zählt beim ersten Mal
// ---- Abgleich
static u8 srv[16],to[16],nonce[8];static u32 port,pause;static bool have,named,isdns,q6;static int tries,way;static u64 nx,sent,okat;static const char*said;      // way: so viele Wege der Namensauflösung sind schon versucht
static void again(u64 t){have=false;way=tries=0;pause=pause?MIN(pause*2,1024u):64;nx=t+pause*1000000ul;}
static bool wait(u64 t){if(++tries>7)return false;nx=t+2000000;return true;}                                  // Nach dem Start kommen Adressen und Router erst nach und nach
static bool more(void){u8 a[16];bool v;return named&&net_ask(way+1,a,&v);}
static void fail(u64 t,const char*e){port=0;if(more()){way++;have=false;tries=0;nx=t;return;}               // anderer Server oder IPv6 statt IPv4
  if(e!=said)kprintf("Uhr: Abgleich mit %s: %s\n",store.time.srv,e);said=e;again(t);}
void clock_restart(void){have=named=false;way=tries=0;pause=0;nx=0;said=0;port=0;}
static u32 query(u8*b){                            // DNS-Anfrage nach der IPv4- oder IPv6-Adresse
  memset(b,0,12);memcpy(b,nonce,2);b[2]=1;b[5]=1;u8*p=b+12,*l=p++;for(const char*s=store.time.srv;;s++){if(*s&&*s!='.'){*p++=*s;continue;}*l=p-l-1;if(!*s)break;l=p++;}
  *p++=0;*p++=0;*p++=q6?28:1;*p++=0;*p++=1;return p-b;}
void clock_tick(u64 t){struct timecfg*c=&store.time;u8 mac[6];
  if(!c->on||t<nx)return;
  if(!have&&net_num(c->srv,srv)){have=true;named=false;}isdns=!have;
  if(isdns){named=true;if(!net_ask(way,to,&q6)){char a[46];if(!host_ip&&!ip6_get(0,a))nx=t+500000;else if(!wait(t))fail(t,"Es ist kein DNS-Server bekannt.");return;}}
  else{memcpy(to,srv,16);if(!net_from(to)){if(!wait(t))fail(t,"Der Host hat dafür keine passende eigene Adresse.");return;}}
  int r=net_route(to,mac);if(!r){nx=t+50000;return;}if(r==-1){if(!wait(t))fail(t,"Es ist kein Router eingetragen.");return;}if(r<0){fail(t,"Der Router antwortet nicht.");return;}
  if(++tries>(more()?2:5)){fail(t,isdns?"Der Name lässt sich nicht auflösen.":"Der Zeitserver antwortet nicht.");return;}
  nx=t+2000000;u8 b[80];u32 n=48;rnd_bytes(nonce,8);u16 x;rnd_bytes(&x,2);port=49152+x%16384;if(isdns)n=query(b);else{memset(b,0,48);b[0]=0x23;memcpy(b+40,nonce,8);}
  sent=now_us();net_udp(mac,to,port,isdns?53:123,b,n);}
static void set(u64 us){u64 t=now_us();i32 d=(i32)((u32)(us/1000000)-clock_sec());bool first=!synced;synced=true;utc0=us;at0=okat=t;
  i32 r=(i32)((u32)(us/1000000)-rtc_sec());if(r>=2||r<=-2)rtc_set(us/1000000);
  if(first||d>=2||d<=-2)kprintf("Uhr: mit %s abgeglichen, Abweichung %d s\n",store.time.srv,d);
  said=0;pause=0;way=tries=0;have=false;nx=t+1024000000ul;}
static u64 stamp(const u8*b){return (u64)(g32(b)-2208988800u)*1000000+((u64)g32(b+4)*1000000>>32);}      // NTP zählt ab 1900, der Überlauf 2036 rechnet sich dabei heraus
void clock_udp(const u8*from,u16 sp,u16 dp,const u8*b,u32 n){u64 t=now_us();
  if(!port||dp!=port||!store.time.on)return;
  if(isdns){if(memcmp(from,to,16)||sp!=53||n<12||memcmp(b,nonce,2)||!(b[2]&0x80))return;
    if(b[3]&15){fail(t,"Der Name lässt sich nicht auflösen.");return;}
    u32 o=12,q=g16(b+4),a=g16(b+6);
    for(u32 k=0;k<q+a;k++){while(o<n&&b[o]&&b[o]<0xC0)o+=b[o]+1;if(o>=n)return;o+=b[o]?2:1;if(k<q){o+=4;continue;}
      if(o+10>n)return;u32 l=g16(b+o+8);if(o+10+l>n)return;if(g16(b+o)==(q6?28:1)&&g16(b+o+2)==1&&l==(q6?16u:4u)){const u8*x=b+o+10;if(q6)memcpy(srv,x,16);else{memset(srv,0,10);srv[10]=srv[11]=0xFF;memcpy(srv+12,x,4);}
        if(!net_from(srv)){fail(t,"Der Name lässt sich nicht auflösen.");return;}port=0;have=true;tries=0;nx=0;return;}o+=10+l;}
    fail(t,"Der Name lässt sich nicht auflösen.");return;}
  if(memcmp(from,to,16)||sp!=123||n<48||memcmp(b+24,nonce,8)||(b[0]&7)!=4)return;
  if(b[0]>>6==3||!b[1]||b[1]>15){fail(t,"Der Zeitserver ist gerade selbst nicht abgeglichen.");return;}
  u64 r=stamp(b+32),s=stamp(b+40),trip=t-sent;if(s/1000000<BUILD_DAY*86400ul||s<r){fail(t,"Der Zeitserver liefert eine unbrauchbare Zeit.");return;}
  port=0;set(s+(trip>s-r?trip-(s-r):0)/2);}
i32 clock_age(void){return synced?(i32)((now_us()-okat)/1000000):-1;}
const char*clock_setup(i32 off,u32 dst,bool on,const char*name){struct timecfg o=store.time,*c=&store.time;
  if(off<-720||off>840||dst>DST_US)return "Bitte eine Zeitzone wählen.";u32 l=0,n=strlen(name);if(n>=sizeof c->srv)return "Der Name des Zeitservers ist zu lang.";
  u8 a[16];if(net_num(name,a))l=1;else for(u32 i=0;i<n;i++){char k=name[i];if(k=='.'){if(!l)return "Bitte den Namen oder die IP-Adresse eines Zeitservers eingeben.";l=0;}else if((k>='a'&&k<='z')||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||k=='-')l++;else l=99;if(l>63)return "Bitte den Namen oder die IP-Adresse eines Zeitservers eingeben.";}
  if(on&&!l)return "Bitte den Namen oder die IP-Adresse eines Zeitservers eingeben.";
  memset(c,0,sizeof*c);c->off=off;c->dst=dst;c->on=on;strlcpy(c->srv,name,sizeof c->srv);if(!store_save()){*c=o;return "Speichern fehlgeschlagen.";}clock_restart();return 0;}
