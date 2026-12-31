// Gemeinsames der USB-Treiber: xhci.c (Geräte, Hubs, USB 3) und usb2.c (EHCI, UHCI, OHCI)
#pragma once
#include "kv.h"
struct trb{u32 a,b,c,d;};
struct ring{struct trb*t;u32 i;u32 cyc;};
struct hc;struct kbd{bool on;int slot,port,dci;struct ring ep0,in;u8*rep;u8 prev[8];u8 rk;u64 rt;int ivl,mps;bool stor;struct ring out;int dco;struct blk*b;u32 tag;struct hc*h;u8*xb;
  int spd,depth;u32 route;u8 tts,ttp;struct kbd*up;int upp;                        // Ort: Anschluss upp am Hub up (0: direkt am Controller), tts und ttp: Übersetzer für langsame Geräte hinter einem schnellen Hub
  bool hub,lost,armed;int np;u16 seen,chg,late;u8 tries[16];u64 born;u8*pg;                                  // Hub: Zahl der Anschlüsse, belegte Anschlüsse, gemeldete Änderungen, Anschlüsse kurz nach dem Einstecken
  u8 eps,adr,mp0,tgi,tgo;int mi,mo;};                                              // nur usb2.c: eingehängte Endpunkte, Adresse, Paketgrößen, Umschaltbits (UHCI)
#define ND 24
struct uops{const char*nm;
  int(*st)(struct hc*,int p);                      // Anschluss: Bit 0 belegt, Bit 1 seit dem letzten Zurücksetzen gewechselt
  int(*rst)(struct hc*,int p);                     // zurücksetzen, liefert das Tempo wie bei xHCI (1 voll, 2 langsam, 3 schnell), 0: nichts zu tun
  void(*ep)(struct hc*,struct kbd*,int e,bool on); // Endpunkt einhängen oder aushängen: 0 Steuerung, 1 Eingang, 2 Ausgang
  int(*ctrl)(struct hc*,struct kbd*,u8*setup,u16 len,void*buf);
  int(*bulk)(struct hc*,struct kbd*,bool in,void*d,u32 n);
  void(*arm)(struct hc*,struct kbd*);int(*done)(struct hc*,struct kbd*);};         // Abfrage starten; fertig? 0 nein, 1 ja, -1 Fehler
struct hc{u64 op,rt,db;int ports,cs;u64*dcbaa;struct ring cmd;struct trb*ev;u32 ei,ec;struct kbd k[ND];u64 tmo;u8 pdone[256],tries[256];u64 next;
  u64 waitp;u32 ws,wd;struct trb got;bool have;
  const struct uops*o;u8 la;int ncc;u8*sk;u8*td;};                                 // o: 0 bei xHCI; zuletzt vergebene Adresse, Zahl der Begleiter, Gerüst der Listen, Übertragungen
bool u2_open(struct hc*,struct kbd*); void u2_mps(struct hc*,struct kbd*,int m); void u2_conf(struct hc*,struct kbd*); void u2_close(struct hc*,struct kbd*);
int u2_ctrl(struct hc*,struct kbd*,u8,u8,u16,u16,u16,void*); int u2_bulk(struct hc*,struct kbd*,bool in,void*,u32);
struct hc*ehci_new(struct pcidev*); struct hc*uhci_new(struct pcidev*); struct hc*ohci_new(struct pcidev*);
