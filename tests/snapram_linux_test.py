"""Snapshot mit Arbeitsspeicher mit einem fertig installierten Ubuntu unter Last (Vorbereitung aus suspend_linux_test.py).
Aufruf: snapram_linux_test.py <Datenträgerabbild> <virtio|ide> [uefi]   Das Abbild wird verändert, also eine Kopie verwenden. Mit KV_SMP und KV_VCPU mehrere Prozessoren."""
import sys,struct,zlib
def wachsen(p,mb):                                 # der Datenspeicher des Abbilds ist für Snapshots zu klein: Größe im Verwaltungsblock ändern
    with open(p,'r+b') as f:
        f.seek(0,2);f.truncate(f.tell()+(mb<<20));a=[]
        for c in(0,8):f.seek((135168+c)*512);a.append(bytearray(f.read(4096)))
        for c,b in zip((0,8),a):
            z=struct.unpack_from('<I',b,8)[0];struct.pack_into('<I',b,8,0);n=next(n for n in range(4096,1000,-4) if zlib.crc32(b[:n])==z)      # je nach Version verschieden lang
            struct.pack_into('<Q',b,16,struct.unpack_from('<Q',b,16)[0]+mb*2048);struct.pack_into('<I',b,8,zlib.crc32(b[:n]));f.seek((135168+c)*512);f.write(b)
wachsen(sys.argv[1],16384);src=open('suspend_linux_test.py').read();exec(src[:src.index("CS='cat")])
CS='cat /sys/devices/system/clocksource/clocksource0/current_clocksource';UHR=back(CS,60).strip();ck('läuft vor dem Snapshot',good())
def snap(n):
    r=req('POST',f'/api/vm?op=snap&i=0&name={n}&mem=1',b'').decode();t=time.time()
    while time.time()-t<300 and 'sn' in S():time.sleep(.3)
    print('      ',r,f'{time.time()-t:.0f} s',re.findall('Arbeitsspeicher in .*',req('GET','/api/log').decode())[-1:]);return any(s['name']==n and s['m'] for s in S()['snaps']) and S()['state']==1
def rev(n):
    req('POST','/api/vm?op=stop&i=0',b'');s=next(s['s'] for s in S()['snaps'] if s['name']==n);r=req('POST',f'/api/vm?op=revert&i=0&s={s}&mem=1',b'').decode();t=time.time()
    while time.time()-t<300 and S()['prep']>=0:time.sleep(.3)
    print('      ',r,f'{time.time()-t:.0f} s');ok=S()['sus']==1;start();return ok and until_run()
def until_run():
    t=time.time()
    while time.time()-t<120 and S()['state']!=1:time.sleep(.3)
    return S()['state']==1
ck('Snapshot',snap('eins'));ck('läuft danach weiter',good());ck('Änderung nach dem Snapshot',sh('echo neu > ~/danach; sync; cat ~/danach','neu'))
ck('zurückgesetzt und fortgesetzt',rev('eins'));ck('alles läuft weiter',good());ck('die Änderung ist weg',sh('ls ~/danach','No such'))
ck('zweiter Snapshot',snap('zwei'));ck('zurückgesetzt und fortgesetzt',rev('zwei'));ck('zurück zum ersten',rev('eins'));ck('alles läuft weiter',good())
ck('keine Fehler im Kernelprotokoll, gleiche Uhr',sh('dmesg | grep -i -e "i/o error" -e "ata.*exception" -e "nobody cared" -e "tx unit hang" -e "call trace" -e "soft lockup" -e "rcu.*stall" -e "clocksource.*unstable" -e "time went backwards" -e "ext4-fs error" | tail -n 5; echo ENDE; '+CS,rf'^ENDE\s+{UHR}\s') and UHR!='');print(last)
if not U:keys('exit\n')
req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());start();ck('danach normaler Start',user());q.kill();print('Fehler:',bad);sys.exit(bad>0)
