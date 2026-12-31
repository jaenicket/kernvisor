#!/usr/bin/env python3
"""Baut die ACPI-Tabellen der Gäste samt Ladeanweisungen für SeaBIOS als C-Datei. Aufruf: mkacpi.py <dsdt.asl> <Ziel.h>"""
import struct,subprocess,sys,tempfile
asl,out=sys.argv[1:]
def table(sig,rev,body):return bytearray(struct.pack('<4sIBB6s8sI4sI',sig,36+len(body),rev,0,b'KERNVI',b'KERNVISR',1,b'KVIS',1)+body)
def build(tpm):
    """Alle Tabellen einer VM, mit oder ohne TPM"""
    with tempfile.TemporaryDirectory() as t:
        r=subprocess.run(['iasl']+['-D','MIT_TPM']*tpm+['-p',t+'/dsdt',asl],capture_output=True,text=True)
        if r.returncode:sys.exit(r.stdout+r.stderr)
        dsdt=bytearray(open(t+'/dsdt.aml','rb').read())
    dsdt[9]=0
    T,L=b'etc/acpi/tables',b'etc/acpi/rsdp';blob=bytearray();cmd=[];pos={}
    def put(n,b,al=16):
        blob.extend(bytes(-len(blob)%al));pos[n]=len(blob);blob.extend(b)
    gas=lambda space,bits,acc,adr:struct.pack('<BBBBQ',space,bits,0,acc,adr)
    facs=struct.pack('<4sIIIIIQB',b'FACS',64,0,0,0,0,0,1);put('FACS',facs+bytes(64-len(facs)),64)
    put('DSDT',dsdt)
    f=struct.pack('<IIBBHIBBBB',0,0,0,1,9,0,0,0,0,0)                                # SCI = IRQ 9, ACPI ist immer eingeschaltet
    f+=struct.pack('<IIIIIIII',0x600,0,0x604,0,0,0x608,0,0)+bytes([4,2,0,4,0,0,0,0])   # Ereignisse, Steuerung, Zeitgeber
    f+=struct.pack('<HHHHBBBBBHB',0xFFFF,0xFFFF,0,0,0,0,0,0,0x32,3,0)                 # keine tiefen Schlafzustände; PS/2 vorhanden
    f+=struct.pack('<I',1<<0|1<<2|1<<5|1<<8|1<<10)+gas(1,8,1,0xCF9)+bytes([6,0,0,1])   # Neustart über Port CF9
    f+=struct.pack('<QQ',0,0)+gas(1,32,2,0x600)+gas(0,0,0,0)+gas(1,16,2,0x604)+gas(0,0,0,0)*2+gas(1,32,3,0x608)+gas(0,0,0,0)*2
    fadt=table(b'FACP',4,f);assert len(fadt)==244,len(fadt);put('FACP',fadt);
    m=struct.pack('<II',0xFEE00000,1)+b''.join(struct.pack('<BBBBI',0,8,i,i,1) for i in range(8))+struct.pack('<BBBBII',1,12,0,0,0xFEC00000,0)                     # bis zu 8 Prozessoren (pcdev.c schaltet überzählige ab), ein I/O-APIC
    m+=struct.pack('<BBBBIH',2,10,0,0,2,0)+b''.join(struct.pack('<BBBBIH',2,10,0,i,i,0xD) for i in(9,10,11))+struct.pack('<BBBHB',4,6,0xFF,0,1)
    madt=table(b'APIC',3,m);put('APIC',madt);
    if tpm:t2=table(b'TPM2',4,struct.pack('<HHQI',0,0,0xFED40040,7)+bytes(12));put('TPM2',t2)     # Startart 7: CRB
    put('RSDT',table(b'RSDT',1,bytes(12 if tpm else 8)))
    rsdp=bytearray(struct.pack('<8sB6sBI',b'RSD PTR ',0,b'KERNVI',0,0))
    def alloc(n,al,z):cmd.append(struct.pack('<I56sIB',1,n,al,z))
    def ptr(df,off,val,size=4):                                                    # val: Lage innerhalb von etc/acpi/tables
        b=blob if df==T else rsdp;b[off:off+size]=val.to_bytes(size,'little');cmd.append(struct.pack('<I56s56sIB',2,df,T,off,size))
    def cks(df,off,start,n):cmd.append(struct.pack('<I56sIII',3,df,off,start,n))
    alloc(L,16,2);alloc(T,64,1)
    ptr(T,pos['FACP']+36,pos['FACS']);ptr(T,pos['FACP']+40,pos['DSDT']);ptr(T,pos['FACP']+140,pos['DSDT'],8);ptr(T,pos['RSDT']+36,pos['FACP']);ptr(T,pos['RSDT']+40,pos['APIC']);ptr(L,16,pos['RSDT'])
    if tpm:ptr(T,pos['RSDT']+44,pos['TPM2'])
    for n,l in(('DSDT',len(dsdt)),('FACP',244),('APIC',len(madt)),('RSDT',48 if tpm else 44))+((('TPM2',len(t2)),) if tpm else ()):cks(T,pos[n]+9,pos[n],l)
    cks(L,8,0,20)
    return pos['APIC']+44,blob,rsdp,b''.join(c+bytes(128-len(c)) for c in cmd)
with open(out,'w') as o:
    o.write('// erzeugt von guest/mkacpi.py\n')
    for x,tpm in(('ga',False),('gt',True)):                                    # gt: für VMs mit TPM
        cpus,*r=build(tpm);o.write('#define %s_CPUS %du\n'%(x.upper(),cpus))
        for n,b in zip(('tables','rsdp','loader'),r):o.write(f'static const u8 {x}_{n}[]={{{",".join(map(str,b))}}};\n')
