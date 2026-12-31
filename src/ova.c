// VMs im Format von VMware (und VirtualBox) austauschen: eine OVA ist ein tar-Archiv aus Beschreibung (OVF, XML), Prüfsummen und Festplatten (VMDK, streamOptimized).
// Ausgeben: Die Länge jeder Platte steht im Archiv vor ihrem Inhalt. Darum packt der Host sie zweimal, erst nur zum Messen und für die Prüfsummen, dann beim Senden.
// Einlesen: Die Datei kommt einmal der Reihe nach vorbei. Alles darin ist fremd, deshalb prüft jeder Schritt Längen, Grenzen und Prüfsummen.
#include "bearssl.h"
#include "kv.h"
#define BS 256u                                    // Sektoren je Block wie in backup.c
#define BB (BS*512)
#define GS 128u                                    // Sektoren je Stück (grain) einer VMDK, 512 Stücke je Tabelle
#define ZCAP (2*BB+1024)
struct vhead{char magic[4];u32 version,flags;u64 cap,grain,dsoff,dssize;u32 gtes;u64 rgd,gd,over;u8 dirty;char nl[4];u16 comp;u8 pad[433];}PACKED;
struct mark{u64 v;u32 size,type;u8 pad[496];}PACKED;
_Static_assert(sizeof(struct vhead)==512&&sizeof(struct mark)==512,"vmdk");
struct tarh{char name[100],mode[8],uid[8],gid[8],size[12],time[12],sum[8],type,link[100],magic[6],ver[2],un[32],gn[32],dma[8],dmi[8],pre[155],pad[12];}PACKED;
_Static_assert(sizeof(struct tarh)==512,"tar");
enum{MT_EOS,MT_GT,MT_GD,MT_FOOT};
static bool zero(const void*p,u32 n){const u64*q=p;for(u32 i=0;i<n/8;i++)if(q[i])return false;return true;}
static void hex(char*o,const u8*d,u32 n){for(u32 i=0;i<n;i++)snprintf(o+i*2,3,"%02x",d[i]);}
// ---- Ausgeben
static struct{int vm,nd,k,part;bool ready,sent;u64 size[2],data[2],total,out,t;u8 sha[2][32];br_sha256_context h;     // k: Platte, part: Teil des Archivs beim Senden
  u8 ph;u64 cap,p,pos;u32 gt[512],ngd;bool any;u32*gd;char ovf[8192],mf[512];u32 novf,nmf;}X={.vm=-1};
static u8 rb[BB] __attribute__((aligned(4096)));
static void vd_open(int k){struct vmcfg*c=dcfg(X.vm+k*MAXVM);X.k=k;X.ph=0;X.cap=c->disk_sect;X.p=X.pos=0;X.any=false;X.ngd=(X.cap+GS*512-1)/(GS*512);memset(X.gt,0,sizeof X.gt);memset(X.gd,0,X.ngd*4);}
static void vd_head(struct vhead*h,u64 gd){memset(h,0,512);memcpy(h->magic,"KDMV",4);h->version=3;h->flags=0x30001;h->cap=X.cap;h->grain=GS;h->dsoff=1;h->dssize=20;h->gtes=512;h->gd=gd;h->over=GS;memcpy(h->nl,"\n \r\n",4);h->comp=1;}
static u32 vd_mark(u8*o,u64 v,u32 type){struct mark*m=(void*)o;memset(m,0,512);m->v=v;m->type=type;return 512;}
#define VDMAX (2*(GS*512+1024)+4096)                // mehr liefert vd_step außer am Ende nicht
static i32 vd_step(u8*o){                           // nächstes Stück der VMDK (0: leerer Bereich), -1 Lesefehler, -2 Ende
  u32 n=0;
  if(X.ph==0){memset(o,0,GS*512);vd_head((void*)o,~0ul);u32 id=crc32(store.vm[X.vm].name,32)&0x7FFFFFFF;bool ide=FWK(store.vm[X.vm].fw)==FW_COMPAT;
    snprintf((char*)o+512,20*512,"# Disk DescriptorFile\nversion=1\nCID=%08x\nparentCID=ffffffff\ncreateType=\"streamOptimized\"\n\n# Extent description\nRW %lu SPARSE \"disk%d.vmdk\"\n\n# The Disk Data Base\n#DDB\n\nddb.adapterType = \"%s\"\nddb.geometry.cylinders = \"%lu\"\nddb.geometry.heads = \"%d\"\nddb.geometry.sectors = \"63\"\nddb.virtualHWVersion = \"13\"\n",
      id+X.k+1,X.cap,X.k+1,ide?"ide":"lsilogic",MIN(X.cap/((ide?16:255)*63),ide?16383ul:65535ul),ide?16:255);X.ph=1;n=GS*512;}
  else if(X.ph==1){u64 left=X.cap-X.p*BS;u32 m=MIN((u64)BS,left);if(!blk_rw(store_blk,store_lba+dcfg(X.vm+X.k*MAXVM)->disk_start+X.p*BS,m,rb,false))return -1;if(m<BS)memset(rb+m*512,0,BB-m*512);
    if(!zero(rb,BB))for(int j=0;j<2;j++){if(zero(rb+j*GS*512,GS*512))continue;u32 z=zip(rb+j*GS*512,GS*512,o+n+12,GS*512+1000);if(!z)return -1;u64 l=(X.p*2+j)*GS;memcpy(o+n,&l,8);memcpy(o+n+8,&z,4);u32 t=ALIGN_UP(12+z,512u);memset(o+n+12+z,0,t-12-z);
      X.gt[(X.p*2+j)%512]=X.pos+n/512;X.any=true;n+=t;}
    X.p++;bool end=X.p*BS>=X.cap;if(X.any&&(end||X.p%256==0)){n+=vd_mark(o+n,4,MT_GT);X.gd[(X.p-1)/256]=X.pos+n/512;memcpy(o+n,X.gt,2048);n+=2048;memset(X.gt,0,sizeof X.gt);X.any=false;}
    if(end)X.ph=2;}
  else if(X.ph==2){u32 g=ALIGN_UP(X.ngd*4,512u);n+=vd_mark(o,g/512,MT_GD);u64 at=X.pos+1;memcpy(o+n,X.gd,g);n+=g;n+=vd_mark(o+n,1,MT_FOOT);vd_head((void*)(o+n),at);n+=512;n+=vd_mark(o+n,0,MT_EOS);X.ph=3;}
  else return -2;
  X.pos+=n/512;return n;}
