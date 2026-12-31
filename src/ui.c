// Oberfläche und Einstieg
#include "kv.h"
#define A_TXT 0x07
#define A_HDR 0x3F
#define A_KEY 0x30
#define A_DLG 0x1F
#define A_INP 0x70
#define A_ERR 0x4F
#define A_DIM 0x08
#define A_OK  0x0A
static bool live;static char note[100];static u8 notea=A_TXT;
static u8 up(u8 c){return c>='a'&&c<='z'?c-32:c;}
static int getkey(void (*redraw)(void)){                    // hält die VMs in Bewegung
  u64 nx=0;for(;;){input_poll();int k=key_get();if(k)return k;
    u64 t=now_us();if(redraw&&t>=nx){redraw();con_render();nx=t+250000;}vm_tick();}}
static void header(const char*r){con_clear(A_TXT);con_fill(0,0,COLS,1,A_HDR);con_put(1,0,A_HDR,"KernVisor " KV_VERSION);con_put(COLS-1-(int)strlen(r),0,A_HDR,r);}
static void footer(const char*const*k){con_fill(0,ROWS-1,COLS,1,A_KEY);int x=1,y=ROWS-1;for(;*k;k+=2){if(k[0][0]==10){y--;con_fill(0,y,COLS,1,A_KEY);x=1;k--;continue;}x=con_put(x,y,A_HDR,k[0]);x=con_put(x+1,y,A_KEY,k[1])+2;}}
static void msg(const char*t,const char*s,bool err){
  u8 a=err?A_ERR:A_DLG;con_cursor(-1,0);con_box(8,9,64,7,a,t);con_put(11,11,a,s);con_put(11,13,a,"Weiter mit der Eingabetaste");con_render();
  int k;while((k=getkey(0))!='\r'&&k!=27);}
enum{I_NAME,I_NUM,I_IP,I_PW,I_TIME,I_IP6,I_IP6R};
static bool ask(int y,const char*label,char*b,int cap,int num){
  int n=strlen(b);for(;;){con_put(13,y,A_DLG,label);con_fill(33,y,cap+1,1,A_INP);if(num==I_PW)for(int i=0;i<n;i++)con_cell(33+i,y,'*',A_INP);else con_put(33,y,A_INP,b);con_cursor(33+n,y);con_render();
    int k=getkey(0);if(k==27)return false;if(k=='\r'){if(n||num==I_IP6R)return true;continue;}
    if(k==8){if(n)b[--n]=0;continue;}
    bool ok=num==I_PW?k>=32&&k<127:num==I_IP?(k>='0'&&k<='9')||k=='.':num>=I_IP6?(k>='0'&&k<='9')||(k>='a'&&k<='f')||(k>='A'&&k<='F')||k==':'||k=='/':num==I_TIME?(k>='0'&&k<='9')||k==':'||k=='a'||k=='u'||k=='s':num?k>='0'&&k<='9':(k>='a'&&k<='z')||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||k=='-'||k=='_';
    if(ok&&n<cap-1){b[n++]=k;b[n]=0;}}}
static u32 num(const char*s){u32 v=0;while(*s)v=v*10+*s++-'0';return v;}

// ---- Hauptansicht
static int sel;
static const char*const stn[]={"aus","läuft","gestoppt","Fehler","hält an","lädt"};static const u8 sta[]={A_DIM,A_OK,0x0E,0x0C,A_OK,A_OK};
static void draw_main(void){
  header(live?"Probebetrieb ohne Installation":store_blk?store_blk->model:"");
  con_put(2,2,A_DIM,"Prozessor");if(ncpu>1)con_printf(18,2,A_TXT,"%s (%d Kerne)",cpu_name,ncpu);else con_put(18,2,A_TXT,cpu_name);
  con_put(2,3,A_DIM,"Virtualisierung");con_put(18,3,hw?A_OK:0x0C,hw?hw->name:hw_why);
  con_put(2,4,A_DIM,"Arbeitsspeicher");{int e=con_printf(18,4,A_TXT,"%lu MB frei von %lu MB",mem_free()>>20,mem_total()>>20);
    u64 zu=mem_committed();if(zu>mem_total()>>20)con_printf(e+2,4,0x0E,"VMs zugesagt %lu MB, überbelegt",zu);else if(zu)con_printf(e+2,4,A_DIM,"VMs zugesagt %lu MB",zu);}
  con_put(2,5,A_DIM,"Datenspeicher");if(store_blk)con_printf(18,5,A_TXT,"%lu MB frei von %lu MB",store_free_sectors()/2048,store.sectors/2048);else con_put(18,5,A_TXT,"keiner (VMs laufen ohne Festplatte)");
  u64 s=now_us()/1000000;con_put(2,6,A_DIM,"Betriebszeit");con_printf(18,6,A_TXT,"%lu:%02lu:%02lu",s/3600,s/60%60,s%60);
  char nt[64];net_status(nt,sizeof nt);con_put(2,7,A_DIM,"Netzwerk");int e=con_put(18,7,host_ip?A_OK:A_TXT,nt);char ur[64];if(net_url(ur))con_printf(e+2,7,A_TXT,store.net.pwset?"Weboberfläche: %s":"Weboberfläche: mit W ein Passwort festlegen",ur);
  con_fill(0,8,COLS,1,0x17);con_put(2,8,0x1F,"Nr  Name                  Status       CPU    RAM       Disk      Autostart");
  int y=9;bool any=false;
  for(int i=0;i<MAXVM;i++){struct vmcfg*v=&store.vm[i];if(!v->used)continue;any=true;
    if(y>=ROWS-4)break;u8 a=i==sel?0x3F:A_TXT;con_fill(0,y,COLS,1,a);int st=vm_state(i);
    con_printf(2,y,a,"%2d  %-20s",i+1,v->name);{int p=vm_prep(i),h=sus_state(i);if(p>=0)con_printf(28,y,a,"Arbeit %d%%",p);else if(h==SUS_HELD)con_put(28,y,i==sel?a:0x0B,"angehalten");else if(h)con_printf(28,y,a,h==SUS_SAVE?"hält an %d%%":"lädt %d%%",sus_pct(i));else con_put(28,y,i==sel?a:sta[st],vm_going_down(i)?"fährt runter":stn[st]);}con_printf(41,y,a,"%3u %%",vm_load_pct(i));con_printf(48,y,a,"%5u MB",v->mem_mb);
    if(v->disk_sect)con_printf(58,y,a,"%5lu MB",(v->disk_sect+store.dsk[i].disk_sect)/2048);else con_put(58,y,a,"   -");con_put(68,y,a,v->autostart?"ja":"nein");y++;}
  if(!any)con_put(2,10,A_TXT,"Noch keine virtuelle Maschine vorhanden. Mit N legst du die erste an.");
  if(note[0])con_put(2,ROWS-3,notea,note);
  else if(vm_state(sel)==VM_HALTED||vm_state(sel)==VM_ERROR)con_put(2,ROWS-3,0x0C,vm_err(sel));
  else if(store.vm[sel].used){struct vmcfg*v=&store.vm[sel];if(v->fw)con_printf(2,ROWS-3,A_DIM,"%s: eigenes System mit %s%s, %d Prozessor%s, Netz: %s, CD: %.20s",v->name,FWE(v->fw)?"UEFI":"BIOS",(const char*[]){"",", TPM",", Secure Boot",", TPM, Secure Boot"}[v->fw>>2&3],NVC(v->fw),NVC(v->fw)>1?"en":"",v->net?store.vnet[v->net-1].name:"Hausnetz",v->iso?store.iso[v->iso-1].name:"leer");else con_printf(2,ROWS-3,A_DIM,"%s: mitgeliefertes Linux, Netz: %s",v->name,v->net?store.vnet[v->net-1].name:"Hausnetz");}
  static const char*const k[]={"I","ISOs","U","Name","E","CD","Z","Geräte","A","Autostart","W","Netz","L","Log","P","Aus","R","Neustart","\n","N","Neu","S","Start","X","Stopp","C","Konsole","D","Löschen","M","Snapshots","K","Klonen","G","Größe",0};footer(k);
  con_cursor(-1,0);}
