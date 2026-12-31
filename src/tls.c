// TLS für den Webserver: BearSSL, eigener Schlüssel und selbst ausgestelltes Zertifikat
#include "bearssl.h"                              // zuerst, sonst trifft <string.h> auf die Namen des Kernels
#include "net.h"
struct peer{const br_x509_class*vt;br_sha256_context h;u32 cert,n;bool ok,pinned;u8 pin[32],fp[32],der[1024];br_x509_decoder_context dec;};      // Zertifikat der Gegenstelle bei eigenen Verbindungen
struct tls{union{br_ssl_server_context sc;br_ssl_client_context cc;};u8 io[BR_SSL_BUFSIZE_BIDI];struct peer p;};
u8 cert_fp[32];bool cert_ok;
static u8 der[600];static u32 derl;static br_x509_certificate chain;static br_ec_private_key sk;
static br_ssl_session_cache_lru lru;static u8 lrub[8192];

// ---- Datum aus der Rechneruhr
static u8 cm(u8 r){outb(0x70,r);return inb(0x71);}
u32 day_no(u32 y,u32 m,u32 d){if(m<3){y--;m+=12;}return 365*y+y/4-y/100+y/400+(153*(m-3)+2)/5+d-1-719468;}
static void date(u32 z,char o[14]){               // als UTCTime: JJMMTT000000Z
  z+=719468;u32 e=z/146097,q=z-e*146097,y=(q-q/1460+q/36524-q/146096)/365,d=q-(365*y+y/4-y/100),m=(5*d+2)/153,dd=d-(153*m+2)/5+1;y+=e*400;m=m<10?m+3:m-9;if(m<3)y++;
  snprintf(o,14,"%02u%02u%02u000000Z",y%100,m,dd);}
u32 rtc_day(void){
  u8 a[4],b[4];int n=0;do{WAIT(!(cm(10)&0x80),20);for(int i=0;i<3;i++)a[i]=cm(7+i);for(int i=0;i<3;i++)b[i]=cm(7+i);}while(memcmp(a,b,3)&&++n<5);
  if(!(cm(11)&4))for(int i=0;i<3;i++)a[i]=(a[i]>>4)*10+(a[i]&15);
  if(a[1]<1||a[1]>12||a[0]<1||a[0]>31||a[2]>99)return BUILD_DAY;return MAX(day_no(2000+a[2],a[1],a[0]),BUILD_DAY);}
u32 rtc_sec(void){u8 a[3],b[3];int n=0;u32 day,d2=rtc_day();do{day=d2;n=0;do{WAIT(!(cm(10)&0x80),20);for(int i=0;i<3;i++)a[i]=cm(i*2);for(int i=0;i<3;i++)b[i]=cm(i*2);}while(memcmp(a,b,3)&&++n<5);d2=rtc_day();}while(d2!=day);        // um Mitternacht gehören Tag und Uhrzeit sonst nicht zusammen
  bool pm=a[2]&0x80;a[2]&=0x7F;if(!(cm(11)&4))for(int i=0;i<3;i++)a[i]=(a[i]>>4)*10+(a[i]&15);if(!(cm(11)&2))a[2]=a[2]%12+(pm?12:0);return day*86400+a[2]*3600+a[1]*60+a[0];}
static void cs_(u8 i,u8 x){outb(0x70,i);outb(0x71,x);}
void rtc_set(u32 utc){char d[14];date(utc/86400,d);u8 b=cm(11),x[6]={utc%60,utc/60%60,utc/3600%24};for(int i=0;i<3;i++)x[5-i]=(d[i*2]-'0')*10+d[i*2+1]-'0';
  bool pm=!(b&2)&&x[2]>=12;if(!(b&2)){x[2]%=12;if(!x[2])x[2]=12;}if(!(b&4))for(int i=0;i<6;i++)x[i]=x[i]/10<<4|x[i]%10;if(pm)x[2]|=0x80;
  static const u8 at[6]={0,2,4,7,8,9};cs_(11,b|0x80);for(int i=0;i<6;i++)cs_(at[i],x[i]);cs_(6,(utc/86400+4)%7+1);cs_(11,b&0x7F);}

