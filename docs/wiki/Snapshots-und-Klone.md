## Snapshot anlegen

Ein Snapshot hält den Stand einer VM fest, zum Beispiel vor einer Aktualisierung. Klicke bei der VM auf **Mehr** und **Snapshots**.

![Dialog Snapshots](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/snapshots.png)

| Art | Nach dem Zurücksetzen |
|---|---|
| mit Arbeitsspeicher | Die VM macht genau an diesem Augenblick weiter, mit allen offenen Programmen |
| ohne Arbeitsspeicher | Die VM startet neu, wie nach einem Stromausfall. Am saubersten ist es, wenn sie vorher heruntergefahren war |

- Je VM sind bis zu 8 Snapshots möglich.
- Jeder reserviert so viel Platz, wie die Festplatten der VM groß sind. Mit Arbeitsspeicher kommt dessen Größe dazu.

## Zurücksetzen

Schalte die VM aus, öffne **Snapshots** und wähle **Zurücksetzen**.

> **Achtung:** Alles, was nach dem Snapshot gespeichert wurde, geht dabei verloren, auch neuere Snapshots.

Für einen Snapshot mit Arbeitsspeicher müssen Speichergröße, Prozessoren, Netzwerkkarten und Geräteart so eingestellt sein wie damals. Klicke danach auf **Fortsetzen**.

## Automatisch nach Zeitplan

Unter **Snapshots**, **Zeitplan**, **Ändern** wählst du Wochentage, Uhrzeit und wie viele Snapshots erhalten bleiben.

![Zeitplan für Snapshots](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/snapshot-zeitplan.png)

- Selbst angelegte Snapshots bleiben unberührt.
- War der Host zur geplanten Zeit aus, holt er den Snapshot nach.
- Geplante Snapshots enthalten nur die Festplatten.

## Klonen

Ein Klon ist eine unabhängige Kopie mit eigenen Festplatten und eigenen MAC-Adressen. Schalte die Vorlage aus und wähle **Mehr**, **Klonen**. Snapshots und die Gruppe gehen nicht mit.

![Dialog VM klonen](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/klonen.png)

## Snapshots ersetzen keine Sicherung

Snapshots liegen auf demselben Datenträger wie die VM. Bewahre wichtige VMs zusätzlich an einem anderen Ort auf: [[Sichern und Wiederherstellen|Sichern-und-Wiederherstellen]].
