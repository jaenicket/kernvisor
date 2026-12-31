## Überblick

**Überblick** zeigt alle VMs, die Datenträger und die Netzwerkkarten des Hosts auf einer Seite.

![Überblick über VMs, Datenträger und Netzwerkkarten](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/ueberblick.png)

- Unter dem Namen einer laufenden VM stehen ihre IP-Adresse und deine Notiz.
- Bei den Datenträgern siehst du Zustand, Temperatur, Abnutzung und Betriebsstunden. USB-Laufwerke fragt der Host nicht ab.
- Manche Datenträger fallen ohne Vorzeichen aus. Regelmäßige [[Sicherungen|Sichern-und-Wiederherstellen]] bleiben wichtig.

## Auslastung

**Auslastung** zeigt den Verlauf für den ganzen Host oder eine VM: die letzten 10 Minuten, die letzte Stunde oder den letzten Tag. Fahre mit der Maus durch das Diagramm, um genaue Werte zu sehen. Nach einem Neustart des Hosts beginnt der Verlauf von vorn.

![Diagramme der Auslastung](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/auslastung.png)

## Alarme

Braucht etwas deine Aufmerksamkeit, erscheint oben ein Band.

![Beispiel für zwei Alarme](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/alarme.png)

| Alarm | Was hilft |
|---|---|
| Datenspeicher wird knapp (unter 15 % oder 5 %) | Alte Snapshots, ISOs oder VMs löschen |
| VM meldet einen Fehler | Den genannten Grund und das Protokoll ansehen |
| Snapshot nicht entstanden | Freien Platz im Datenspeicher prüfen |
| Sicherung nicht gelungen | Netzlaufwerk und Freigabe prüfen |
| Netzwerkkarte ohne Verbindung | Kabel und Switch prüfen |
| Datenspeicher nicht mehr gespiegelt | Datenträger tauschen, siehe [[Host verwalten\|Host-verwalten]] |
| Datenträger braucht Aufmerksamkeit | VMs sichern und den Austausch planen |
| Wartungsmodus ist eingeschaltet | Nach der Wartung wieder ausschalten |

Ein Alarm verschwindet von selbst, sobald sein Grund wegfällt.
