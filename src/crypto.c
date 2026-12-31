// SHA-256, HMAC, PBKDF2 und Zufallszahlen für Passwort und Sitzungen
#include "kv.h"
#define R(x,n) ((x)>>(n)|(x)<<(32-(n)))
static const u32 K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static const u32 H0[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
static void block(u32 h[8],const u8*p){
  u32 w[64],s[8];for(int i=0;i<16;i++)w[i]=__builtin_bswap32(*(u32*)(p+i*4));
  for(int i=16;i<64;i++)w[i]=w[i-16]+w[i-7]+(R(w[i-15],7)^R(w[i-15],18)^w[i-15]>>3)+(R(w[i-2],17)^R(w[i-2],19)^w[i-2]>>10);
  memcpy(s,h,32);
  for(int i=0;i<64;i++){
    u32 a=s[7]+(R(s[4],6)^R(s[4],11)^R(s[4],25))+((s[4]&s[5])^(~s[4]&s[6]))+K[i]+w[i],b=(R(s[0],2)^R(s[0],13)^R(s[0],22))+((s[0]&s[1])^(s[0]&s[2])^(s[1]&s[2]));
    s[7]=s[6];s[6]=s[5];s[5]=s[4];s[4]=s[3]+a;s[3]=s[2];s[2]=s[1];s[1]=s[0];s[0]=a+b;}
  for(int i=0;i<8;i++)h[i]+=s[i];}
static void finish(u32 h[8],const u8*p,u64 n,u64 total,u8 out[32]){       // p,n: Rest nach vollen Blöcken
  u8 b[128]={0};while(n>=64){block(h,p);p+=64;n-=64;}
  memcpy(b,p,n);b[n]=0x80;int l=n<56?64:128;*(u64*)(b+l-8)=__builtin_bswap64(total*8);block(h,b);if(l==128)block(h,b+64);
  for(int i=0;i<8;i++)((u32*)out)[i]=__builtin_bswap32(h[i]);}
void sha256(const void*d,u64 n,u8 out[32]){u32 h[8];memcpy(h,H0,32);finish(h,d,n,n,out);}
void pbkdf2(const char*pw,const u8 salt[16],u32 iter,u8 out[32]){          // ein Ausgabeblock genügt
  u8 k[64]={0},x[64];size_t n=strlen(pw);if(n>64)sha256(pw,n,k);else memcpy(k,pw,n);
  u32 hi[8],ho[8],h[8];memcpy(hi,H0,32);memcpy(ho,H0,32);
  for(int i=0;i<64;i++)x[i]=k[i]^0x36;block(hi,x);for(int i=0;i<64;i++)x[i]=k[i]^0x5C;block(ho,x);
  u8 m[32],s[20]={0};memcpy(s,salt,16);s[19]=1;memset(out,0,32);
  for(u32 i=0;i<iter;i++){
    memcpy(h,hi,32);if(i)finish(h,m,32,96,m);else finish(h,s,20,84,m);
    memcpy(h,ho,32);finish(h,m,32,96,m);
    for(int j=0;j<32;j++)out[j]^=m[j];}}
bool equal_ct(const void*a,const void*b,u32 n){const u8*x=a,*y=b;u8 d=0;while(n--)d|=*x++^*y++;return !d;}   // ohne Zeitunterschied
// Zufallsvorrat: Zeitpunkte von Paketen und Tastendrücken, dazu RDRAND, falls vorhanden
static u8 pool[64];
void rnd_stir(u64 x){*(u64*)(pool+32)^=x;*(u64*)(pool+40)+=rdtsc();sha256(pool,64,pool);}
void rnd_bytes(void*o,u32 n){u8*p=o;while(n){u8 t[32];rnd_stir(rnd64());sha256(pool,48,t);u32 k=MIN(n,32u);memcpy(p,t,k);p+=k;n-=k;}rnd_stir(1);}
