// Verbindungen des Webservers, gemeinsam für net.c und web.c
#pragma once
#include "kv.h"
#define CBUF (1u<<20)
#define RQMAX 8192
#define TXB 65536u                             // Sendepuffer, Zweierpotenz
struct tls;
struct conn{
  u8 st;u8 mac[6];bool v6;u8 ip[16],la[16];u16 port,lport;struct tls*tls;          // ip, la: Adresse der Gegenstelle und eigene, bei IPv4 vier Bytes. tls: nur bei Verbindungen auf Port 443
  u32 una,nxt,mx,rn;u32 wnd,cwnd,mss;u64 timer,last;int tries,dup;bool finin,finout,eof;u8*tx;u32 txe;   // tx: Ring mit unbestätigten und wartenden Bytes bis txe
  // Antwort: Kopf und Inhalt, bis alles bestätigt ist
  bool act,close;u32 ro,hl,bl;char hdr[768];const u8*body;u8*buf;
  // Anfrage
  u32 rqn;u8 rq[RQMAX+1];u64 upl;
  u8 cl;                                       // eigene Verbindung zu einem anderen Host, Daten gehen an move.c (1) oder nas.c (2)
  bool more,want;                              // more: nach body folgt noch etwas, want: Nachschub mit web_more holen
};
void web_data(struct conn*,const u8*,u32);   // neue Daten (n=0: Antwort ist zugestellt, nächste Anfrage prüfen)
void web_closed(struct conn*);
void web_more(struct conn*);                  // body neu füllen, more löschen, wenn es das letzte Stück ist
struct conn*tcp_open(const u8*to,const u8*mac,u16 port,const u8*pin); void tcp_abort(struct conn*);   // pin: Fingerabdruck des Zertifikats, 0 = nur erfragen
struct conn*tcp_dial(const u8*to,const u8*mac,u16 port); void nas_data(struct conn*,const u8*,u32),nas_closed(struct conn*);   // tcp_dial: unverschlüsselt, von einem Port unter 1024
void mv_data(struct conn*,const u8*,u32); void mv_closed(struct conn*); void ip_str(u32,char*);
void tcp_reply(struct conn*);                // hdr/body sind gefüllt, senden
void conn_ip(struct conn*,char o[46]);
// Zwischen net.c und ip6.c
static inline u16 g16(const void*p){return __builtin_bswap16(*(const u16*)p);}static inline u32 g32(const void*p){return __builtin_bswap32(*(const u32*)p);}
static inline void p16(void*p,u16 x){*(u16*)p=__builtin_bswap16(x);}static inline void p32(void*p,u32 x){*(u32*)p=__builtin_bswap32(x);}
extern u8 out[1600]; u32 sum(const u8*,u32 n,u32 s); u16 fold(u32); void host_tx(const u8*f,u32 n);
void tcp_in(const u8*mac,bool v6,const u8*src,const u8*dst,const u8*t,u32 n); void tcp_big(const u8*peer,const u8*me,const u8*t,u32 mss);
void ip6_restart(int mode); void ip6_in(const u8*f,u32 n); void ip6_tick(u64); void ip6_tcp(const u8*mac,const u8*src,const u8*dst,u32 n); u32 ip6_mss(void); bool ip6_usable(const u8*); bool ip6_local(const u8*); const u8*ip6_src(const u8*to); int ip6_hop(const u8*to,u8*hop); void ip6_deaf(const u8*hop); void ip6_ask(const u8*hop); void ip6_udp(const u8*mac,const u8*to,u32 n); bool ip6_dns(int k,u8*a); bool ip6_mine(const u8*);
void nb_heard(const u8*a,const u8*mac); static inline void map4(u8*o,u32 ip){memset(o,0,10);o[10]=o[11]=0xFF;p32(o+12,ip);} static inline bool is4(const u8*a){static const u8 z[12]={[10]=0xFF,0xFF};return !memcmp(a,z,12);}
// tls.c: schmale Hülle um BearSSL
u32 tls_size(void); void tls_start(struct tls*); void tls_client(struct tls*,const u8*pin); bool tls_peer(struct tls*,u8 fp[32]); void tls_cert(u32 ip);
enum{TL_SENDREC=1,TL_RECVREC=2,TL_SENDAPP=4,TL_RECVAPP=8,TL_CLOSED=16};
int tls_state(struct tls*); u8 *tls_buf(struct tls*,int what,u32*n); void tls_ack(struct tls*,int what,u32 n); void tls_flush(struct tls*); void tls_close(struct tls*);
