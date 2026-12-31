## Neu starten und ausschalten

Unter **Host** startest du den Host neu oder schaltest ihn aus. Du wählst dabei, ob laufende VMs herunterfahren oder angehalten werden. Angehaltene VMs laufen nach dem nächsten Start von selbst weiter.

![Dialog Host beenden](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/host-menue.png)

## Wartungsmodus

Schalte ihn unter **Netzwerke** ein, bevor du am Host arbeitest. Der Host startet dann keine VMs mehr, laufende VMs laufen weiter. Mit **Laufende VMs anhalten** hältst du alle auf einmal an. Nach dem Ende der Wartung holt der Autostart seine VMs nach.

## Spiegel auf einem zweiten Datenträger

Mit einem zweiten Datenträger hält KernVisor eine laufend aktuelle Kopie von allem. Fällt einer aus, laufen deine VMs weiter.

1. Öffne den **Überblick**.
2. Klicke beim freien Datenträger auf **Als Spiegel nutzen**.
3. Warte, bis „auf demselben Stand“ dabeisteht. Erst dann schützt der Spiegel.

> **Achtung:** Beim Einrichten werden alle Daten auf dem zweiten Datenträger gelöscht.

Der zweite Datenträger ist mindestens so groß wie der erste und hat dieselbe Blockgröße. Nach einem Ausfall tauschst du das Gerät bei ausgeschaltetem Host und wählst wieder „Als Spiegel nutzen“.

Ein Spiegel ersetzt keine Sicherung: Was in einer VM gelöscht wird, ist sofort auf beiden Datenträgern weg.

## Uhr

Nach der Uhr des Hosts richten sich Zeitpläne und Protokoll. Unter **Netzwerke**, „Uhr des Hosts“ stellst du Zeitzone und Zeitserver ein. Sommer- und Winterzeit wechseln von selbst.

![Dialog Uhr des Hosts](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/uhr.png)

Die Uhr des Rechners läuft auf Weltzeit (UTC). Linux kommt damit zurecht, bei anderen Systemen stellst du das in der VM ein.

## Protokoll

**Protokoll** zeigt, was auf dem Host passiert ist. Du kannst es herunterladen und mit Verwaltungsrechten leeren. Auf Wunsch schickt der Host jede Zeile zusätzlich an einen Syslog-Server, eingestellt unter **Netzwerke**, „Protokoll an Server senden“.

![Dialog Protokoll an einen Server senden](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/syslog.png)

## Bezeichnung

Mehrere Hosts hältst du mit einer eigenen **Bezeichnung** auseinander. Sie steht oben in der Weboberfläche und im Titel des Browser-Tabs.
