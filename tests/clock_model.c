// Vergleicht Zeitzone und Sommerzeit aus clock.c mit der Zeitzonendatenbank.   Aufruf: clock_model.py
#include "kv.h"
#undef strlcpy
#undef snprintf
extern int printf(const char*,...);extern int atoi(const char*);
struct super store;u32 host_ip;u64 now_us(void){return 0;}u32 rtc_sec(void){return 0;}void rtc_set(u32 t){}void kprintf(const char*f,...){}void rnd_bytes(void*p,u32 n){}bool store_save(void){return true;}
u32 net_dns(void){return 0;}u32 net_hop(u32 t){return 0;}void net_arp(u32 i){}void net_udp(const u8*mac,const u8*to,u16 sp,u16 dp,const void*b,u32 n){}bool net_num(const char*s,u8*a){return false;}
bool net_from(const u8*to){return false;}int net_route(const u8*to,u8 mac[6]){return -1;}bool net_ask(int k,u8*srv,bool*v6){return false;}bool ip6_get(int k,char o[46]){return false;}
void kv_strlcpy(char*d,const char*s,size_t n){}
u32 day_no(u32 y,u32 m,u32 d){if(m<3){y--;m+=12;}return 365*y+y/4-y/100+y/400+(153*(m-3)+2)/5+d-1-719468;}
int main(int c,char**v){store.time.off=atoi(v[1]);store.time.dst=atoi(v[2]);u32 a=atoi(v[3]),e=atoi(v[4]),st=atoi(v[5]);for(u32 t=a;t<e;t+=st)printf("%d %d\n",(int)(clock_local(t)-t),(int)(clock_utc(clock_local(t))-t));return 0;}