// ---- DER von hinten nach vorn schreiben: Längen sind dann schon bekannt
struct w{u8 b[600];u32 p;};
static void raw(struct w*w,const void*d,u32 n){if(n>w->p)panic("Zertifikat zu groß");w->p-=n;memcpy(w->b+w->p,d,n);}
static void by(struct w*w,u8 x){raw(w,&x,1);}
static void head(struct w*w,u8 tag,u32 end){u32 n=end-w->p;if(n>255){by(w,n);by(w,n>>8);by(w,0x82);}else{by(w,n);if(n>127)by(w,0x81);}by(w,tag);}
static const u8 O_SIG[]={0x30,0x0A,6,8,0x2A,0x86,0x48,0xCE,0x3D,4,3,2},O_KEY[]={0x30,0x13,6,7,0x2A,0x86,0x48,0xCE,0x3D,2,1,6,8,0x2A,0x86,0x48,0xCE,0x3D,3,1,7},
  NAME[]={0x30,0x14,0x31,0x12,0x30,0x10,6,3,0x55,4,3,0x0C,9,'K','e','r','n','V','i','s','o','r'},
  EXT[]={0x30,0x0C,6,3,0x55,0x1D,0x13,1,1,0xFF,4,2,0x30,0,                    // keine Zertifizierungsstelle
         0x30,0x0E,6,3,0x55,0x1D,0x0F,1,1,0xFF,4,4,3,2,7,0x80,                 // nur Signaturen
         0x30,0x13,6,3,0x55,0x1D,0x25,4,0x0C,0x30,0x0A,6,8,0x2B,6,1,5,5,7,3,1}; // nur Webserver
#define LIFE 800u                                 // Browser akzeptieren höchstens 825 Tage
void tls_cert(u32 ip){                            // gleicher Schlüssel, Tag und Adresse ergeben stets dasselbe Zertifikat
  struct netcfg*n=&store.net;const br_ec_impl*ec=&br_ec_p256_m31;static u8 z[32];bool save=false;u32 t=rtc_day();cert_ok=false;
  if(!memcmp(n->key,z,32)){br_hmac_drbg_context r;u8 seed[48];rnd_bytes(seed,48);br_hmac_drbg_init(&r,&br_sha256_vtable,seed,48);memset(seed,0,48);
    if(br_ec_keygen(&r.vtable,ec,&sk,n->key,BR_EC_secp256r1)!=32)panic("Schlüssel konnte nicht erzeugt werden");n->certday=0;save=true;kprintf("Web: neuer Schlüssel für HTTPS erzeugt\n");}
  if(n->certip!=ip||!n->certday||t+30>n->certday+LIFE){n->certday=t;n->certip=ip;save=true;kprintf("Web: neues Zertifikat ausgestellt\n");}
  if(save&&!store_save())kprintf("Web: Zertifikat konnte nicht gespeichert werden\n");
  sk.curve=BR_EC_secp256r1;sk.x=n->key;sk.xlen=32;
  br_ec_public_key pk;u8 kb[BR_EC_KBUF_PUB_MAX_SIZE];if(br_ec_compute_pub(ec,&pk,kb,&sk)!=65){kprintf("Web: Schlüssel ist beschädigt\n");return;}
  static struct w w;w.p=sizeof w.b;u32 e0=w.p,e,f;u8 s[32],sr[40],ipb[4]={ip>>24,ip>>16,ip>>8,ip};
  raw(&w,EXT,sizeof EXT);e=w.p;                                               // Erweiterungen, vorn die Adresse
  raw(&w,ipb,4);by(&w,4);by(&w,0x87);head(&w,0x30,e);head(&w,4,e);raw(&w,"\x06\x03\x55\x1D\x11",5);head(&w,0x30,e);head(&w,0x30,e0);head(&w,0xA3,e0);
  e=w.p;raw(&w,pk.q,65);by(&w,0);head(&w,3,e);raw(&w,O_KEY,sizeof O_KEY);head(&w,0x30,e);
  raw(&w,NAME,sizeof NAME);f=w.p;char d[14];date(n->certday+LIFE,d);raw(&w,d,13);by(&w,13);by(&w,0x17);date(n->certday-1,d);raw(&w,d,13);by(&w,13);by(&w,0x17);head(&w,0x30,f);
  raw(&w,NAME,sizeof NAME);raw(&w,O_SIG,sizeof O_SIG);
  memcpy(sr,pk.q+1,32);memcpy(sr+32,&n->certday,4);memcpy(sr+36,&ip,4);sha256(sr,40,s);s[0]=(s[0]&0x7F)|0x40;raw(&w,s,16);by(&w,16);by(&w,2);
  raw(&w,"\xA0\x03\x02\x01\x02",5);head(&w,0x30,e0);
  u32 tl=e0-w.p;u8 sig[80],hash[32];sha256(w.b+w.p,tl,hash);u32 sl=br_ecdsa_i31_sign_asn1(ec,&br_sha256_vtable,hash,&sk,sig);if(!sl)return;
  static struct w o;o.p=sizeof o.b;raw(&o,sig,sl);by(&o,0);head(&o,3,sizeof o.b);raw(&o,O_SIG,sizeof O_SIG);raw(&o,w.b+w.p,tl);head(&o,0x30,sizeof o.b);
  derl=sizeof o.b-o.p;memcpy(der,o.b+o.p,derl);chain.data=der;chain.data_len=derl;sha256(der,derl,cert_fp);
  br_ssl_session_cache_lru_init(&lru,lrub,sizeof lrub);cert_ok=true;}