static int rawvm;static bool rk_seen;static void raw_in(u8 c,bool e,bool u){rk_seen=true;vm_scancode(rawvm,c,e,u);}
static void typekey(int i,int k){u8 c;bool e,sh,ct;if(!char2sc(k,&c,&e,&sh,&ct))return;
  if(sh)vm_scancode(i,0x2A,false,false);if(ct)vm_scancode(i,0x1D,false,false);vm_scancode(i,c,e,false);vm_scancode(i,c,e,true);if(ct)vm_scancode(i,0x1D,false,true);if(sh)vm_scancode(i,0x2A,false,true);}
static void console(int i){
  struct term*t=vm_term(i);if(!t)return;u64 nx=0;bool scr=vm_has_screen(i);if(scr){rawvm=i;raw_key=raw_in;}
  for(;;){input_poll();int k;while((k=key_get())){
      if(k==K_F12||k==29){                                   // F12 oder Strg+]
        if(scr){raw_key=0;vm_scancode(i,0x2A,false,true);vm_scancode(i,0x36,false,true);vm_scancode(i,0x1D,false,true);vm_scancode(i,0x1D,true,true);vm_scancode(i,0x38,false,true);vm_scancode(i,0x38,true,true);con_image(0,0,0,0);}
        return;}
      if(scr){typekey(i,k);continue;}
      static const char*const es[]={"\x1b[A","\x1b[B","\x1b[D","\x1b[C","\x1b[H","\x1b[F","\x1b[5~","\x1b[6~","\x1b[3~","\x1b[2~"};
      if(k>=K_UP&&k<=K_INS){vm_input(i,es[k-K_UP],strlen(es[k-K_UP]));continue;}
      if(k>=0x1000&&k<0x2000)continue;
      if(k==8)k=127;char b[4];int n=0;if(k<0x80)b[n++]=k;else if(k<0x800){b[n++]=0xC0|k>>6;b[n++]=0x80|(k&63);}else{b[n++]=0xE0|k>>12;b[n++]=0x80|(k>>6&63);b[n++]=0x80|(k&63);}
      vm_input(i,b,n);}
    u64 now=now_us();if(now>=nx){
      if(scr){if(vm_state(i)==VM_OFF){raw_key=0;con_image(0,0,0,0);snprintf(note,sizeof note,"%s hat sich ausgeschaltet.",store.vm[i].name);return;}vm_screen(i);con_render();nx=now_us()+50000;}
      else{con_fill(0,0,COLS,1,A_HDR);con_printf(1,0,A_HDR,"Konsole: %s (%s)",store.vm[i].name,stn[vm_state(i)]);con_put(COLS-22,0,A_HDR,"F12 = zurück zum Host");term_draw(t,1);con_render();nx=now+30000;}}
    vm_tick();}}
