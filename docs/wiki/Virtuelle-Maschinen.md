Neben jeder VM stehen die wichtigsten Knöpfe. **Mehr** klappt alle Einstellungen auf.

![Einstellungen einer ausgeschalteten VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/vm-mehr-aus.png)

## Was geht wann?

| Einstellung | VM läuft | VM ist aus |
|---|:---:|:---:|
| CD wechseln, Netzwerk wechseln | ✓ | ✓ |
| Priorität, Rechenzeit, Speichergrenzen, Netzwerk-Tempo | ✓ | ✓ |
| Notiz, Gruppe, Start mit dem Host | ✓ | ✓ |
| Arbeitsspeicher, Prozessoren, virtuelle Geräte, BIOS/UEFI | | ✓ |
| Festplatten, zweite Netzwerkkarte, Klonen, Löschen | | ✓ |

![Einstellungen einer laufenden VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/vm-mehr-laeuft.png)

## Herunterfahren und ausschalten

- **Herunterfahren** wirkt wie ein kurzer Druck auf den Einschalter. Das Betriebssystem beendet seine Programme und schaltet sich aus.
- **Sofort ausschalten** wirkt wie das Ziehen des Netzsteckers. Nicht gespeicherte Daten gehen verloren. Das hilft, wenn ein System nicht reagiert, etwa während seiner Installation.

## Anhalten und fortsetzen

**Anhalten** hält eine VM mit allen offenen Programmen im Datenspeicher fest und gibt ihren Arbeitsspeicher frei. **Fortsetzen** macht genau dort weiter, auch nach einem Neustart des Hosts.

![Dialog zum Anhalten](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/vm-anhalten.png)

- Der Datenspeicher braucht so viel freien Platz, wie die VM Arbeitsspeicher hat.
- Fortsetzen gelingt nur mit demselben Prozessor und derselben KernVisor-Version.
- „Zustand verwerfen“ gibt die VM wieder frei. Was nur im Arbeitsspeicher lag, geht verloren.
- Netzwerkverbindungen können nach längerer Pause abbrechen.

## Festplatten

![Dialog Festplatten](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/festplatten.png)

Unter **Mehr**, **Festplatten** vergrößerst du eine Festplatte oder fügst eine zweite hinzu. Die VM ist dabei ausgeschaltet und hat keine Snapshots.

- Nach dem Vergrößern passt du im Betriebssystem noch Partition und Dateisystem an, unter Linux zum Beispiel mit `growpart` und `resize2fs`. Das mitgelieferte Linux erledigt das selbst.
- Die zweite Festplatte heißt unter Linux `/dev/vdb` (virtio) oder `/dev/sdb`. Im mitgelieferten Linux liegt sie unter `/daten`.
- Verkleinern lässt sich eine Festplatte nicht.

## Zweite Netzwerkkarte

Sie bekommt eine eigene MAC-Adresse und ein eigenes Netzwerk. So wird eine VM zum Beispiel zum Router zwischen dem Hausnetz und einem internen Netz, siehe [[Netzwerke]].

## Virtuelle Geräte

| Auswahl | Geeignet für |
|---|---|
| virtio | Linux, am schnellsten |
| IDE und Intel-Netzwerk | ältere Systeme ohne virtio-Treiber |
| AHCI/SATA und Intel-Netzwerk | neuere Systeme ohne virtio-Treiber |

## Mit dem Host starten

Setze bei der VM den Haken **mit dem Host starten**. Danach erscheinen zwei Felder:

- **Start-Reihenfolge:** Kleine Zahlen starten zuerst, VMs mit 0 zuletzt.
- **Wartezeit danach:** So viele Sekunden wartet der Host vor der nächsten VM, bis zu 600.

So startet eine Datenbank vor der Anwendung, die sie braucht.

## Notiz und Gruppe

Eine **Notiz** beschreibt, wofür die VM da ist. Mit einer **Gruppe** wie „Server“ oder „Test“ ordnest du deine VMs unter Überschriften. Aus einer Gruppe wird auf Wunsch ein [[Ressourcenpool|Ressourcen-verteilen]].
