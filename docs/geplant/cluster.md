# Betrieb als Cluster: Vorschläge zur Umsetzung

[English](../roadmap/cluster.md) · **Deutsch**

**Status:** Entwurf, noch nichts davon ist umgesetzt.

## Ziel

Mehrere KernVisor-Hosts arbeiten als Verbund. Man verwaltet sie auf einer Oberfläche, ihre Einstellungen sind überall gleich, und fällt ein Host aus, starten seine VMs auf einem anderen.

## Was schon da ist

| Baustein | Nutzen für den Cluster |
|---|---|
| Umzug von VMs zwischen zwei Hosts, auch im Betrieb (`move.c`) | Wartung ohne Ausfall, Verteilen der Last |
| Verschlüsselte Verbindung, Prüfung per Fingerabdruck (`tls.c`, `move.c`) | Hosts erkennen einander sicher |
| Merken geänderter Blöcke während einer Übertragung (`bk_dirty`) | nur Änderungen übertragen statt ganzer Festplatten |
| Spiegel auf zwei Datenträgern (`mir.c`) | Vorbild für den Abgleich nach einem Ausfall |

## Drei Wege, die VM-Festplatten bereitzustellen

| | A: Kopie im Takt | B: Sofort-Spiegel | C: Gemeinsamer Speicher |
|---|---|---|---|
| Prinzip | Änderungen gehen zum Beispiel jede Minute an einen zweiten Host | jeder Schreibzugriff gilt erst, wenn beide Hosts ihn gespeichert haben | alle Hosts nutzen dieselben Festplatten auf einem NAS |
| Verlust bei einem Ausfall | die Änderungen seit der letzten Kopie | bestätigte Daten bleiben erhalten | bestätigte Daten bleiben erhalten |
| Tempo der VMs | kaum beeinflusst | hängt vom Netzwerk ab | hängt vom NAS ab |
| Voraussetzung | normales Netzwerk | schnelles, eigenes Netz zwischen den Hosts | ausfallsicheres NAS, sonst steht bei dessen Ausfall alles |
| Aufwand | mittel | hoch | mittel |

**Empfehlung:** mit A beginnen und B später je VM wählbar machen. Beides kommt ohne zusätzliches Speichergerät aus und baut auf vorhandenen Teilen auf.

## Vorgeschlagene Stufen

Jede Stufe ist für sich nützlich.

1. **Verbund bilden.** Ein Host tritt nach Vergleich der Fingerabdrücke bei. Danach weisen sich die Hosts gegenseitig mit eigenen Schlüsseln aus. Die Oberfläche jedes Hosts zeigt alle Hosts und VMs, Umzüge gelingen ohne erneute Anmeldung.
2. **Einstellungen abgleichen.** Konten, Rechte, Netzwerke, Pools, Zeitpläne und die Liste der VMs sind auf allen Hosts gleich. Adresse, Schlüssel und Datenträger bleiben Sache des einzelnen Hosts.
3. **VMs kopieren (Weg A).** Je VM wählt man Zielhost und Takt. Eine Kopie zählt erst, wenn sie vollständig ist, bis dahin bleibt die vorige gültig. Den Start auf dem anderen Host löst man von Hand aus.
4. **Automatischer Neustart.** Fällt ein Host aus, startet ein anderer dessen VMs, sofern genug Arbeitsspeicher frei ist.
5. **Sofort-Spiegel (Weg B)** für VMs, die keine Daten verlieren dürfen.
6. **Last verteilen.** Der Verbund schlägt Umzüge vor und führt sie auf Wunsch selbst aus.

## Wie der Abgleich sicher bleibt

- **Mehrheit entscheidet.** Änderungen gelten, sobald mehr als die Hälfte der Hosts sie gespeichert hat. Dafür eignet sich das bewährte Verfahren Raft. Ohne Mehrheit bleiben die Einstellungen lesbar, aber unverändert.
- **Drei Stimmen.** Bei zwei Hosts ist nach einem Ausfall keine Mehrheit mehr da. Ein kleines drittes Gerät ohne eigene VMs kann als Zeuge mitstimmen.
- **Nie zweimal dieselbe VM.** Liefe eine VM auf zwei Hosts, gingen ihre Daten auseinander. Jeder Host darf eine VM deshalb nur mit einer befristeten Erlaubnis betreiben. Verliert er die Verbindung zur Mehrheit, stoppt er sie vor Ablauf der Frist. Erst nach der Frist und einer Reserve startet ein anderer Host sie.
- **Schutz bei Stillstand.** Hängt ein Host, soll ein Hardware-Wächter (Watchdog) ihn vor Ablauf der Frist neu starten.
- **Fortlaufende Nummern.** Jede Übernahme erhöht eine Nummer. Ein zurückkehrender Host erkennt daran, dass sein Stand veraltet ist, und gleicht ihn ab, bevor er weiterarbeitet.

## Offene Punkte

- Heute verwaltet ein Host höchstens 16 VMs. Für den Verbund braucht es eine eigene, größere Liste und eindeutige Kennungen je VM.
- Die Liste geänderter Blöcke muss einen Neustart des Hosts überstehen, sonst ist danach ein voller Vergleich nötig.
- TPM-Zustand, UEFI-Einstellungen und Snapshots brauchen eigene Regeln beim Kopieren.
- Der Umzug im Betrieb verlangt heute gleiche Prozessoren und dieselbe Version. Für Aktualisierungen ohne Ausfall müssen benachbarte Versionen zusammenarbeiten.
- Rust: Der Cluster-Teil wäre ein guter, abgegrenzter Einstieg, weil er viele Daten aus dem Netzwerk verarbeitet.

## Woran man den Erfolg misst

Drei Hosts im Emulator, bei denen Tests zufällig Hosts abschalten, Verbindungen trennen und Pakete verzögern. Dabei läuft keine VM doppelt, und keine bestätigte Einstellung geht verloren.
