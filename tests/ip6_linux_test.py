"""IPv6 des Hosts mit einem echten Linux als Gegenstelle: Ubuntu läuft als VM im selben Netz, der Router ist der von QEMU.
Aufruf: ip6_linux_test.py <Kopie des Datenträgerabbilds aus ubuntu_test.py>"""
import re
s=open('acpi_test.py').read();s=s[:s.index('if not PART:\n    start()')].replace("'ac-","'i6-").replace('/tmp/ac.png','/tmp/i6.png');exec(s)
for _ in range(1):
    q.send('w');q.wait('MAC-Adresse',5);q.send('i');q.wait('IPv6 des Hosts',5);q.send([b'\x1b[B'],.3);q.send('\r');q.wait(r'IPv6 +fec0',15);h=re.search(r'IPv6 +(fec0\S+)',q.text());q.send('\x1b')
ck('Host bildet eine Adresse aus der Ankündigung des Routers',h is not None);h=h[1];ll='fe80::'+h.split('::')[1] if '::' in h else None;login()
start();ck('Ubuntu läuft',user());seite=len(open('../src/page.html','rb').read())
def sh(c,p,t=40):keys('clear\n');time.sleep(1);keys(c+'\n');return see(p,t)
ck('Ping aus Linux, auch mit voller Paketgröße',sh(f'ping -6 -c 3 {h} | tail -n 3; ping -6 -c 2 -s 1452 {h} | tail -n 3','(?s) 0% packet loss.* 0% packet loss'))
ck('Ping über die lokale Adresse',sh(f'ping -6 -c 3 {ll}%$(ls /sys/class/net | grep -v lo) | tail -n 3',' 0% packet loss'))
ck('Linux kennt den Host als Nachbarn',sh('ip -6 neigh','fec0::\\S+ dev \\S+ lladdr 52:54:00:12:34:56'))
py=f"import ssl,urllib.request as u;print(len(u.urlopen('https://[{h}]/',context=ssl._create_unverified_context()).read())+1000000)"
ck('Weboberfläche über IPv6 aus Linux geladen',sh(f'python3 -c "{py}"',str(seite+1000000)))
q.kill();print(f'Fehler: {bad}');sys.exit(bad>0)