// ---- ISO-Abbilder
static bool confirm(const char*t,const char*q);
static void iso_prog(u64 d,u64 n){static u64 nx;u64 t=now_us();if(t<nx&&d)return;nx=t+200000;con_box(8,9,64,7,A_DLG,"ISO wird übernommen");int w=(int)(d*50/n);for(int i=0;i<50;i++)con_cell(11+i,12,i<w?0xDB:0xB0,A_DLG);con_printf(63,12,A_DLG,"%3lu %%",d*100/n);con_render();vm_tick();}
static void isos(void){
  int s=0;static struct{struct blk*b;u64 n;char nm[40];}dv[16];int nd=0;bool scan=true;struct blk*fl[16];int nf;
  for(;;){
    if(scan){header("ISO-Abbilder");con_put(3,2,A_TXT,"Laufwerke werden gelesen ...");con_render();nd=nf=0;for(int i=0;i<nblks&&nd<8;i++){if(blks[i]->gone||mir_role(blks[i]))continue;u64 n=iso_probe(blks[i],dv[nd].nm);if(n){dv[nd].b=blks[i];dv[nd++].n=n;}else if(nf<16)fl[nf++]=blks[i];}
      fat_scan(fl,nf);struct blk*q;for(int i=0;i<8&&nd<8;i++)if((q=fat_found(i))&&(dv[nd].n=iso_probe(q,dv[nd].nm))){strlcpy(dv[nd].nm,q->model,40);dv[nd++].b=q;}scan=false;}
    header("ISO-Abbilder");int y=2,row=0,own[MAXISO],no=0;
    con_put(2,y++,0x1F,store_blk?"Im Datenspeicher":"Ausgewählt (Probebetrieb: läuft direkt vom Laufwerk)");
    for(int i=0;i<MAXISO;i++)if(store.iso[i].used){own[no++]=i;u8 a=row==s?0x3F:A_TXT;con_fill(2,y,76,1,a);con_printf(4,y,a,"%s",store.iso[i].name);con_printf(60,y++,a,"%6lu MB",store.iso[i].sect/2048);row++;}
    if(!no)con_put(4,y++,A_DIM,"noch keine");
    y++;con_put(2,y++,0x1F,"Gefunden auf USB-Sticks und CDs (Enter = übernehmen)");
    for(int i=0;i<nd;i++){u8 a=row==s?0x3F:A_TXT;con_fill(2,y,76,1,a);con_printf(4,y,a,"%.40s",dv[i].nm);if(dv[i].b->kind==BK_FILE)con_put(46,y,a,"Datei");else con_printf(46,y,a,"%s",dv[i].b->bus);con_printf(60,y++,a,"%6lu MB",dv[i].n/2048);row++;}
    if(!nd)con_put(4,y++,A_DIM,"keine gefunden");
    if(stick_note[0])con_printf(2,ROWS-5,A_TXT,"%s",stick_note);con_put(2,ROWS-4,A_DIM,"Kopiere ISO-Dateien auf einen USB-Stick (FAT32, exFAT oder NTFS), schreibe");con_put(2,ROWS-3,A_DIM,"eine ISO als Abbild auf einen Stick oder lege eine CD ein. Drücke dann F.");
    static const char*const k[]={"Pfeile","Auswahl","Enter","Übernehmen","F","Neu suchen","D","ISO löschen","Esc","zurück",0};footer(k);con_cursor(-1,0);con_render();
    int c=getkey(0);if(c<128)c=up(c);if(c==27)return;if(c==K_UP&&s)s--;if(c==K_DOWN&&s<row-1)s++;if(c=='F'){scan=true;s=0;}
    if(c=='\r'&&s>=no&&s<row){const char*e=0;int r=iso_import(dv[s-no].b,iso_prog,&e);if(r<0)msg("Hinweis",e,true);else msg("Fertig","Die ISO steht jetzt beim Anlegen einer VM zur Auswahl.",false);}
    if(c=='D'&&s<no&&store.iso[own[s]].used==1){int q=own[s];bool u=false;for(int i=0;i<MAXVM;i++)if(store.vm[i].used&&store.vm[i].iso==q+1)u=true;
      if(u)msg("Hinweis","Diese ISO liegt noch im CD-Laufwerk einer VM. Bitte erst mit E auswerfen.",true);
      else if(confirm("ISO löschen","Das Abbild wird aus dem Datenspeicher entfernt. Fortfahren?")){memset(&store.iso[q],0,sizeof store.iso[q]);store_save();if(s)s--;}}
  }}