static void nm(char*o){strlcpy(o,store.vm[X.vm].name,20);for(;*o;o++)if(!((*o>='a'&&*o<='z')||(*o>='A'&&*o<='Z')||(*o>='0'&&*o<='9')||*o=='-'||*o=='_'))*o='_';}
static u32 a_(const char*f,...){va_list a;va_start(a,f);u32 r=vsnprintf(X.ovf+X.novf,sizeof X.ovf-X.novf,f,a);va_end(a);X.novf=MIN(X.novf+r,(u32)sizeof X.ovf-1);return r;}
static void item(const char*pre,const char*name,int id,const char*post){a_("      <Item>%s\n        <rasd:ElementName>%s</rasd:ElementName>\n        <rasd:InstanceID>%d</rasd:InstanceID>%s\n      </Item>\n",pre,name,id,post);}
static void describe(void){                         // Beschreibung und Prüfsummen, sobald die Längen feststehen
  struct vmcfg*c=&store.vm[X.vm];char n[20],t[400],h[65];nm(n);X.novf=0;int fw=FWK(c->fw);
  a_("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Envelope xmlns=\"http://schemas.dmtf.org/ovf/envelope/1\" xmlns:ovf=\"http://schemas.dmtf.org/ovf/envelope/1\" xmlns:rasd=\"http://schemas.dmtf.org/wbem/wscim/1/cim-schema/2/CIM_ResourceAllocationSettingData\" xmlns:vmw=\"http://www.vmware.com/schema/ovf\" xmlns:vssd=\"http://schemas.dmtf.org/wbem/wscim/1/cim-schema/2/CIM_VirtualSystemSettingData\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n  <References>\n");
  for(int k=0;k<X.nd;k++)a_("    <File ovf:href=\"%s-disk%d.vmdk\" ovf:id=\"file%d\" ovf:size=\"%lu\"/>\n",n,k+1,k+1,X.size[k]);
  a_("  </References>\n");
  if(X.nd){a_("  <DiskSection>\n    <Info>Virtual disk information</Info>\n");for(int k=0;k<X.nd;k++)a_("    <Disk ovf:capacity=\"%lu\" ovf:diskId=\"vmdisk%d\" ovf:fileRef=\"file%d\" ovf:format=\"http://www.vmware.com/interfaces/specifications/vmdk.html#streamOptimized\" ovf:populatedSize=\"%lu\"/>\n",dcfg(X.vm+k*MAXVM)->disk_sect*512,k+1,k+1,X.data[k]);a_("  </DiskSection>\n");}
  a_("  <NetworkSection>\n    <Info>The list of logical networks</Info>\n    <Network ovf:name=\"VM Network\">\n      <Description>The VM Network network</Description>\n    </Network>\n  </NetworkSection>\n  <VirtualSystem ovf:id=\"%s\">\n    <Info>A virtual machine</Info>\n    <Name>%s</Name>\n    <OperatingSystemSection ovf:id=\"101\" vmw:osType=\"otherLinux64Guest\">\n      <Info>The kind of installed guest operating system</Info>\n    </OperatingSystemSection>\n    <VirtualHardwareSection>\n      <Info>Virtual hardware requirements</Info>\n      <System>\n        <vssd:ElementName>Virtual Hardware Family</vssd:ElementName>\n        <vssd:InstanceID>0</vssd:InstanceID>\n        <vssd:VirtualSystemIdentifier>%s</vssd:VirtualSystemIdentifier>\n        <vssd:VirtualSystemType>vmx-13</vssd:VirtualSystemType>\n      </System>\n",n,n,n);
  snprintf(t,sizeof t,"\n        <rasd:ResourceType>3</rasd:ResourceType>\n        <rasd:VirtualQuantity>%d</rasd:VirtualQuantity>",NVC(c->fw));item("\n        <rasd:AllocationUnits>hertz * 10^6</rasd:AllocationUnits>\n        <rasd:Description>Number of Virtual CPUs</rasd:Description>","CPU",1,t);
  snprintf(t,sizeof t,"\n        <rasd:ResourceType>4</rasd:ResourceType>\n        <rasd:VirtualQuantity>%u</rasd:VirtualQuantity>",c->mem_mb);item("\n        <rasd:AllocationUnits>byte * 2^20</rasd:AllocationUnits>\n        <rasd:Description>Memory Size</rasd:Description>","Memory",2,t);
  bool ide=fw==FW_COMPAT;item("\n        <rasd:Address>0</rasd:Address>",ide?"IDE Controller 0":"SATA Controller 0",3,ide?"\n        <rasd:ResourceType>5</rasd:ResourceType>":"\n        <rasd:ResourceSubType>vmware.sata.ahci</rasd:ResourceSubType>\n        <rasd:ResourceType>20</rasd:ResourceType>");
  for(int k=0;k<X.nd;k++)a_("      <Item>\n        <rasd:AddressOnParent>%d</rasd:AddressOnParent>\n        <rasd:ElementName>Hard Disk %d</rasd:ElementName>\n        <rasd:HostResource>ovf:/disk/vmdisk%d</rasd:HostResource>\n        <rasd:InstanceID>%d</rasd:InstanceID>\n        <rasd:Parent>3</rasd:Parent>\n        <rasd:ResourceType>17</rasd:ResourceType>\n      </Item>\n",k,k+1,k+1,4+k);
  for(int k=0;k<1+(store.nic2[X.vm].on!=0);k++)a_("      <Item>\n        <rasd:AutomaticAllocation>true</rasd:AutomaticAllocation>\n        <rasd:Connection>VM Network</rasd:Connection>\n        <rasd:ElementName>Network adapter %d</rasd:ElementName>\n        <rasd:InstanceID>%d</rasd:InstanceID>\n        <rasd:ResourceSubType>E1000</rasd:ResourceSubType>\n        <rasd:ResourceType>10</rasd:ResourceType>\n      </Item>\n",k+1,8+k);
  a_("      <vmw:Config ovf:required=\"false\" vmw:key=\"firmware\" vmw:value=\"%s\"/>\n    </VirtualHardwareSection>\n  </VirtualSystem>\n</Envelope>\n",FWE(c->fw)?"efi":"bios");
  u8 s[32];sha256(X.ovf,X.novf,s);hex(h,s,32);X.nmf=snprintf(X.mf,sizeof X.mf,"SHA256(%s.ovf)= %s\n",n,h);for(int k=0;k<X.nd;k++){hex(h,X.sha[k],32);X.nmf+=snprintf(X.mf+X.nmf,sizeof X.mf-X.nmf,"SHA256(%s-disk%d.vmdk)= %s\n",n,k+1,h);}
  X.total=1024+1024+ALIGN_UP(X.novf,512u)+ALIGN_UP(X.nmf,512u);for(int k=0;k<X.nd;k++)X.total+=512+X.size[k];}
