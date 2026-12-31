#!/usr/bin/env python3
"""Baut die SMBIOS-/DMI-Tabellen der Gäste als C-Datei. OVMF und SeaBIOS lesen sie
über die fw-cfg-Dateien etc/smbios/smbios-anchor und etc/smbios/smbios-tables und
reichen sie an das Gastsystem weiter (unter Linux /sys/class/dmi/id, unter Windows
z. B. msinfo32 und die Systemverwaltung). Aufruf: mksmbios.py <kv.h> <Ziel.h>

Zeichenketten und damit alle Längen stehen schon hier fest; je VM ersetzt der Kern
nur wenige Felder fester Breite (Arbeitsspeicher, Kernzahl) an bekannten Stellen."""
import struct,sys,re
kvh,out=sys.argv[1:]
ver=re.search(r'KV_VERSION +"([^"]*)"',open(kvh).read()).group(1)
maj=int(ver.split('.')[0] or 0);mino=int((ver.split('.')+['0'])[1] or 0)

tab=bytearray();offs={};maxlen=0
def rec(typ,handle,fields,strings,mark=None):
    """Eine SMBIOS-Struktur: Kopf + fester Bereich + Zeichenketten (doppelte Null am Ende)."""
    global maxlen
    base=len(tab)
    if mark:
        for name,rel in mark.items():offs[name]=base+rel
    tab.extend(bytes([typ,4+len(fields),handle&0xFF,handle>>8]));tab.extend(fields)
    if strings:
        for s in strings:tab.extend(s.encode()+b'\0')
        tab.append(0)
    else:tab.extend(b'\0\0')
    maxlen=max(maxlen,len(tab)-base)

# Typ 0: BIOS. Flags: PCI, auswählbares Boot, Boot von CD, EDD. Erweiterung 1: ACPI; 2: UEFI + virtuelle Maschine.
rec(0,0x0000,
    struct.pack('<BBHBBQBBBBBB',1,2,0xE800,3,0,
                (1<<7)|(1<<11)|(1<<15)|(1<<19),0x01,(1<<3)|(1<<4),maj,mino,0xFF,0xFF),
    ['KernVisor','KernVisor '+ver,'12/29/2026'])
# Typ 1: System (feste Kennung).
uuid=bytes([0x4B,0x56,0x49,0x53,0x00,0x52,0x00,0x56,0x4D,0x00,0x01,0x02,0x03,0x04,0x05,0x06])
rec(1,0x0100,
    struct.pack('<BBBB',1,2,3,4)+uuid+struct.pack('<BBB',6,0,5),
    ['KernVisor','KernVisor Virtual Machine','KernVisor '+ver,'KV-VM-0001','KernVisor'])
# Typ 2: Hauptplatine.
rec(2,0x0200,
    struct.pack('<BBBBBBBHBB',1,2,0,0,0,0x09,0,0x0300,0x0A,0),
    ['KernVisor','KernVisor Mainboard'])
# Typ 3: Gehäuse (Desktop, alle Zustände sicher).
rec(3,0x0300,
    struct.pack('<BBBBBBBBBIBBBB',1,0x03,0,0,0,0x03,0x03,0x03,0x03,0,0,0,0,0),
    ['KernVisor'])
# Typ 4: Prozessor (zentral, 64-Bit-fähig). Kernzahl an 0x23..0x25 setzt der Kern je VM.
rec(4,0x0400,
    struct.pack('<BBBB8sBBHHHBBHHHBBBBBBHH',
                1,0x03,0x01,2,b'\0'*8,3,0,0,0,0,0x41,0x01,
                0xFFFF,0xFFFF,0xFFFF,0,0,0,1,1,1,0x0004,0),
    ['CPU 1','KernVisor','KernVisor vCPU'],
    mark={'CORE':0x23})
# Typ 16: Speicher-Array. Höchstkapazität (KB) an 0x07 setzt der Kern je VM.
rec(16,0x1000,
    struct.pack('<BBBIHHQ',0x03,0x03,0x03,0,0xFFFE,1,0),
    [],mark={'CAP':0x07})
# Typ 17: Speicherbaustein. Größe (MB) an 0x0C setzt der Kern je VM.
rec(17,0x1100,
    struct.pack('<HHHHHBBBBBHHBBBBBIH',
                0x1000,0xFFFE,0xFFFF,0xFFFF,0,0x09,0,1,0,0x12,0x0080,0,2,0,0,0,0,0,0),
    ['DIMM 0','KernVisor'],
    mark={'SIZE':0x0C})
# Typ 32: Startinformation (kein Fehler).
rec(32,0x2000,struct.pack('<6sB',b'\0'*6,0),[])
# Typ 127: Ende.
rec(127,0x7F00,b'',[])
nstruct=9

# Einsprungpunkt _SM_ (31 Byte), SMBIOS 2.8; beide Prüfsummen fest eingerechnet.
anchor=bytearray(struct.pack('<4sBBBBHB5s5sBHIHB',
    b'_SM_',0,0x1F,2,8,maxlen,0,b'\0'*5,b'_DMI_',0,len(tab),0,nstruct,0x28))
cs=lambda b,a,n:(-sum(b[a:a+n]))&0xFF
anchor[0x15]=cs(anchor,0x10,0x0F)   # _DMI_-Prüfsumme zuerst, da sie in die _SM_-Prüfsumme eingeht
anchor[4]=cs(anchor,0,0x1F)

with open(out,'w') as o:
    o.write('// erzeugt von guest/mksmbios.py\n')
    o.write('static const u8 sm_anchor[]={%s};\n'%','.join(map(str,anchor)))
    o.write('static const u8 sm_tables[]={%s};\n'%','.join(map(str,tab)))
    o.write('#define SM_T4_CORE %du\n'%offs['CORE'])
    o.write('#define SM_T16_CAP %du\n'%offs['CAP'])
    o.write('#define SM_T17_SIZE %du\n'%offs['SIZE'])