// ---- Verbindungen: nur TLS 1.2 mit Forward Secrecy
u32 tls_size(void){return sizeof(struct tls);}
void tls_start(struct tls*t){
  static const u16 su[]={BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256};
  br_ssl_server_context*c=&t->sc;br_ssl_server_zero(c);t->p.ok=false;br_ssl_engine_set_versions(&c->eng,BR_TLS12,BR_TLS12);
  br_ssl_engine_set_suites(&c->eng,su,2);br_ssl_engine_set_ec(&c->eng,&br_ec_all_m31);
  br_ssl_server_set_single_ec(c,&chain,1,&sk,BR_KEYTYPE_SIGN,0,&br_ec_p256_m31,br_ecdsa_i31_sign_asn1);
  br_ssl_engine_set_hash(&c->eng,br_sha256_ID,&br_sha256_vtable);br_ssl_engine_set_prf_sha256(&c->eng,&br_tls12_sha256_prf);
  br_ssl_engine_set_default_aes_gcm(&c->eng);br_ssl_engine_set_default_chapol(&c->eng);
  br_ssl_engine_add_flags(&c->eng,BR_OPT_NO_RENEGOTIATION);br_ssl_server_set_cache(c,&lru.vtable);
  br_ssl_engine_set_buffer(&c->eng,t->io,sizeof t->io,1);u8 e[32];rnd_bytes(e,32);br_ssl_engine_inject_entropy(&c->eng,e,32);br_ssl_server_reset(c);}
int tls_state(struct tls*t){
  _Static_assert(BR_SSL_CLOSED==1&&BR_SSL_SENDREC==2&&BR_SSL_RECVREC==4&&BR_SSL_SENDAPP==8&&BR_SSL_RECVAPP==16,"BearSSL");
  u32 s=br_ssl_engine_current_state(&t->sc.eng);return s&1?TL_CLOSED:s>>1;}
u8*tls_buf(struct tls*t,int w,u32*n){br_ssl_engine_context*e=&t->sc.eng;size_t l=0;
  u8*p=w==TL_SENDREC?br_ssl_engine_sendrec_buf(e,&l):w==TL_RECVREC?br_ssl_engine_recvrec_buf(e,&l):w==TL_SENDAPP?br_ssl_engine_sendapp_buf(e,&l):br_ssl_engine_recvapp_buf(e,&l);*n=p?l:0;return p;}