static u32 tar(u8*o,const char*suf,int k,u64 size){
  struct tarh*t=(void*)o;memset(t,0,512);char n[20];nm(n);if(k)snprintf(t->name,100,"%s-disk%d%s",n,k,suf);else snprintf(t->name,100,"%s%s",n,suf);memcpy(t->mode,"0000644",8);memcpy(t->uid,"0000000",8);memcpy(t->gid,"0000000",8);
  if(size>>33){t->size[0]=(char)0x80;for(int i=11;i>3;i--){t->size[i]=(char)size;size>>=8;}}else for(int i=10;i>=0;i--){t->size[i]='0'+(size&7);size>>=3;}
  u32 z=clock_sec();for(int i=10;i>=0;i--){t->time[i]='0'+(z&7);z>>=3;}
  t->type='0';memcpy(t->magic,"ustar",6);memcpy(t->ver,"00",2);memset(t->sum,' ',8);u32 s=0;for(int i=0;i<512;i++)s+=o[i];for(int i=5;i>=0;i--){t->sum[i]='0'+(s&7);s>>=3;}t->sum[6]=0;t->sum[7]=' ';return 512;}
const char*ova_begin(int i){                       // im Hintergrund messen, danach holt der Browser die Datei
  if(!store.vm[i].fw)return "Das mitgelieferte Linux startet direkt aus dem Host und läuft nur in KernVisor. Zum Weitergeben gibt es „Sichern“.";
  if((store.vm[i].disk_sect+GS*512-1)/(GS*512)*4>FRAME||(store.dsk[i].disk_sect+GS*512-1)/(GS*512)*4>FRAME)return "Die Festplatten dieser VM sind dafür zu groß.";
  const char*e=bk_lock(i);if(e)return e;u32*g=(u32*)frame_alloc();if(!g){bk_export_end(false);return "Es ist nicht genug Arbeitsspeicher frei.";}
  memset(&X,0,sizeof X);X.vm=i;X.gd=g;X.nd=store.vm[i].disk_sect?store.dsk[i].disk_sect?2:1:0;br_sha256_init(&X.h);if(X.nd)vd_open(0);return 0;}
