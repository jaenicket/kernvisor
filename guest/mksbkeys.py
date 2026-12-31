#!/usr/bin/env python3
"""Zieht die Schlüssel für Secure Boot (PK, KEK, db, dbx) aus der Vorlage des Ubuntu-Pakets ovmf. Aufruf: mksbkeys.py <OVMF_VARS_4M.ms.fd> <Ziel>"""
import struct,sys
p=open(sys.argv[1],'rb').read();v={};o=0x64
while p[o:o+2]==b'\xaa\x55':
    n,d=struct.unpack_from('<II',p,o+36);k=60+n+d
    if p[o+2]==0x3F:v[p[o+60:o+58+n].decode('utf-16le')]=p[o:o+k]+bytes(-k%4)
    o+=(k+3)&~3
b=b''.join(v[n] for n in('PK','KEK','db','dbx','SecureBootEnable'));assert b[-4:-3]==b'\1' or v['SecureBootEnable'][60+34:][:1]==b'\1'
open(sys.argv[2],'wb').write(b)