static int pickn(int y,const char*n,const char*const*t,int cnt,int s);
static void netview(void){
  for(;;){header("Netzwerk und Weboberfläche");char s[64],m[18]="-";net_status(s,sizeof s);if(uplink){u8*p=host_mac;snprintf(m,18,"%02x:%02x:%02x:%02x:%02x:%02x",p[0],p[1],p[2],p[3],p[4],p[5]);}
    con_put(3,3,A_DIM,"Netzwerkkarte");con_put(22,3,A_TXT,uplink?uplink->name:"keine unterstützte Karte gefunden");if(nnics>1){int r=0;for(int k=0;k<nnics;k++)r+=nics[k]!=uplink&&nics[k]->on;con_printf(50,3,A_DIM,r?"%d weitere bereit":"keine weitere bereit",r);}con_put(3,4,A_DIM,"MAC-Adresse");con_put(22,4,A_TXT,m);
    con_put(3,5,A_DIM,"Adresse des Hosts");con_put(22,5,host_ip?A_OK:A_TXT,s);con_put(3,6,A_DIM,"Vergabe");con_put(22,6,A_TXT,hnet.fixed?"feste Adresse":"automatisch (DHCP)");con_put(3,7,A_DIM,"VLAN");if(hnet.vlan)con_printf(22,7,A_TXT,"%u",hnet.vlan);else con_put(22,7,A_TXT,"keines, der Host nutzt das Hausnetz");
    con_put(3,8,A_DIM,"IPv6");{char a[46];con_put(22,8,A_TXT,!hnet.v6?"aus":ip6_get(0,a)?a:"Adresse wird gebildet ...");if(ip6_note())con_put(3,12,0x0E,ip6_note());}
    con_put(3,9,A_DIM,"Weboberfläche");if(!store.net.pwset)con_put(22,9,0x0E,"aus, bis mit P ein Passwort festgelegt ist");else if(net_url(s))con_put(22,9,A_OK,s);else con_put(22,9,A_TXT,"wartet auf das Netzwerk");
    if(net_trial())con_printf(3,11,0x0E,"Neue Einstellungen zur Probe: noch %u s bis zur Anmeldung im Browser.",net_trial());else if(hnet.vlan)con_printf(3,11,A_TXT,"Host und Weboberfläche sind nur über VLAN %u erreichbar.",hnet.vlan);
    con_put(3,13,A_TXT,"Die Verbindung ist verschlüsselt. Beim ersten Besuch warnt der Browser, denn");
    con_put(3,14,A_TXT,"der Host stellt sein Zertifikat selbst aus. Vergleiche den SHA-256-Wert:");
    if(cert_ok)for(int i=0;i<32;i++)con_printf(5+i%16*3,16+i/16,0x0E,i%16==15?"%02X":"%02X:",cert_fp[i]);else con_put(5,16,A_DIM,"wird erstellt, sobald der Host eine Adresse hat");
    {u32 t=clock_local(clock_sec())%86400;i32 g=clock_age();if(!store.time.on)con_printf(3,20,A_TXT,"Uhr des Hosts: %02u:%02u. Zeitzone und Abgleich stellst du im Browser ein.",t/3600,t/60%60);
      else if(g<0)con_printf(3,20,0x0E,"Uhr des Hosts: %02u:%02u, wartet auf %s",t/3600,t/60%60,store.time.srv);else con_printf(3,20,A_TXT,"Uhr des Hosts: %02u:%02u, vor %d Min mit %s abgeglichen",t/3600,t/60%60,g/60,store.time.srv);}
    static const char*const k[]={"P","Passwort","A","Automatisch (DHCP)","F","Feste Adresse","V","VLAN","I","IPv6","Esc","zurück",0};footer(k);con_cursor(-1,0);con_render();
    u64 end=now_us()+500000;int c=0;while(!c&&now_us()<end){input_poll();c=key_get();vm_tick();}if(!c)continue;if(c<128)c=up(c);
    if(c==27)return;
    struct hostnet hn=hnet;const char*e=0;if(c=='A'){hn.fixed=0;net_check(&hn,0,0,0);net_set(&hn);}
    if(c=='I'){static const char*const t[]={"aus","automatisch vom Router","feste Adresse","immer über DHCPv6"};con_box(10,8,69,9,A_DLG,"IPv6 des Hosts");con_put(13,15,A_DLG,"Esc = abbrechen");
      int k=pickn(10,"IPv6",t,4,hnet.v6);if(k<0)continue;hn.v6=k;char a[45]="",g[45]="";if(k==H6_FIXED){if(storex.plen){char x[46];for(int i=0;i<16;i++)if(storex.gw6[i]){ip6_str(storex.gw6,x);strlcpy(g,x,45);break;}ip6_str(storex.ip6,x);snprintf(a,45,"%s/%u",x,storex.plen);}
        con_fill(13,10,64,4,A_DLG);con_put(13,12,A_DLG,"zum Beispiel fd00::50/64");con_put(13,13,A_DLG,"Der Router darf leer bleiben, dann gilt seine Ankündigung.");if(!ask(10,"IPv6-Adresse",a,45,I_IP6)||!ask(11,"IPv6-Router",g,45,I_IP6R))continue;}
      if((e=net_check6(&hn,a,g)))msg("Hinweis",e,true);else if(!net_set(&hn))msg("Hinweis","Speichern fehlgeschlagen.",true);}
    if(c=='V'){char v[5];snprintf(v,5,"%u",hnet.vlan);con_box(10,8,60,8,A_DLG,"VLAN für Host und Weboberfläche");con_put(13,12,A_DLG,"1 bis 4094, 0 = ohne VLAN im Hausnetz");con_put(13,14,A_DLG,"Esc = abbrechen");
      if(!ask(10,"VLAN-Nummer",v,5,I_NUM))continue;hn.vlan=num(v);if(hn.vlan>4094)msg("Hinweis","Bitte eine VLAN-Nummer von 1 bis 4094 wählen, oder 0.",true);else if(!net_set(&hn))msg("Hinweis","Speichern fehlgeschlagen.",true);}
    if(c=='F'){char a[17]="",b[17]="255.255.255.0",g[17]="";con_box(10,8,60,8,A_DLG,"Feste Adresse");con_put(13,14,A_DLG,"Esc = abbrechen");
      if(!ask(10,"Adresse",a,17,I_IP)||!ask(11,"Netzmaske",b,17,I_IP)||!ask(12,"Router",g,17,I_IP))continue;
      hn.fixed=1;if((e=net_check(&hn,a,b,g))){msg("Hinweis",e,true);continue;}net_set(&hn);}
    if(c=='P'){char a[33]="",b[33]="";con_box(10,8,60,8,A_DLG,"Passwort für die Weboberfläche");con_put(13,14,A_DLG,"Mindestens 8 Zeichen. Esc = abbrechen");
      if(!ask(10,"Passwort",a,33,I_PW)||!ask(11,"Wiederholen",b,33,I_PW)){}
      else if(strlen(a)<8)msg("Hinweis","Das Passwort braucht mindestens 8 Zeichen.",true);else if(strcmp(a,b))msg("Hinweis","Die beiden Eingaben unterscheiden sich noch.",true);
      else{web_setpw(a);if(!store_save())msg("Hinweis","Speichern fehlgeschlagen.",true);}memset(a,0,33);memset(b,0,33);}}}
static int pick_guest(int y){                                // -1 Abbruch, 0 Linux, 1 ohne CD, 2+i ISO
  int o[2+MAXISO],n=0,s=0;o[n++]=0;for(int i=0;i<MAXISO;i++)if(store.iso[i].used==1)o[n++]=2+i;o[n++]=1;
  for(;;){for(int i=0;i<n;i++){u8 a=i==s?A_INP:A_DLG;con_fill(33,y+i,36,1,a);if(!o[i])con_put(34,y+i,a,"mitgeliefertes Linux");else if(o[i]==1)con_put(34,y+i,a,"eigenes System, CD leer");else con_printf(34,y+i,a,"ISO: %.28s",store.iso[o[i]-2].name);}
    con_put(13,y,A_DLG,"Gastsystem");con_cursor(-1,0);con_render();int k=getkey(0);if(k==27)return -1;if(k=='\r')return o[s];if(k==K_UP&&s)s--;if(k==K_DOWN&&s<n-1)s++;}}
static int pick2(int y,const char*n,const char*a0,const char*a1){const char*t[]={a0,a1};return pickn(y,n,t,2,0);}
static int pickn(int y,const char*n,const char*const*t,int cnt,int s){  // eine von mehreren Möglichkeiten, -1 Abbruch
  for(;;){for(int i=0;i<cnt;i++){u8 a=i==s?A_INP:A_DLG;con_fill(33,y+i,36,1,a);con_put(34,y+i,a,t[i]);}con_put(13,y,A_DLG,n);con_cursor(-1,0);con_render();
    int k=getkey(0);if(k==27)return -1;if(k=='\r')return s;if(k==K_UP&&s)s--;if(k==K_DOWN&&s<cnt-1)s++;}}