void ova_free(void){if(X.gd)frame_free((u64)X.gd);X.gd=0;X.vm=-1;}
int ova_vm(void){return X.gd?X.vm:-1;}
int ova_pct(void){if(!X.gd)return -1;if(X.ready)return 100;u64 all=store.vm[X.vm].disk_sect+store.dsk[X.vm].disk_sect,d=(X.k?store.vm[X.vm].disk_sect:0)+X.p*BS;return all?(int)MIN(d*99/all,99ul):99;}
u64 ova_size(void){return X.gd&&X.ready?X.total:0;}
static u8 zb[VDMAX+0x40000+2048];                   // reicht auch für das Verzeichnis einer Platte mit 2 TB
bool ova_tick(void){                                // ein Schritt Messen
  if(!X.gd)return false;if(X.ready){if(!X.sent&&now_us()>X.t+120000000){kprintf("VM %d: OVA wurde nicht abgeholt\n",X.vm+1);bk_export_end(false);}return false;}
  if(X.k<X.nd)for(u64 t0=now_us();;){i32 n=vd_step(zb);                  // höchstens rund 8 ms am Stück: Währenddessen warten andere VMs auf ihre Geräte
    
    if(n==-1){kprintf("VM %d: Lesefehler beim Vorbereiten der OVA\n",X.vm+1);bk_export_end(false);return false;}
    if(n==-2){int k=X.k;X.size[k]=X.pos*512;br_sha256_out(&X.h,X.sha[k]);br_sha256_init(&X.h);if(k+1<X.nd){vd_open(k+1);return true;}break;}
    if(n){br_sha256_update(&X.h,zb,n);X.data[X.k]+=n;}if(now_us()-t0>8000)return true;}
  describe();X.ready=true;X.t=now_us();return false;}
const char*ova_take(int i){if(!X.gd||X.vm!=i||!X.ready||X.sent)return "Diese OVA ist nicht mehr vorbereitet. Bitte starte den Export noch einmal.";X.sent=true;X.part=0;X.out=0;return 0;}
i32 ova_next(u8*o,u32 cap){                         // nächster Teil des Archivs, 0 am Ende, -1 Fehler
  u32 n=0;u64 t0=now_us();
  while(n+sizeof zb<=cap){
    if(X.part==0){n+=tar(o+n,".ovf",0,X.novf);memset(o+n,0,ALIGN_UP(X.novf,512u));memcpy(o+n,X.ovf,X.novf);n+=ALIGN_UP(X.novf,512u);n+=tar(o+n,".mf",0,X.nmf);memset(o+n,0,ALIGN_UP(X.nmf,512u));memcpy(o+n,X.mf,X.nmf);n+=ALIGN_UP(X.nmf,512u);X.part=1;if(X.nd){n+=tar(o+n,".vmdk",1,X.size[0]);vd_open(0);}else X.part=2;}
    else if(X.part==1){i32 r=0;do r=vd_step(o+n);while(!r&&now_us()-t0<8000);if(r==-1)return -1;if(r>=0){if(!r&&n)break;n+=r;if(!r)return -2;continue;}
      if(X.pos*512!=X.size[X.k])return -1;if(X.k+1<X.nd){n+=tar(o+n,".vmdk",X.k+2,X.size[X.k+1]);vd_open(X.k+1);}else X.part=2;}
    else if(X.part==2){memset(o+n,0,1024);n+=1024;X.part=3;}
    else break;
    if(n&&now_us()-t0>8000)break;}
  X.out+=n;return X.out>X.total||(X.part==3&&X.out!=X.total)?-1:(i32)n;}
bool ova_done(void){return X.part==3;}
// ---- Einlesen
enum{T_HEAD,T_BODY,T_PAD,T_END};enum{K_SKIP,K_OVF,K_MF,K_PAX,K_LONG,K_DISK};enum{V_HEAD,V_SKIP,V_MARK,V_DATA,V_TAIL};
struct idisk{char id[64],file[64],href[128];u64 cap;bool empty,got;};
static struct{u8 t,kind,vst;bool made,trunc,pct;u64 left,psize;u32 pad,have;char name[256],lname[256];int nd,dk,dev;struct idisk d[2];u64 vgrain,vcap,vleft,lba;u32 zn,zh;
  u64 cur;bool open,dirty;int ndig;struct{char name[128];u8 s1[20],s2[32];}dig[3];br_sha1_context h1;br_sha256_context h2;char vm[20];u32 nx,nmf,npax;}I;
static char xml[262145],mf[16385],pax[2049];static u8 hd[512],cb[ZCAP],gb[BB] __attribute__((aligned(4096))),wb[BB] __attribute__((aligned(4096)));
static const char BAD[]="Die Datei ist beschädigt oder unvollständig.",WERR[]="Der Datenspeicher meldet einen Schreibfehler.";
void ova_reset(const char*name,int dev){memset(&I,0,sizeof I);strlcpy(I.vm,name,20);I.dev=dev;}
// XML: nur so viel, wie eine OVF-Beschreibung braucht. Namensräume zählen nicht, unbekannte Teile werden übergangen.
struct tag{const char*n;u32 nl;const char*a,*ae,*t;u32 tl;bool end,self;};      // Name, Attribute, Text danach
static bool sp(char c){return c==' '||c=='\n'||c=='\r'||c=='\t';}
static const char*xtag(const char*p,struct tag*g){                  // nächstes Element ab p, 0 am Ende
  for(;;){while(*p&&*p!='<')p++;if(!*p)return 0;
    if(!memcmp(p,"<!--",4)){p=strstr(p+4,"-->");if(!p)return 0;p+=3;continue;}
    if(p[1]=='?'||p[1]=='!'){while(*p&&*p!='>')p++;continue;}
    p++;g->end=*p=='/';if(g->end)p++;g->n=p;while(*p&&!sp(*p)&&*p!='>'&&*p!='/'){if(*p==':')g->n=p+1;p++;}g->nl=p-g->n;g->a=p;char q=0;while(*p&&(q||*p!='>')){if(q){if(*p==q)q=0;}else if(*p=='"'||*p=='\'')q=*p;p++;}
    if(!*p)return 0;g->ae=p;g->self=p[-1]=='/';g->t=++p;while(*p&&*p!='<')p++;g->tl=p-g->t;while(g->tl&&sp(*g->t)){g->t++;g->tl--;}while(g->tl&&sp(g->t[g->tl-1]))g->tl--;return p;}}
