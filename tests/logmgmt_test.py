"""Protokoll herunterladen und leeren: die Verwaltung kann das Protokoll als Datei holen und leeren.
Aufruf: logmgmt_test.py"""
import sys;src=open('user_test.py').read().replace("'e1000-user'","'e1000-logmgmt'");exec(src[:src.index("A=login()")])
A=login()
als=als  # aus user_test: als(sitzung, methode, pfad, rumpf)
stamp=r'\[\d\d\.\d\d\.\d{4} \d\d:\d\d:\d\d\] '
# Ein Ereignis mit eindeutiger Spur ins Protokoll bringen.
ck('ein Ereignis wird protokolliert',als(A,'POST','/api/usernew?name=spurkonto&role=0',b'passwort-1')[0]==200)
r=als(A,'GET','/api/log');L=r[1].decode()
ck('das Protokoll ist abrufbar (Grundlage des Herunterladens)',r[0]==200 and len(L)>0)
ck('die Spur steht im Protokoll, mit Zeitstempel',re.search(stamp+r'.*spurkonto',L) is not None)
# Leeren.
ck('die Verwaltung darf das Protokoll leeren',als(A,'POST','/api/logclear',b'')[0]==200)
L2=als(A,'GET','/api/log')[1].decode()
ck('nach dem Leeren ist die alte Spur fort','spurkonto' not in L2)
ck('das Leeren selbst steht im Protokoll','geleert' in L2)
zeilen=[z for z in L2.split('\n') if z.strip()]
ck('jede verbleibende Zeile trägt weiter einen Zeitstempel',len(zeilen)>0 and all(re.match(stamp,z) for z in zeilen))
# Ein Konto ohne Verwaltungsrechte darf nicht leeren.
ck('Bediener-Konto anlegen',als(A,'POST','/api/usernew?name=bediener&role=1&only=0',b'passwort-1')[0]==200)
O=login('bediener','passwort-1')
ck('ein Bediener darf das Protokoll ansehen',als(O,'GET','/api/log')[0]==200)
ck('ein Bediener darf es nicht leeren',als(O,'POST','/api/logclear',b'')[0]==403)
ck('der Versuch hat das Protokoll nicht geleert','geleert' in als(A,'GET','/api/log')[1].decode())
q.kill();print(f'[{v}] Fehler: {bad}');sys.exit(bad>0)