static void new_vm(void){
  int i=0;while(i<MAXVM-1&&store.vm[i].used)i++;
  char n[20],m[8]="256",d[8]="512";snprintf(n,sizeof n,"vm%d",i+1);
  con_box(10,2,60,21,A_DLG,"Neue virtuelle Maschine");con_put(13,21,A_DLG,"Esc = abbrechen");
  int g=pick_guest(4);if(g<0)return;if(g){strlcpy(m,"1024",8);strlcpy(d,"8192",8);}
  if(!ask(15,"Name",n,20,false)||!ask(16,"RAM in MB",m,6,true))return;
  char p[4]="1";int y=17;if(g&&ncpu>1&&!ask(y++,"Prozessoren",p,2,true))return;
  if(store_blk){if(!ask(y++,"Festplatte in MB",d,8,true))return;}else strlcpy(d,"0",8);
  int dv=0,ue=0;if(g){static const char*const dt[]={"virtio: schnell, für Linux","IDE + Intel-Netz: z. B. für Windows","AHCI/SATA + Intel-Netz: modern, für Windows"};dv=pickn(y,"Geräte",dt,3,0);if(dv<0)return;dv=dv==2?FW_AHCI:dv==1?FW_COMPAT:FW_VIRTIO;con_fill(13,y,56,3,A_DLG);ue=pick2(y,"Start mit","BIOS","UEFI");if(ue<0)return;}
  struct vmcfg c;memset(&c,0,sizeof c);const char*e=0;con_cursor(-1,0);c.fw=dv?dv|(MAX(1u,MIN((u32)num(p),8u))-1)<<4|ue<<7:0;c.iso=g>=2?g-1:0;c.mem_mb=num(m)&~1u;c.disk_sect=(u64)num(d)*2048;strlcpy(c.name,n,32);
  if((i=vm_create(&c,&e))<0){msg("Hinweis",e,true);return;}
  for(u64 t=now_us()+3000000;vm_prep(i)>=0&&now_us()<t;)vm_tick();          // kleine Festplatten sind gleich fertig
  sel=i;snprintf(note,sizeof note,"%s ist angelegt. Mit S startest du die VM, mit C öffnest du die Konsole.",n);notea=A_OK;}
static int pickdisk(void){con_box(10,8,60,7,A_DLG,"Festplatte vergrößern");return pick2(11,"Welche","die erste","die zweite");}
static void second(int i){                          // zweite Festplatte und zweite Netzwerkkarte
  struct vmcfg*d=&store.dsk[i];struct nic2*n=&store.nic2[i];const char*nm=store.vm[i].name,*e=0;
  con_box(6,8,68,9,A_DLG,"Zweitgeräte");if(d->used)con_printf(9,10,A_DLG,"F = zweite Festplatte löschen (%lu MB)",d->disk_sect/2048);else con_put(9,10,A_DLG,"F = zweite Festplatte hinzufügen");
  con_printf(9,12,A_DLG,n->on?"K = zweite Netzwerkkarte entfernen (%s)":"K = zweite Netzwerkkarte hinzufügen",n->net?store.vnet[n->net-1].name:"Hausnetz");con_put(9,14,A_DLG,"Esc = zurück");con_cursor(-1,0);con_render();
  int q;do q=up(getkey(0));while(q!='F'&&q!='K'&&q!=27);if(q==27)return;
  if(q=='K'){bool on=!n->on;if(!(e=vm_nic2(i,on,0)))snprintf(note,sizeof note,"%s hat jetzt %s.",nm,on?"zwei Netzwerkkarten, die zweite im Hausnetz":"eine Netzwerkkarte");}
  else if(d->used){if(!confirm("Zweite Festplatte löschen","Ihr Inhalt geht verloren, die erste bleibt erhalten. Fortfahren?"))return;if(!(e=vm_disk2(i,0)))snprintf(note,sizeof note,"%s hat jetzt eine Festplatte.",nm);}
  else{char b[9]="1024";con_box(6,8,68,9,A_DLG,"Zweite Festplatte");if(!ask(10,"Größe in MB",b,9,true))return;u32 m=num(b);if(!(e=m<16?"Die Festplatte braucht mindestens 16 MB.":vm_disk2(i,m)))snprintf(note,sizeof note,"%s bekommt eine zweite Festplatte.",nm);}
  if(e)strlcpy(note,e,sizeof note);notea=e?0x0E:A_OK;}