static bool is(const struct tag*g,const char*n){return strlen(n)==g->nl&&!memcmp(g->n,n,g->nl);}
static void copy(char*o,u32 cap,const char*s,u32 n){                // mit den fünf Zeichenverweisen von XML
  static const struct{const char*s;char c;}E[5]={{"&amp;",'&'},{"&lt;",'<'},{"&gt;",'>'},{"&quot;",'"'},{"&apos;",'\''}};u32 k=0;
  for(u32 i=0;i<n&&k+1<cap;){char c=s[i];u32 l=1;if(c=='&')for(int j=0;j<5;j++){u32 m=strlen(E[j].s);if(i+m<=n&&!memcmp(s+i,E[j].s,m)){c=E[j].c;l=m;break;}}o[k++]=c;i+=l;}
  o[k]=0;}
static bool attr(const struct tag*g,const char*n,char*o,u32 cap){
  o[0]=0;const char*p=g->a;u32 l=strlen(n);
  while(p<g->ae){while(p<g->ae&&(sp(*p)||*p=='/'))p++;const char*s=p;while(p<g->ae&&*p!='='&&!sp(*p)){if(*p==':')s=p+1;p++;}u32 m=p-s;while(p<g->ae&&*p!='"'&&*p!='\'')p++;if(p>=g->ae)return false;
    char q=*p++;const char*v=p;while(p<g->ae&&*p!=q)p++;if(m==l&&!memcmp(s,n,l)){copy(o,cap,v,p-v);return true;}p++;}
  return false;}
static u64 num(const char*s){u64 v=0;while(sp(*s))s++;for(;*s>='0'&&*s<='9';s++){if(v>1ul<<58)return ~0ul;v=v*10+*s-'0';}return v;}
static u64 units(const char*s,u64 v){                                // "byte * 2^20", "MegaBytes" und ähnliche, Ergebnis in Bytes
  u32 sh=0;const char*p=strstr(s,"2^");if(p)sh=num(p+2);else if(!memcmp(s,"KiloB",5)||!memcmp(s,"KB",3))sh=10;else if(!memcmp(s,"MegaB",5)||!memcmp(s,"MB",3))sh=20;else if(!memcmp(s,"GigaB",5)||!memcmp(s,"GB",3))sh=30;else if(!memcmp(s,"TeraB",5)||!memcmp(s,"TB",3))sh=40;
  return sh>50||v>>(62-sh)?~0ul:v<<sh;}