void tls_ack(struct tls*t,int w,u32 n){br_ssl_engine_context*e=&t->sc.eng;
  if(w==TL_SENDREC)br_ssl_engine_sendrec_ack(e,n);else if(w==TL_RECVREC)br_ssl_engine_recvrec_ack(e,n);else if(w==TL_SENDAPP)br_ssl_engine_sendapp_ack(e,n);else br_ssl_engine_recvapp_ack(e,n);}
void tls_flush(struct tls*t){br_ssl_engine_flush(&t->sc.eng,0);}
void tls_close(struct tls*t){br_ssl_engine_close(&t->sc.eng);}
// ---- Eigene Verbindungen zu einem anderen Host. Statt einer Zertifizierungsstelle zählt der Fingerabdruck, den die Person bestätigt hat
#define P struct peer*p=(struct peer*)x
static void p_chain(const br_x509_class**x,const char*name){P;p->cert=0;p->ok=false;}
static void p_start(const br_x509_class**x,uint32_t l){P;p->n=0;if(p->cert++)return;br_sha256_init(&p->h);if(l>sizeof p->der)p->n=~0u;}
static void p_app(const br_x509_class**x,const unsigned char*b,size_t n){P;if(p->cert!=1||p->n>sizeof p->der||n>sizeof p->der-p->n){if(p->cert==1)p->n=~0u;return;}br_sha256_update(&p->h,b,n);memcpy(p->der+p->n,b,n);p->n+=n;if(p->cert==1)p->ok=true;}
static void p_end(const br_x509_class**x){P;if(p->cert!=1||p->n>sizeof p->der||!p->ok){p->ok=p->ok&&p->cert>1;return;}br_sha256_out(&p->h,p->fp);br_x509_decoder_init(&p->dec,0,0);br_x509_decoder_push(&p->dec,p->der,p->n);}
static unsigned p_done(const br_x509_class**x){P;return p->ok&&p->pinned&&equal_ct(p->fp,p->pin,32)&&br_x509_decoder_get_pkey(&p->dec)?0:BR_ERR_X509_NOT_TRUSTED;}
static const br_x509_pkey*p_key(const br_x509_class*const*x,unsigned*u){const struct peer*p=(const struct peer*)x;if(u)*u=BR_KEYTYPE_KEYX|BR_KEYTYPE_SIGN;return br_x509_decoder_get_pkey((br_x509_decoder_context*)&p->dec);}
static const br_x509_class pvt={sizeof(struct peer),p_chain,p_start,p_app,p_end,p_done,p_key};
void tls_client(struct tls*t,const u8*pin){
  static const u16 su[]={BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256};
  memset(&t->p,0,sizeof t->p);t->p.vt=&pvt;if(pin){t->p.pinned=true;memcpy(t->p.pin,pin,32);}
  br_ssl_client_context*c=&t->cc;br_ssl_client_zero(c);br_ssl_engine_set_versions(&c->eng,BR_TLS12,BR_TLS12);
  br_ssl_engine_set_suites(&c->eng,su,2);br_ssl_engine_set_ec(&c->eng,&br_ec_all_m31);br_ssl_engine_set_ecdsa(&c->eng,br_ecdsa_i31_vrfy_asn1);
  br_ssl_engine_set_hash(&c->eng,br_sha256_ID,&br_sha256_vtable);br_ssl_engine_set_prf_sha256(&c->eng,&br_tls12_sha256_prf);
  br_ssl_engine_set_default_aes_gcm(&c->eng);br_ssl_engine_set_default_chapol(&c->eng);br_ssl_engine_add_flags(&c->eng,BR_OPT_NO_RENEGOTIATION);
  br_ssl_engine_set_x509(&c->eng,&t->p.vt);br_ssl_engine_set_buffer(&c->eng,t->io,sizeof t->io,1);u8 e[32];rnd_bytes(e,32);br_ssl_engine_inject_entropy(&c->eng,e,32);br_ssl_client_reset(c,0,0);}
bool tls_peer(struct tls*t,u8 fp[32]){if(!t->p.ok)return false;memcpy(fp,t->p.fp,32);return true;}
