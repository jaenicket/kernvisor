// Protokoll an einen Server im Netz senden: jede neue Zeile als Syslog-Nachricht (RFC 3164) über UDP.
// Die Zeilen stehen in der Warteschlange aus lib.c; hier werden sie an die eingestellte Adresse geschickt.
#include "kv.h"
void syslog_tick(u64 t){
  static u64 nx;static u16 sport;
  if(!storex.logon||t<nx)return;
  u8 sip[16],mac[6];
  if(!net_num(storex.logsrv,sip)){nx=t+2000000;return;}        // keine gültige Adresse eingestellt
  if(!net_from(sip)){nx=t+1000000;return;}                      // der Host hat noch keine passende eigene Adresse
  int r=net_route(sip,mac);
  if(r==0){nx=t+50000;return;}                                   // Adresse des Ziels oder Routers wird gerade gesucht
  if(r<0){nx=t+2000000;return;}                                  // kein Weg oder keine Antwort: später erneut
  if(!sport){u16 x;rnd_bytes(&x,2);sport=49152+x%16384;}
  static const char*mon[12]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  const char*host=storex.hostname[0]?storex.hostname:"kernvisor";
  char line[560];
  for(int i=0;i<16;i++){
    if(klog_pop(line,sizeof line)<0)break;
    u32 s=clock_local(clock_sec()),tod=s%86400,z=s/86400+719468,p=z%146097,
        y=(p-p/1460+p/36524-p/146096)/365,d=p-(365*y+y/4-y/100),w=(5*d+2)/153,mo=w<10?w+3:w-9,day=d-(153*w+2)/5+1;
    char dg[700];int dl=snprintf(dg,sizeof dg,"<134>%s %2u %02u:%02u:%02u %s kernvisor: %s",
      mon[(mo-1)%12],day,tod/3600,tod/60%60,tod%60,host,line);
    if(dl>=(int)sizeof dg)dl=sizeof dg-1;
    net_udp(mac,sip,sport,storex.logport?storex.logport:514,dg,dl);
  }
  nx=t+20000;
}