static const char*base(const char*s){const char*b=s;for(;*s;s++)if(*s=='/'||*s=='\\')b=s+1;return b;}
static const char*plan(void){                       // Beschreibung lesen und die VM anlegen
  static struct{char id[64],href[128];bool zip;}f[8];int nf=0;static struct{char id[64],file[64];u64 cap;}dk[8];int nk=0;static struct{char id[16];int type;}ct[16];int nc=0;char s[160],u[48];u64 mem=0,cpu=0;int nic=0,sys=0;bool uefi=false,cut=false;static struct{char res[80],par[16];}hd_[8];int nh=0;
  memset(f,0,sizeof f);memset(dk,0,sizeof dk);struct tag g;xml[I.nx]=0;if(strlen(xml)!=I.nx)return BAD;const char*p=xml;bool in=false,env=false;struct{char id[16],par[16],res[80],un[48],q[24];int type;}it;memset(&it,0,sizeof it);
  while((p=xtag(p,&g))){
    if(is(&g,"Envelope"))env=true;
    if(!g.end&&is(&g,"VirtualSystem"))sys++;
    if(!g.end&&is(&g,"File")){if(nf==8){cut=true;continue;}attr(&g,"id",f[nf].id,64);attr(&g,"href",f[nf].href,128);if(attr(&g,"compression",s,32)&&s[0]&&strcmp(s,"identity"))f[nf].zip=true;if(attr(&g,"chunkSize",s,32)&&num(s))f[nf].zip=true;nf++;}
    if(!g.end&&is(&g,"Disk")&&nk<8){attr(&g,"diskId",dk[nk].id,64);if(dk[nk].id[0]){attr(&g,"fileRef",dk[nk].file,64);attr(&g,"capacity",s,24);attr(&g,"capacityAllocationUnits",u,48);if(s[0]=='$')return "Die Größe der Festplatte steht in dieser Datei nicht fest. Bitte exportiere die VM dort noch einmal.";dk[nk].cap=units(u,num(s));nk++;}}
    if(!g.end&&is(&g,"Config")&&attr(&g,"key",s,40)&&!strcmp(s,"firmware")&&attr(&g,"value",s,16)&&!strcmp(s,"efi"))uefi=true;
    if(!g.end&&is(&g,"Firmware")&&attr(&g,"type",s,16)&&!memcmp(s,"EFI",3))uefi=true;
    if(is(&g,"Item")||is(&g,"StorageItem")||is(&g,"EthernetPortItem")){
      if(!g.end&&!g.self){in=true;memset(&it,0,sizeof it);continue;}if(!in)continue;in=false;
      if(it.type==3&&!cpu)cpu=num(it.q);if(it.type==4&&!mem)mem=units(it.un,num(it.q));if(it.type==10)nic++;
      if((it.type==5||it.type==6||it.type==20)&&nc<16){memcpy(ct[nc].id,it.id,16);ct[nc++].type=it.type;}
      if(it.type==17){if(nh==8)cut=true;else{memcpy(hd_[nh].res,it.res,80);memcpy(hd_[nh++].par,it.par,16);}}continue;}
    if(in&&!g.end){
      if(is(&g,"ResourceType")){copy(s,24,g.t,g.tl);it.type=num(s);}else if(is(&g,"InstanceID"))copy(it.id,16,g.t,g.tl);else if(is(&g,"Parent"))copy(it.par,16,g.t,g.tl);
      else if(is(&g,"HostResource")&&!it.res[0])copy(it.res,80,g.t,g.tl);else if(is(&g,"AllocationUnits"))copy(it.un,48,g.t,g.tl);else if(is(&g,"VirtualQuantity"))copy(it.q,24,g.t,g.tl);}}
  if(!env||!sys)return "Die Beschreibung (OVF) in dieser Datei ist nicht lesbar.";if(sys>1)return "Diese Datei enthält mehrere VMs. Bitte exportiere sie einzeln.";
  if(!nh){for(int k=0;k<nk;k++){snprintf(hd_[k].res,80,"/disk/%s",dk[k].id);hd_[k].par[0]=0;nh++;}}
  if(nh>2||cut)return "Diese VM hat mehr als zwei Festplatten. KernVisor unterstützt bis zu zwei.";
  bool ide=nh>0;
  for(int h=0;h<nh;h++){const char*id=base(hd_[h].res);int k=0;while(k<nk&&strcmp(dk[k].id,id))k++;struct idisk*d=&I.d[h];
    if(k==nk){                                      // ohne eigenen Eintrag verweist die Platte direkt auf die Datei, ihre Größe ist dann unbekannt
      return "Die Beschreibung nennt eine Festplatte ohne Größe. Bitte exportiere die VM dort noch einmal.";}
    strlcpy(d->id,id,64);d->cap=dk[k].cap;if(!d->cap||d->cap>2ul<<40)return "Eine Festplatte in dieser Datei ist größer als 2 TB oder hat keine gültige Größe.";d->empty=!dk[k].file[0];
    if(!d->empty){int j=0;while(j<nf&&strcmp(f[j].id,dk[k].file))j++;if(j==nf)return BAD;if(f[j].zip)return "Die Festplatten in dieser Datei sind zusätzlich gepackt oder aufgeteilt. Bitte exportiere die VM ohne diese Option.";strlcpy(d->href,base(f[j].href),128);}
    int t=0;for(int c=0;c<nc;c++)if(!strcmp(ct[c].id,hd_[h].par))t=ct[c].type;if(t!=5)ide=false;}
  I.nd=nh;if(!cpu)cpu=1;mem>>=20;if(!mem)return "In der Beschreibung fehlt die Größe des Arbeitsspeichers.";if(mem>MAXMEM)return "Diese VM braucht mehr als 60 GB Arbeitsspeicher.";mem=MAX((mem+1)&~1ul,64ul);cpu=MIN(cpu,(u64)MIN(ncpu,MAXVC));
  struct vmcfg v;memset(&v,0,sizeof v);strlcpy(v.name,I.vm,20);v.mem_mb=mem;v.fw=(I.dev?I.dev:ide?FW_COMPAT:FW_AHCI)|(cpu-1)<<4|(uefi?0x80:0);u64 z[2]={0,0};for(int k=0;k<nh;k++)z[k]=MAX(ALIGN_UP(I.d[k].cap/512+(I.d[k].cap%512!=0),2048ul),32768ul);v.disk_sect=z[0];
  const char*e=bk_make(&v,z[1],nic>1);if(e)return e;kprintf("OVA: %lu MB RAM, %lu Prozessor(en), %d Festplatte(n), %s\n",mem,cpu,nh,uefi?"UEFI":"BIOS");I.made=true;return 0;}
// VMDK: Stücke landen an ihrer Stelle, ein Block zu 128 KB wird erst gesammelt und dann geschrieben
static u64 first(int k){return k?(store.vm[bk_vm()].disk_sect+BS-1)/BS:0;}
static const char*flush(void){if(!I.open||!I.dirty)return 0;I.dirty=false;return bk_put(I.cur,wb)?0:WERR;}
static const char*place(u64 lba,const u8*d,u32 n){   // n Sektoren
  while(n){u64 p=first(I.dk)+lba/BS;u32 o=lba%BS,m=MIN(n,BS-o);if(!I.open||I.cur!=p){const char*e=flush();if(e)return e;if(!bk_get(p,wb))return "Der Datenspeicher meldet einen Lesefehler.";I.cur=p;I.open=true;}
    memcpy(wb+o*512,d,m*512);I.dirty=true;lba+=m;d+=m*512;n-=m;}
  return 0;}
