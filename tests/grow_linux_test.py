"""Festplatte eines fertig installierten Ubuntu (aus ubuntu_test.py) vergrößern und den Platz im Gastsystem nutzen.
Aufruf: grow_linux_test.py <Datenträgerabbild>   Das Abbild wird verändert, also eine Kopie verwenden."""
import sys;src=open('acpi_test.py').read();exec(src[src.index('from h import'):src.index("if not PART:\n    start();")])
def sh(c,p,t=60):
    keys('clear\n');keys(c+'; echo EN""DE\n');ok=see(r'(?m)^ENDE',t);r=look('/tmp/ac.png').rstrip();print(r,flush=True);return ok and re.search(p,r)
s=S();old=s['disk'];x=json.loads(req('GET','/api/state'));print('vorher',old,'frei',x['dsfree']);new=old+min(1024,x['dsfree']-64)
start();ck('Ubuntu startet',user());keys('sudo -s\n');see('password for',9);keys('test\n');time.sleep(2)
r=sh('lsblk /dev/vda; df -h / | tail -1','disk');ck('Ausgangslage',r);keys('exit\n');req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off())
print(req('POST',f'/api/vm?op=grow&i=0&to={new}',b'').decode());e=time.time()+400
while S()['prep']>=0 and time.time()<e:time.sleep(1)
ck(f'Festplatte hat {new} MB',S()['disk']==new);start();ck('Ubuntu startet danach',user());keys('sudo -s\n');see('password for',9);keys('test\n');time.sleep(2)
ck('Partition und Dateisystem vergrößert',sh('for p in 2 5; do echo ", +" | sfdisk -q --no-reread --force -N $p /dev/vda; done; partx -u /dev/vda; resize2fs /dev/vda5; lsblk /dev/vda; df -m / | tail -1; echo ERG $(( $(df -m / | tail -1 | tr -s " " | cut -d" " -f2) > '+str(int(old*.9)+(new-old)//2)+' ))','ERG 1',90))
ck('Dateisystem ohne Fehler im Protokoll',sh('dmesg | grep -c -i -e "ext4-fs error" -e "i/o error"',r'(?m)^0$'));req('POST','/api/vm?op=down&i=0',b'');ck('Herunterfahren',off());q.kill();print('Fehler:',bad);sys.exit(bad>0)
