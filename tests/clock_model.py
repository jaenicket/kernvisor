"""Zeitzone und Sommerzeit aus clock.c gegen die Zeitzonendatenbank, alle halbe Stunde von 2026 bis 2040.   Aufruf: clock_model.py"""
import subprocess,sys,datetime as D
from zoneinfo import ZoneInfo as Z
subprocess.run('gcc -O1 -w -I../src clock_model.c ../src/clock.c -o /tmp/clock_model',shell=True,check=True);a,e,bad=1767225600,2208988800,0
for n,o,d in(('Europe/Berlin',60,1),('Europe/London',0,1),('Europe/Helsinki',120,1),('America/New_York',-300,2),('America/Los_Angeles',-480,2),('Asia/Kolkata',330,0),('UTC',0,0)):
    z=Z(n);r=[tuple(map(int,l.split())) for l in subprocess.run(['/tmp/clock_model',*map(str,(o,d,a,e,1800))],capture_output=True,text=True).stdout.splitlines()];f=u=0
    for k,(x,b) in enumerate(r):
        t=D.datetime.fromtimestamp(a+k*1800,z);f+=t.utcoffset().total_seconds()!=x;u+=b!=(-3600 if t.fold else 0)      # doppelte Stunde: die erste gilt
    ok=len(r)==(e-a)//1800 and not f and not u;bad+=not ok;print('OK    ' if ok else 'FEHLER',n,len(r),f,u)
sys.exit(bad>0)