static const char KIND[]="Diese Art von VMDK liest KernVisor nicht. Gut geeignet sind Exporte aus ESXi, vCenter, Workstation oder VirtualBox und Dateien im Format streamOptimized.";
static const char*vmdk(const u8*d,u32 n){            // nächste Bytes der Platte I.dk
  while(n){
    if(I.vst==V_TAIL)return 0;
    if(I.vst==V_SKIP){u32 k=MIN((u64)n,I.vleft);I.vleft-=k;d+=k;n-=k;if(!I.vleft)I.vst=V_MARK;continue;}
    if(I.vst==V_HEAD||I.vst==V_MARK){u32 k=MIN(n,512-I.zh);memcpy(hd+I.zh,d,k);I.zh+=k;d+=k;n-=k;if(I.zh<512)return 0;I.zh=0;
      if(I.vst==V_HEAD){struct vhead*h=(void*)hd;if(memcmp(h->magic,"KDMV",4)||!(h->flags&0x10000)||!(h->flags&0x20000)||h->comp!=1)return KIND;
        if(h->grain<8||h->grain>BS||h->grain&(h->grain-1)||!h->over||h->over>1u<<24)return BAD;struct vmcfg*c=dcfg(bk_vm()+I.dk*MAXVM);if(!h->cap||h->cap>c->disk_sect)return "Eine Festplatte ist größer als in der Beschreibung angegeben.";
        I.vgrain=h->grain;I.vcap=h->cap;I.vleft=(h->over-1)*512;I.vst=I.vleft?V_SKIP:V_MARK;continue;}
      struct mark*m=(void*)hd;
      if(!m->size){if(m->type==MT_EOS&&!m->v){I.vst=V_TAIL;I.d[I.dk].got=true;continue;}if(m->type<MT_GT||m->type>MT_FOOT||m->v>1u<<20)return BAD;I.vleft=m->v*512;I.vst=I.vleft?V_SKIP:V_MARK;continue;}
      if(m->v>=I.vcap||m->v%I.vgrain||m->size>I.vgrain*1024+512)return BAD;I.lba=m->v;I.zn=m->size;u32 k2=MIN(500u,I.zn);memcpy(cb,hd+12,k2);I.zh=k2;I.vleft=ALIGN_UP(12+I.zn,512u)-512;I.vst=V_DATA;if(I.vleft)continue;}
    if(I.vst==V_DATA){u32 k=MIN((u64)n,I.vleft),t=MIN(k,I.zn-I.zh);memcpy(cb+I.zh,d,t);I.zh+=t;I.vleft-=k;d+=k;n-=k;if(I.vleft)return 0;
      u32 want=MIN(I.vgrain,I.vcap-I.lba);i32 r=unzip(cb,I.zn,gb,I.vgrain*512);if(r<(i32)(want*512))return BAD;const char*e=place(I.lba,gb,want);if(e)return e;I.zh=0;I.vst=V_MARK;}}
  return 0;}
static bool ends(const char*s,const char*e){u32 a=strlen(s),b=strlen(e);if(a<b)return false;for(u32 i=0;i<b;i++)if((s[a-b+i]|32)!=e[i])return false;return true;}
static u64 tnum(const char*s,int n){if((u8)s[0]&0x80){u64 v=(u8)s[0]&0x7F;for(int i=1;i<n;i++){if(v>>50)return ~0ul;v=v<<8|(u8)s[i];}return v;}u64 v=0;int i=0;while(i<n&&s[i]==' ')i++;for(;i<n&&s[i]>='0'&&s[i]<='7';i++)v=v*8+s[i]-'0';return v;}
static const char*member(void){                      // Kopf einer Datei im Archiv
  struct tarh*t=(void*)hd;if(zero(hd,512)){I.t=T_END;return 0;}u32 s=0;for(int i=0;i<512;i++)s+=i>=148&&i<156?' ':hd[i];if(s!=tnum(t->sum,8))return BAD;
  u64 z=tnum(t->size,12);bool reg=t->type=='0'||!t->type;if(reg&&I.psize)z=I.psize-1;if(z>1ul<<50)return BAD;char nm[256];memcpy(nm,t->name,100);nm[100]=0;if(reg&&I.lname[0])strlcpy(nm,I.lname,256);const char*b=base(nm);
  I.kind=K_SKIP;if(t->type=='L')I.kind=K_LONG;else if(t->type=='x'||t->type=='X')I.kind=K_PAX;else if(reg){I.lname[0]=0;I.psize=0;strlcpy(I.name,b,256);
    if(ends(b,".ovf")){if(I.made||I.nx)return "Diese Datei enthält mehrere VMs. Bitte exportiere sie einzeln.";I.kind=K_OVF;if(z>=sizeof xml)return "Die Beschreibung (OVF) in dieser Datei ist zu lang.";}
    else if(ends(b,".mf")){I.kind=K_MF;I.nmf=0;if(z>=sizeof mf)return BAD;}
    else if(z){int k=0;while(k<I.nd&&(I.d[k].empty||I.d[k].got||strcmp(I.d[k].href,b)))k++;if(k==I.nd&&ends(b,".vmdk")){if(!I.made)return "In dieser Datei steht die Beschreibung (OVF) nicht am Anfang. Bitte wähle alle Dateien der VM zusammen aus.";k=0;while(k<I.nd&&(I.d[k].empty||I.d[k].got))k++;}
      if(k<I.nd){I.kind=K_DISK;I.dk=k;I.vst=V_HEAD;I.zh=0;I.open=I.dirty=false;}}
    if(I.kind==K_OVF||I.kind==K_DISK){br_sha1_init(&I.h1);br_sha256_init(&I.h2);}}
  if((I.kind==K_LONG||I.kind==K_PAX)&&z>=sizeof pax)return BAD;I.npax=0;
  I.left=z;I.pad=-z&511;I.t=z?T_BODY:T_HEAD;return z?0:I.kind==K_OVF?BAD:0;}