static void snapview(int i){int s=0;char m[80]="";struct vmcfg*c=&store.vm[i];
  for(;;){int id[8],n=0;for(int k=-1;n<8&&(k=snap_newest(i,k<0?~0u:snaps[k].seq))>=0;)id[n++]=k;if(s>=n)s=n?n-1:0;
    header("Snapshots");con_printf(2,2,0x1F,"%s: jeder Snapshot reserviert %lu MB",c->name,(snap_size(c->disk_sect)+(store.dsk[i].used?snap_size(store.dsk[i].disk_sect):0))/2048);
    for(int k=0;k<n;k++){struct snap*p=&snaps[id[k]];u32 pt=clock_local(p->time),d=pt%86400;u8 a=k==s?0x3F:A_TXT;con_fill(0,4+k,COLS,1,a);u32 z=pt/86400+719468,e=z/146097,o=z%146097,y=(o-o/1460+o/36524-o/146096)/365,q=o-(365*y+y/4-y/100),w=(5*q+2)/153,mo=w<10?w+3:w-9;
      con_printf(2,4+k,a,"%-34s %02u.%02u.%u  %02u:%02u%s",p->name,q-(153*w+2)/5+1,mo,y+e*400+(mo<3),d/3600,d/60%60,snap_mem(id[k])?"  mit RAM":"");}
    if(!n)con_put(2,4,A_TXT,"Noch kein Snapshot. Mit N hältst du den Stand der Festplatte fest.");
    int j=vm_prep(i);if(j>=0)con_printf(2,ROWS-3,A_OK,"In Arbeit, %d %%",j);else if(snap_pct(i)>=0)con_printf(2,ROWS-3,A_OK,"Snapshot mit Arbeitsspeicher entsteht, %d %%",snap_pct(i));else if(!m[0]&&snap_err(i)[0])con_put(2,ROWS-3,0x0E,snap_err(i));else if(m[0])con_put(2,ROWS-3,0x0E,m);
    struct plan*pl=&store.plan[i];if(pl->days){char d[24]="";static const char*const wd[]={"Mo","Di","Mi","Do","Fr","Sa","So"};int o=0;for(int k=0;k<7;k++)if(pl->days>>k&1)o+=snprintf(d+o,sizeof d-o,"%s%s",o?" ":"",wd[k]);
      con_printf(2,13,A_TXT,"Zeitplan: %s um %02u:%02u, %u bleiben erhalten",pl->days==127?"täglich":d,pl->hour,pl->min,pl->keep);}
    {u32 t=clock_local(clock_sec())%86400;con_printf(2,14,A_DIM,"Uhr des Hosts: %02u:%02u",t/3600,t/60%60);}
    static const char*const f[]={"N","Neu","Z","Zurücksetzen","D","Löschen","P","Zeitplan","Esc","zurück",0};footer(f);con_cursor(-1,0);con_render();
    u64 end=now_us()+400000;int k=0;while(!k&&now_us()<end){input_poll();k=key_get();vm_tick();}if(!k)continue;if(k<128)k=up(k);m[0]=0;const char*e=0;
    if(k==27)return;if(k==K_UP&&s)s--;if(k==K_DOWN&&s<n-1)s++;
    if(k=='N'){char b[33];snprintf(b,33,"stand-%d",n+1);con_box(10,8,60,5,A_DLG,"Neuer Snapshot");if(ask(10,"Name",b,33,false)){bool r=vm_state(i)==VM_RUN&&confirm("Laufende VM","Arbeitsspeicher mit festhalten?");e=r?snap_ram(i,b):snap_new(i,b);if(r&&!e)strlcpy(m,"Der Snapshot entsteht, die VM läuft dabei weiter.",sizeof m);}}
    if(k=='P'){char b[6]="02:00",g[3]="3";if(pl->days){snprintf(b,6,"%02u:%02u",pl->hour,pl->min);snprintf(g,3,"%u",pl->keep);}con_box(6,8,68,9,A_DLG,"Snapshots nach Zeitplan");con_put(9,14,A_DLG,"Mit „aus“ endet der Zeitplan. Wochentage wählst du im Browser.");
      if(ask(10,"Täglich um",b,6,I_TIME)){char*z=strstr(b,":");if(b[0]=='a')e=snap_setplan(i,0,0,0,1);else if(!z||!z[1]||strstr(z+1,":")||strstr(b,"a")||strstr(b,"u")||strstr(b,"s"))e="Bitte eine Uhrzeit wie 02:00 eingeben.";else if(ask(12,"Behalten (1 bis 7)",g,3,true)){*z=0;e=snap_setplan(i,pl->days?pl->days:127,num(b),num(z+1),num(g));}}}
    if(k=='Z'&&n&&confirm("Zurücksetzen","Alles, was danach gespeichert wurde, geht verloren. Fortfahren?")){bool r=snap_mem(id[s])&&confirm("Arbeitsspeicher","Auch den Arbeitsspeicher zurückholen?");e=snap_revert(i,id[s],r);if(r&&!e)strlcpy(m,"Danach setzt du die VM in der Übersicht mit S fort.",sizeof m);}
    if(k=='D'&&n&&confirm("Snapshot löschen","Der aktuelle Stand der VM bleibt erhalten. Fortfahren?"))e=snap_delete(i,id[s]);
    if(e)strlcpy(m,e,sizeof m);}}
static bool confirm(const char*t,const char*q){con_box(8,9,64,7,A_DLG,t);con_put(11,11,A_DLG,q);con_put(11,13,A_DLG,"J = ja    N = nein");con_render();for(;;){int k=up(getkey(0));if(k=='J'||k=='Y')return true;if(k=='N'||k==27)return false;}}
static void logview(void){header("Systemprotokoll");int n=0;char*p=klog+klog_len;while(p>klog&&n<=ROWS-3)if(*--p=='\n')n++;if(p>klog)p++;
  int y=1;while(*p&&y<ROWS-1){char l[81];int i=0;while(*p&&*p!='\n'){if(i<79)l[i++]=*p;p++;}if(*p)p++;l[i]=0;con_put(0,y++,A_TXT,l);}
  static const char*const k[]={"Esc","zurück",0};footer(k);con_render();getkey(0);}