static const char*member_end(void){
  if(I.kind==K_LONG){pax[I.npax]=0;strlcpy(I.lname,pax,256);}
  if(I.kind==K_PAX){pax[I.npax]=0;for(char*p=pax;*p;){char*l=p;u64 n=num(p);if(!n||n>I.npax-(u64)(p-pax))break;p+=n;p[-1]=0;while(*l&&*l!=' ')l++;if(!*l)break;l++;if(!memcmp(l,"size=",5))I.psize=num(l+5)+1;else if(!memcmp(l,"path=",5))strlcpy(I.lname,l+5,256);}}
  if(I.kind==K_OVF||I.kind==K_DISK){const char*e=0;if(I.kind==K_OVF)e=plan();else{e=flush();if(!e&&(I.vst==V_HEAD||I.vst==V_DATA||(I.vst==V_MARK&&I.zh)||I.vst==V_SKIP))e=BAD;I.d[I.dk].got=true;I.open=false;}if(e)return e;
    __typeof__(I.dig[0])*g=&I.dig[I.ndig++];strlcpy(g->name,I.name,128);br_sha1_out(&I.h1,g->s1);br_sha256_out(&I.h2,g->s2);}
  return 0;}
const char*ova_data(const u8*d,u32 n){
  while(n){const char*e=0;
    if(I.t==T_END)return 0;
    if(I.t==T_HEAD){u32 k=MIN(n,512-I.have);memcpy(hd+I.have,d,k);I.have+=k;d+=k;n-=k;if(I.have<512)return 0;I.have=0;if((e=member()))return e;continue;}
    if(I.t==T_PAD){u32 k=MIN(n,I.pad);I.pad-=k;d+=k;n-=k;if(!I.pad)I.t=T_HEAD;continue;}
    u32 k=MIN((u64)n,I.left);
    switch(I.kind){case K_OVF:memcpy(xml+I.nx,d,k);I.nx+=k;break;case K_MF:memcpy(mf+I.nmf,d,k);I.nmf+=k;break;case K_PAX:case K_LONG:memcpy(pax+I.npax,d,k);I.npax+=k;break;case K_DISK:e=vmdk(d,k);break;}
    if(e)return e;if(I.kind==K_OVF||I.kind==K_DISK){br_sha1_update(&I.h1,d,k);br_sha256_update(&I.h2,d,k);}
    I.left-=k;d+=k;n-=k;if(!I.left){if((e=member_end()))return e;I.t=I.pad?T_PAD:T_HEAD;}}
  return 0;}
static bool same(const char*h,const u8*d,u32 n){char x[65];hex(x,d,n);for(u32 i=0;i<n*2;i++)if((h[i]|32)!=(x[i]|32))return false;char c=h[n*2]|32;return !((c>='0'&&c<='9')||(c>='a'&&c<='f'));}
const char*ova_end(void){                            // alle Bytes sind da: nichts darf fehlen, und genannte Prüfsummen müssen stimmen
  if(!I.made||I.t==T_BODY||(I.t==T_HEAD&&I.have))return I.made?BAD:"In dieser Datei steckt keine VM (die Beschreibung mit der Endung .ovf fehlt).";
  for(int k=0;k<I.nd;k++)if(!I.d[k].empty&&!I.d[k].got)return "Es fehlt eine Festplatte. Bitte wähle alle Dateien der VM zusammen aus.";
  mf[I.nmf]=0;for(char*p=mf;*p;){char*l=p;while(*p&&*p!='\n')p++;if(*p)*p++=0;int t=!memcmp(l,"SHA1",4)?1:!memcmp(l,"SHA256",6)?2:0;if(!t)continue;char*a=l;while(*a&&*a!='(')a++;if(!*a)continue;a++;char*b=0;for(char*q=a;*q;q++)if(*q==')')b=q;if(!b)continue;*b++=0;while(*b=='='||*b==' ')b++;
    for(int k=0;k<I.ndig;k++)if(!strcmp(I.dig[k].name,base(a))&&!(t==1?same(b,I.dig[k].s1,20):same(b,I.dig[k].s2,32)))return "Die Prüfsumme stimmt nicht. Die Datei ist beschädigt oder wurde verändert.";}
  return 0;}