static void move(int d){for(int i=sel+d;i>=0&&i<MAXVM;i+=d)if(store.vm[i].used){sel=i;return;}}
static void run_host(void){
  if(!live&&store_blk)autostart_begin();
  while(sel<MAXVM-1&&!store.vm[sel].used)sel++;if(!store.vm[sel].used)sel=0;
  for(;;){int k=getkey(draw_main);note[0]=0;notea=A_TXT;bool u=store.vm[sel].used;
    if(k<128)k=up(k);
    switch(k){
    case K_UP:move(-1);break;case K_DOWN:move(1);break;case 'N':draw_main();new_vm();break;
    case 'S':if(u){const char*e=vm_start(sel);if(e){strlcpy(note,e,sizeof note);notea=vm_prep(sel)>=0?A_OK:0x0C;}}break;
    case 'X':if(u&&vm_state(sel)!=VM_OFF){int i=sel;con_box(8,9,64,9,A_DLG,"VM ausschalten");con_put(11,11,A_DLG,"H = herunterfahren, das Gastsystem beendet sich selbst");con_put(11,12,A_DLG,"F = anhalten, S setzt sie an derselben Stelle fort");con_put(11,13,A_DLG,"A = sofort ausschalten, wie beim Ziehen des Netzsteckers");con_put(11,15,A_DLG,"Esc = zurück");con_render();
      int q;do q=up(getkey(0));while(q!='H'&&q!='A'&&q!='F'&&q!=27);if(q=='A'&&vm_state(i)!=VM_OFF)vm_stop(i);
      if(q=='H'||q=='F'){const char*e=q=='H'?vm_shutdown(i):vm_suspend(i,false);if(e){strlcpy(note,e,sizeof note);notea=0x0E;}}}
      else if(u&&sus_state(sel)==SUS_HELD&&confirm("Zustand verwerfen","Die VM startet danach neu, wie nach einem Stromausfall. Fortfahren?")){const char*e=sus_discard(sel);if(e){strlcpy(note,e,sizeof note);notea=0x0E;}}break;
    case 'C':case '\r':if(u&&vm_state(sel)!=VM_OFF)console(sel);else if(u)strlcpy(note,sus_state(sel)==SUS_HELD?"Die VM ist angehalten. Mit S setzt du sie fort.":"Die VM ist aus. Mit S startest du sie.",sizeof note);break;
    case 'A':if(u){store.vm[sel].autostart^=1;if(!store_save()){strlcpy(note,"Speichern fehlgeschlagen.",sizeof note);notea=0x0C;}}break;
    case 'D':if(u){if(vm_state(sel)==VM_RUN||sus_state(sel)>SUS_HELD){strlcpy(note,"Bitte die VM zuerst mit X ausschalten.",sizeof note);break;}
      if(confirm("VM löschen",store.dsk[sel].used?"Die VM und ihre beiden Festplatten werden gelöscht. Fortfahren?":"Die VM und ihre Festplatte werden gelöscht. Fortfahren?")){vm_delete(sel);sel=0;while(sel<MAXVM-1&&!store.vm[sel].used)sel++;if(!store.vm[sel].used)sel=0;}}break;
    case 'I':isos();break;
    case 'M':if(u){if(!store.vm[sel].disk_sect)strlcpy(note,"Diese VM hat keine Festplatte.",sizeof note);else snapview(sel);}break;
    case 'K':if(u){char b[20];snprintf(b,20,"%.13s-kopie",store.vm[sel].name);con_box(10,8,60,5,A_DLG,"VM klonen");const char*e=0;if(ask(10,"Name",b,20,false)){int j=vm_clone(sel,b,&e);if(j<0){strlcpy(note,e,sizeof note);notea=0x0E;}else{sel=j;snprintf(note,sizeof note,"%s ist angelegt und wird kopiert.",b);notea=A_OK;}}}break;
    case 'U':if(u){char b[20];strlcpy(b,store.vm[sel].name,20);con_box(10,8,60,5,A_DLG,"VM umbenennen");if(ask(10,"Neuer Name",b,20,false)){const char*e=vm_rename(sel,b);if(e){strlcpy(note,e,sizeof note);notea=0x0E;}}}break;
    case 'G':if(u){struct vmcfg*v=&store.vm[sel];int d2=store.dsk[sel].used?pickdisk():0;if(d2<0)break;char b[9];snprintf(b,9,"%lu",dcfg(sel+d2*MAXVM)->disk_sect/2048);con_box(6,8,68,8,A_DLG,"Festplatte vergrößern");con_put(9,12,A_DLG,"Danach vergrößerst du im Gastsystem noch die Partition.");con_put(9,13,A_DLG,"Verkleinern ist nicht möglich.");
      if(ask(10,"Neue Größe in MB",b,9,true)){const char*e=vm_grow(sel,d2,num(b));if(e){strlcpy(note,e,sizeof note);notea=0x0E;}else{snprintf(note,sizeof note,"Die Festplatte von %s wird vergrößert.",v->name);notea=A_OK;}}}break;
    case 'Z':if(u)second(sel);break;
    case 'E':if(u){struct vmcfg*v=&store.vm[sel];if(!v->fw){strlcpy(note,"Diese VM nutzt das mitgelieferte Linux und hat kein CD-Laufwerk.",sizeof note);break;}
      int q=v->iso;do q=(q+1)%(MAXISO+1);while(q&&store.iso[q-1].used!=1);v->iso=q;store_save();vm_media(sel);snprintf(note,sizeof note,"CD-Laufwerk von %s: %s",v->name,q?store.iso[q-1].name:"leer");notea=A_OK;}break;
    case 'L':logview();break;case 'W':netview();break;
    case 'P':case 'R':{const char*t=k=='P'?"Host ausschalten":"Host neu starten";int q='H';if(!vm_running()){if(!confirm(t,"Fortfahren?"))break;}
      else{con_box(8,9,64,9,A_DLG,t);con_put(11,11,A_DLG,"H = laufende VMs vorher herunterfahren");con_put(11,12,A_DLG,"F = laufende VMs anhalten, sie laufen danach weiter");con_put(11,15,A_DLG,"Esc = zurück");con_render();do q=up(getkey(0));while(q!='H'&&q!='F'&&q!=27);if(q==27)break;}
      host_end(k=='P'?HE_OFF:HE_REBOOT,q=='F');while(host_ending()){con_box(8,9,64,7,A_DLG,"Host wird beendet");con_printf(11,11,A_DLG,"Noch %d VMs in Arbeit ... ",vm_running());con_put(11,13,A_DLG,"Enter = nicht länger warten");con_cursor(-1,0);con_render();
        input_poll();if(key_get()=='\r')host_end_now();vm_tick();}
      msg("Hinweis","Bitte den Rechner jetzt von Hand ausschalten.",false);}break;
    }}}

// ---- Installation
static void iprog(const char*t,u64 d,u64 n){con_box(8,9,64,7,A_DLG,"Installation");con_put(11,11,A_DLG,t);int w=(int)(d*50/n);for(int i=0;i<50;i++)con_cell(11+i,13,i<w?0xDB:0xB0,A_DLG);con_printf(63,13,A_DLG,"%3lu %%",d*100/n);con_render();}
static void installer(void){
  int img=-1;for(int i=0;i<boot.nmod;i++)if(!strcmp(boot.mod[i].name,"system-image"))img=i;
  int s=0;static const char*const kl[]={"Deutsch (QWERTZ)","US-Englisch (QWERTY)"};
  struct blk*tg[16];int nt=0;for(int i=0;i<nblks;i++)if(blks[i]->kind==BK_DISK)tg[nt++]=blks[i];   // nie auf USB-Sticks installieren
  for(;;){
    header("Installation");con_put(3,2,A_HDR&15,"Willkommen bei KernVisor");
    con_put(3,4,A_TXT,"Der Hypervisor wird auf einen Datenträger dieses Rechners installiert.");
    con_put(3,6,A_DIM,"Virtualisierung:");con_put(20,6,hw?A_OK:0x0C,hw?hw->name:hw_why);
    con_put(3,7,A_DIM,"Tastatur:");con_put(20,7,A_TXT,kl[kbd_layout]);
    con_put(3,9,A_TXT,nt?"Wähle den Zieldatenträger:":"Es wurde kein SATA- oder NVMe-Datenträger gefunden.");
    for(int i=0;i<nt;i++){u8 a=i==s?0x3F:A_TXT;con_fill(3,11+i,74,1,a);con_printf(4,11+i,a,"%d  %-5s%-40s%7lu.%lu GB %s",i+1,tg[i]->bus,tg[i]->model,tg[i]->sectors*512/1000000000,tg[i]->sectors*512/100000000%10,store_present(tg[i])?store_stale(tg[i])?"alter Stand":"KernVisor":blk_has_data(tg[i])?"mit Daten":"leer");}
    static const char*const k[]={"Pfeile","Auswahl","Enter","Installieren","T","Tastatur","L","Log","P","Ausschalten",0};footer(k);con_cursor(-1,0);con_render();
    int c=getkey(0);if(c<128)c=up(c);
    if(c==K_UP&&s)s--;if(c==K_DOWN&&s<nt-1)s++;if(c=='T')kbd_layout^=1;if(c=='L')logview();if(c=='P'){host_poweroff();}
    if(c!='\r'||!nt)continue;
    if(img<0){msg("Hinweis","Das Systemabbild fehlt auf diesem Medium.",true);continue;}
    if(!hw&&!confirm("Hinweis","Ohne Virtualisierung starten hier keine VMs. Fortfahren?"))continue;
    struct blk*b=tg[s];const char*e=0;
    if(store_present(b)&&!store_stale(b)){
      con_box(6,8,68,9,A_DLG,"KernVisor ist hier bereits installiert");con_put(9,10,A_DLG,"A = aktualisieren, VMs und ISOs bleiben erhalten");con_put(9,12,A_DLG,"N = neu installieren, alle Daten werden gelöscht");con_put(9,14,A_DLG,"Esc = zurück");con_render();
      int q;do q=up(getkey(0));while(q!='A'&&q!='N'&&q!=27);if(q==27)continue;
      if(q=='A'){header("Aktualisierung");struct blk*m=store_partner(b);if(!install_to(b,(u8*)boot.mod[img].start,boot.mod[img].end-boot.mod[img].start,kbd_layout,true,iprog,&e)||(m&&!install_to(m,(u8*)boot.mod[img].start,boot.mod[img].end-boot.mod[img].start,kbd_layout,true,iprog,&e)))msg("Aktualisierung nicht abgeschlossen",e,true);
        else{msg("Aktualisierung abgeschlossen","Bitte das Installationsmedium entfernen. Neustart mit Enter.",false);host_reboot();}continue;}}
    con_box(6,8,68,11,A_ERR,"Alle Daten auf diesem Datenträger werden gelöscht");
    con_printf(9,10,A_ERR,"%s %s",b->bus,b->model);con_printf(9,11,A_ERR,"%lu.%lu GB, Anschluss %d",b->sectors*512/1000000000,b->sectors*512/100000000%10,b->port);
    con_put(9,13,A_ERR,"Zum Bestätigen LOESCHEN eintippen und Enter drücken.");con_put(9,17,A_ERR,"Esc = zurück, ohne etwas zu verändern");
    char t[12]="";int n=0;bool go=false;
    for(;;){con_fill(9,15,12,1,A_INP);con_put(9,15,A_INP,t);con_cursor(9+n,15);con_render();int q=getkey(0);if(q==27)break;
      if(q=='\r'){if(!strcmp(t,"LOESCHEN")){go=true;break;}n=0;t[0]=0;continue;}
      if(q==8){if(n)t[--n]=0;}else if(q>32&&q<127&&n<10){t[n++]=up(q);t[n]=0;}}
    con_cursor(-1,0);if(!go)continue;
    header("Installation");
    if(!install_to(b,(u8*)boot.mod[img].start,boot.mod[img].end-boot.mod[img].start,kbd_layout,false,iprog,&e)){kprintf("Installation: %s\n",e);msg("Installation nicht abgeschlossen",e,true);store_blk=0;continue;}
    msg("Installation abgeschlossen","Bitte das Installationsmedium entfernen. Neustart mit Enter.",false);host_reboot();
  }}
static void drv(struct pcidev*d){
  static bool in;if(!in)in=strstr(boot.cmdline,"mode=install")!=0;if(d->cls>>8==0x0200){if(!in)nic_probe(d);return;}
  if(d->cls==0x010601)ahci_probe(d);else if(d->cls==0x010802)nvme_probe(d);else if(d->cls>>8==0x0C03)xhci_probe(d);
  else if(d->cls>>8==0x0104)kprintf("Hinweis: RAID-Controller %04x:%04x gefunden. Bitte in der Firmware auf AHCI stellen.\n",d->vendor,d->device);}
void kmain(u32 magic,u64 mbi){
  if(magic!=0x36D76289)for(;;)asm volatile("hlt");
  lock(&kl);
  mem_init(mbi);con_init();cpu_init();
  kprintf("KernVisor " KV_VERSION " startet\n%s\nArbeitsspeicher: %lu MB\n",cpu_name,mem_total()>>20);
  acpi_init();timer_init();hw_init();input_init();pci_scan(drv);usb_start();
  bool inst=strstr(boot.cmdline,"mode=install")!=0;live=strstr(boot.cmdline,"mode=live")!=0;
  if(!inst&&!live){if(store_find()){kbd_layout=store.layout&1;kprintf("Datenspeicher gefunden: %s\n",store_blk->model);flash_recover();}else kprintf("Kein Datenspeicher gefunden\n");}
  if(!inst)net_init();
  if(inst&&!hw)udelay(500000);
  if(!inst)smp_init();
  con_early=false;key_get();
  if(inst)installer();run_host();}
