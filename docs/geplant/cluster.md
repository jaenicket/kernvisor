# Betrieb als Cluster: Konzept

[English](../roadmap/cluster.md) · **Deutsch**

**Status:** Entwurf vom 31. Dezember 2026, noch nichts davon ist umgesetzt. Alle Zeiten sind vorgeschlagene Startwerte, die Tests bestätigen müssen.

## Kurzfassung

- **Ziel:** Der Ausfall eines Hosts unterbricht VMs nur kurz, und gespeicherte Daten bleiben erhalten.
- **Aufbau:** drei Hosts, oder zwei Hosts und ein kleines Gerät als Zeuge.
- **Daten:** Wichtige VMs schreiben gleichzeitig auf zwei oder drei Hosts. Für weniger wichtige genügt eine Kopie im Takt.
- **Sicherheit vor Tempo:** Im Zweifel hält der Cluster eine VM an, statt sie doppelt zu starten.
- **Vorbilder:** DRBD für die Daten, Raft für die Entscheidungen, Proxmox für das Abschalten gestörter Hosts.

```mermaid
flowchart LR
  A["Host A<br>VM läuft, Kopie 1"] <-->|"Daten"| B["Host B<br>Kopie 2"]
  A <-->|"Stimmen"| C["Host C oder Zeuge"]
  B <-->|"Stimmen"| C
  A <-->|"Stimmen"| B
```

## Was „möglichst wenig Verlust“ bedeutet

Je VM wählt man eine Schutzstufe:

| Stufe | Bei Ausfall eines Hosts fehlen | Die VM | Geeignet für |
|---|---|---|---|
| **1 Sicherung** (heute vorhanden) | Änderungen seit der letzten Sicherung | wird von Hand wiederhergestellt | alles, zusätzlich zu den anderen Stufen |
| **2 Kopie im Takt** | Änderungen seit der letzten Kopie, zum Beispiel eine Minute | startet auf einem anderen Host neu | Testsysteme, langsames Netzwerk |
| **3 Sofort-Spiegel** | nichts, was das Gastsystem als sicher gespeichert gemeldet bekam | startet auf einem anderen Host neu | Datenbanken, Server, der Regelfall |
| **4 Mitlaufender Schatten** | nichts, auch der Arbeitsspeicher bleibt erhalten | läuft fast ohne Pause weiter | seltene Sonderfälle, später |

In Stufe 3 geht verloren, was nur im Arbeitsspeicher stand, wie bei einem Stromausfall. Heutige Dateisysteme und Datenbanken sind darauf vorbereitet.

**Kein Cluster ersetzt eine Sicherung.** Was in einer VM gelöscht oder verschlüsselt wird, ist sofort auf allen Kopien weg.

## Was andere Lösungen zeigen

| Lösung | Verfahren | Was KernVisor übernimmt |
|---|---|---|
| **Proxmox VE** | Mehrheit aus mindestens drei Stimmen. Ein Host ohne Mehrheit startet sich über einen Watchdog [nach 60 Sekunden neu](https://pve.proxmox.com/wiki/High_Availability), die Umschaltung dauert typisch etwa 2 Minuten. | Selbstabschaltung mit Watchdog, dritter Stimmgeber |
| **Proxmox-Replikation** | Kopie im Takt, [ab einer Minute, Vorgabe 15 Minuten](https://pve.proxmox.com/wiki/Storage_Replication). Ein Verlust seit der letzten Kopie ist möglich. | Stufe 2, nur Änderungen übertragen, Richtung nach einem Umzug umkehren |
| **DRBD 9** | Ein Schreibzugriff gilt in [Protokoll C](https://manpages.debian.org/buster/drbd-utils/drbd.conf-9.0.5) erst, wenn er auf allen Datenträgern steht. Schreiben darf nur, [wer die Mehrheit erreicht](https://linbit.com/blog/split-brain-ibm-drbd-quorum). | Stufe 3, Zeuge ohne Daten, Liste geänderter Bereiche, Prüflauf |
| **DRBD für VMs** | Ohne Mehrheit [Zugriffe anhalten statt Fehler melden](https://kb.linbit.com/linstor/linstor-quorum-policies-and-vm-environments/), sonst schalten Gastsysteme ihre Dateisysteme auf „nur lesen“. | VM anhalten, dann fortsetzen oder verwerfen |
| **Ceph** | Üblich sind [drei Kopien, mindestens zwei müssen bestätigen](https://documentation.ubuntu.com/canonical-microceph/stable/snap/explanation/canonical-ceph-reference-architecture/data-persistence-mechanisms/). | drei Kopien für besonders wichtige VMs, Mindestzahl je VM |
| **VMware vSAN mit zwei Hosts** | Schreibt gleichzeitig auf beide, [ein Zeuge entscheidet bei einem Ausfall](https://core.vmware.com/resource/vsan-2-node-cluster-guide). Der Host ohne Mehrheit schaltet seine VMs aus. | derselbe Aufbau für zwei Hosts |
| **Windows Server mit zwei Hosts** | [Vier Kopien, zwei je Host](https://learn.microsoft.com/en-us/windows-server/storage/storage-spaces/nested-resiliency). Übersteht einen Hostausfall und gleichzeitig einen Datenträgerausfall. | vorhandenen Spiegel im Host mit dem Spiegel zwischen Hosts verbinden |
| **Hyper-V-Replikat** | [Alle 30 Sekunden, 5 oder 15 Minuten](https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/replication-overview), mit Probestart und mehreren älteren Ständen. | Probestart in einem getrennten Netzwerk, ältere Stände behalten |
| **VMware Fault Tolerance** | Eine zweite VM läuft mit. Nötig ist ein [Netz mit 10 Gbit/s, üblich sind höchstens 4 solche VMs je Host](https://docs.vmware.com/en/VMware-vSphere/8.0/vsphere-availability/GUID-57929CF0-DA9B-407A-BF2E-E7B72708D825.html). | Stufe 4 nur als spätere Ergänzung |
| **Remus** (Forschung) | Bis zu 40 Zwischenstände je Sekunde, Netzwerkantworten warten auf die Kopie. [Kosten im Versuch: 31 bis 103 % mehr Laufzeit](https://www.usenix.org/legacy/event/nsdi08/tech/full_papers/cully/cully_html/index.html) beim Übersetzen eines Kernels. | Verfahren für Stufe 4. Der Preis zeigt, warum Stufe 3 der Regelfall sein soll |

**Die gemeinsamen Lehren:** Ohne dritte Stimme gibt es keinen sicheren automatischen Neustart. Ein gestörter Host muss sich selbst abschalten können. Und bestätigen darf man nur, was wirklich mehrfach gespeichert ist.

## Empfohlener Aufbau

| Aufbau | Übersteht | Bewertung |
|---|---|---|
| Zwei Hosts | Neustart nur von Hand | nur für Stufe 2 |
| **Zwei Hosts und ein Zeuge** | den Ausfall eines beliebigen Geräts | guter Einstieg |
| **Drei Hosts** | den Ausfall eines beliebigen Hosts, fehlende Kopien entstehen neu | **empfohlen** |
| Fünf Hosts | den Ausfall von zwei Hosts bei den Entscheidungen, bei den Daten je nach Zahl der Kopien | für größere Umgebungen |

- **Zeuge:** ein kleines Programm auf einem Einplatinenrechner oder NAS. Er stimmt mit, speichert aber keine VM-Daten. Er läuft nie als VM im selben Cluster.
- **Zwei getrennte Netzwerkwege** zwischen den Hosts, über verschiedene Karten und Switches. Einer davon möglichst nur für die Daten.
- **Datenträger:** in jedem Host auf Wunsch gespiegelt, wie heute schon möglich.
- **Strom:** eine unterbrechungsfreie Versorgung, am besten getrennt je Host. Fällt überall gleichzeitig der Strom aus, hilft kein Cluster.
- **Reserve:** Die übrigen Hosts müssen genug freien Arbeitsspeicher für die VMs des größten Hosts haben. Die Oberfläche warnt, wenn das nicht mehr stimmt.

## Baustein 1: gemeinsame Entscheidungen

Ein kleines, überall gleiches Protokoll hält fest, welche Hosts dazugehören, welche VM wo laufen darf und welche Kopien aktuell sind. Dafür dient **Raft**, ein gut untersuchtes und weit verbreitetes Verfahren.

- Eine Änderung gilt, wenn mehr als die Hälfte der Stimmen sie **auf dem Datenträger** gespeichert hat. Erst danach antwortet ein Host, [wie es auch etcd verlangt](https://github.com/etcd-io/raft).
- Wer keine Mehrheit mehr erreicht, gibt die Leitung ab.
- Ein Host, der nur kurz getrennt war, fragt zuerst an, bevor er eine neue Wahl auslöst. So stört er den Betrieb nicht.
- Hosts kommen einzeln hinzu oder verlassen den Cluster einzeln.
- Ein Host, dessen Datenträger nicht mehr antwortet, gibt die Leitung ebenfalls ab. Ein „halb lebendiger“ Host ist gefährlicher als ein toter.
- Ohne Mehrheit bleibt die Oberfläche lesbar. VMs und Einstellungen lassen sich dann nicht ändern.

**Was gemeinsam gilt:** Konten und Rechte, Netzwerke, Pools, Zeitpläne, VMs mit Schutzstufe, Kopien und Berechtigungen. **Was je Host bleibt:** Adresse, Schlüssel, Datenträger und Netzwerkkarten.

## Baustein 2: jede VM läuft höchstens einmal

Zwei Sicherungen wirken unabhängig voneinander.

**Erste Sicherung: befristete Erlaubnis.** Ein Host darf eine VM nur betreiben, solange seine Erlaubnis gilt. Er erneuert sie jede Sekunde bei der Mehrheit.

| Zeit seit der letzten Erneuerung | Was geschieht |
|---|---|
| 0 bis 10 Sekunden | Alles läuft weiter, kurze Störungen fallen nicht auf |
| 10 Sekunden | Der Host hält seine VMs an. Kommt die Verbindung wieder und hat niemand übernommen, laufen sie weiter |
| 15 Sekunden | Konnte der Host die VMs nicht anhalten, startet ihn der Watchdog neu |
| 20 Sekunden | Frühestens jetzt darf ein anderer Host die VM starten |

- Der betreibende Host zählt ab dem **Absenden** seiner Anfrage, die Mehrheit ab deren **Eintreffen**. So endet die Erlaubnis beim Betreiber immer zuerst.
- Es zählt die vergangene Zeit, nicht die Uhrzeit. Eine falsch gestellte Uhr richtet keinen Schaden an. Die 5 Sekunden Abstand gleichen Unterschiede zwischen den Zeitgebern aus.
- Sorgfalt lohnt sich hier: Eine [Untersuchung zu befristeten Rechten in Raft](https://www.arxiv.org/pdf/2512.15659) nennt Fehler in verbreiteten Umsetzungen.
- Ohne Hardware-Watchdog bleibt der automatische Neustart ausgeschaltet, und die Oberfläche erklärt den Grund.

**Zweite Sicherung: Nummer der Übernahme.** Jede Übernahme erhöht eine Nummer. Jeder Schreibzugriff trägt sie, und die Kopien lehnen ältere Nummern ab. Selbst ein vergessener Host kann so nichts mehr überschreiben.

## Baustein 3: die Daten

### Stufe 3: Sofort-Spiegel

1. Das Gastsystem schreibt. Der Host schreibt selbst und schickt die Daten gleichzeitig an die anderen Kopien.
2. Das Gastsystem bekommt die Bestätigung, wenn alle aktuellen Kopien die Daten **angenommen** haben.
3. Verlangt das Gastsystem dauerhaftes Speichern (Flush), wartet der Host, bis **alle aktuellen Kopien ihren Zwischenspeicher auf den Datenträger geschrieben** haben.

**Fällt eine Kopie aus**, gilt eine feste Reihenfolge: Zuerst hält die Mehrheit fest, dass diese Kopie veraltet ist. Erst danach bestätigt der Host weitere Schreibzugriffe. Eine veraltete Kopie kann so nie versehentlich zur gültigen werden.

Danach entscheidet die Einstellung der VM, wie viele aktuelle Kopien mindestens nötig sind:

| Kopien | Mindestens | Nach dem Ausfall einer Kopie |
|---|---|---|
| 2 | 1 | Die VM läuft weiter, bis die zweite Kopie wieder da ist, ohne weiteren Schutz. Ein Alarm weist darauf hin |
| 2 | 2 | Die VM hält an, bis wieder zwei Kopien da sind. Sicherste Wahl für die Daten, dafür mit Stillstand |
| **3** | **2** | **Die VM läuft weiter und bleibt doppelt gesichert. Empfohlen für die wichtigsten VMs** |

### Stufe 2: Kopie im Takt

- Der Host hält den Stand der Festplatten kurz fest und überträgt nur, was sich geändert hat. Ein Host kann mehrere Ziele bedienen.
- Eine Kopie zählt erst, wenn sie vollständig und geprüft ist. Bis dahin bleibt die vorige gültig.
- Einige ältere Stände bleiben erhalten. Das hilft auch, wenn in der VM etwas gelöscht wurde.
- Vor dem automatischen Start auf dieser Stufe fragt der Cluster beim Einrichten, ob der mögliche Verlust in Ordnung ist.

### Selbstheilung

- **Kurz getrennt:** Es werden nur geänderte Bereiche nachgeholt. Die Liste dafür liegt auf dem Datenträger und übersteht einen Neustart.
- **Länger weg:** Nach 10 Minuten entsteht auf einem dritten Host eine neue Kopie, wenn dort Platz ist.
- **Prüflauf:** Einmal im Monat vergleicht der Cluster alle Kopien anhand von Prüfsummen. Weicht eine ab, meldet er das und gleicht sie mit einer nachweislich guten ab.
- **Lesefehler:** Unlesbare Stellen kommen von einer anderen Kopie. Das kann der Spiegel im Host heute schon.
- **Vorrang:** VMs gehen vor. Der Abgleich nutzt nur freie Leistung, mit einem Mindesttempo, damit er sicher fertig wird.

## Baustein 4: Neustart nach einem Ausfall

1. Ein Host meldet sich nicht mehr. Nach 5 Sekunden zeigt die Oberfläche eine Warnung.
2. Nach 20 Sekunden ist die Erlaubnis sicher abgelaufen.
3. Die Mehrheit wählt einen Host mit aktueller Kopie und genug freiem Arbeitsspeicher.
4. Die VMs starten nach Wichtigkeit und in ihrer eingestellten Reihenfolge.
5. Reicht der Platz nicht, bleiben weniger wichtige VMs aus. Ein Alarm nennt sie.

**Unterbrechung:** etwa 20 bis 30 Sekunden, dazu kommt der Start des Gastsystems.

- Scheitert eine VM dreimal, versucht der Cluster es nicht weiter und meldet den Grund.
- VMs, die sich gegenseitig ersetzen, lassen sich auf verschiedene Hosts festlegen.
- Ein zurückgekehrter Host übernimmt zuerst nur Kopien. VMs ziehen erst auf Wunsch zurück.
- **Geplante Wartung geht ohne Ausfall:** VMs ziehen im Betrieb um, danach startet der Host neu, einer nach dem anderen.

## Was bei welcher Störung geschieht

Angenommen sind drei Hosts und Stufe 3 mit zwei Kopien.

| Störung | Verlust | Wirkung |
|---|---|---|
| Ein Datenträger fällt aus, Host mit Spiegel | keiner | keine |
| Host mit laufender VM fällt aus | nur nicht Gespeichertes im Arbeitsspeicher | Neustart auf dem Host mit der zweiten Kopie |
| Host mit der zweiten Kopie fällt aus | keiner | VM läuft weiter, neue Kopie entsteht auf dem dritten Host |
| Zeuge oder dritter Host fällt aus | keiner | VMs laufen weiter, ein weiterer Ausfall wäre kritisch, Alarm |
| Ein Netzwerkweg fällt aus | keiner | der zweite Weg übernimmt |
| Ein Host ist völlig vom Netzwerk getrennt | wie bei einem Hostausfall | er hält seine VMs an, die Mehrheit startet sie |
| Ein Host hängt | wie bei einem Hostausfall | Watchdog startet ihn neu, danach startet die Mehrheit die VMs |
| Alle Hosts verlieren einander | keiner | alle halten ihre VMs an und setzen fort, sobald die Verbindung steht |
| Stromausfall überall | nur nicht Gespeichertes im Arbeitsspeicher | nach dem Start findet die Mehrheit die aktuellen Kopien und startet die VMs |
| Beide Hosts mit Kopien gehen für immer verloren | Änderungen seit der letzten Sicherung | Wiederherstellung vom NAS |

## Verbindung zwischen den Hosts

- Ständige Verbindung über TLS. Beide Seiten weisen sich mit eigenen Schlüsseln aus, Passwörter sind dafür nicht nötig.
- Ein neuer Host tritt mit einem einmal gültigen Code bei, nachdem der Fingerabdruck verglichen wurde. Ein entfernter Host verliert sofort alle Rechte.
- Getrennte Verbindungen für Entscheidungen und Daten, damit ein großer Abgleich keine Lebenszeichen verzögert.
- Kurze Laufzeiten sind wichtig. Proxmox verlangt für sein Clusternetz [unter 5 Millisekunden](https://github.com/proxmox/pve-docs/blob/master/pvecm.adoc), das ist auch hier ein guter Richtwert.
- Mit 1 Gbit/s lassen sich höchstens rund 110 MB je Sekunde spiegeln. Für viele schreibende VMs braucht es [schnellere Netzwerkkarten](verbesserungen.md).
- Benachbarte Versionen müssen einander verstehen, sonst sind Aktualisierungen ohne Ausfall nicht möglich.

## Was im Quellcode schon passt

| Vorhanden | Noch nötig |
|---|---|
| Flush der VM geht bei SATA und NVMe bis zum Datenträger durch (`disk_flush`) | dasselbe über das Netzwerk zu den Kopien |
| Spiegel über zwei Datenträger mit Merkblock und Abgleich (`mir.c`) | Kopien auf anderen Hosts, je VM statt für den ganzen Datenspeicher |
| Liste geänderter Blöcke (`bk_dirty`) | dauerhaft gespeichert, für mehrere Ziele zugleich |
| Einstellungen in zwei Kopien mit Prüfsumme (`store.c`) | gemeinsames Protokoll mit Mehrheit |
| Umzug im Betrieb (`move.c`) | ohne erneute Anmeldung, mit weitergereichter Erlaubnis |
| TLS mit Fingerabdruck (`tls.c`) | gegenseitiger Nachweis mit Schlüsseln |
| Höchstens 16 VMs je Host | größere gemeinsame Liste mit eindeutigen Kennungen |
| Noch kein Watchdog | Treiber für den Watchdog verbreiteter Mainboards |

## Reihenfolge der Umsetzung

Jede Stufe ist für sich nützlich und endet mit einer klaren Prüfung.

| Schritt | Inhalt | Fertig, wenn |
|---|---|---|
| 1 | Hosts koppeln, gemeinsame Anzeige, Umzug ohne Anmeldung | ein entfernter Host keinen Zugriff mehr hat |
| 2 | Raft, gemeinsame Einstellungen, Zeuge | kein Test eine bestätigte Änderung verliert |
| 3 | Kopie im Takt, Start auf dem anderen Host von Hand | jeder Abbruch eine vollständige Kopie übrig lässt |
| 4 | Erlaubnis, Watchdog, automatischer Neustart | in keinem Test eine VM doppelt läuft |
| 5 | Sofort-Spiegel mit zwei und drei Kopien | nach jedem Ausfall alle bestätigten Daten da sind |
| 6 | Selbstheilung, Prüflauf, Aktualisierung ohne Ausfall | der Cluster eine Woche mit ständigen Störungen durchhält |
| 7 | Lastverteilung | Umzüge nie die Reserve für einen Ausfall aufbrauchen |
| 8 | Mitlaufender Schatten, falls gewünscht | der Nutzen die gemessenen Kosten rechtfertigt |

Raft und das Format der Nachrichten eignen sich gut, um gleich in [Rust](rust.md) zu entstehen.

## Wie die Robustheit geprüft wird

**Regeln, die nie verletzt werden dürfen:**
1. Keine VM läuft auf zwei Hosts gleichzeitig.
2. Was dem Gastsystem als gespeichert bestätigt wurde, ist nach einem Ausfall noch da, solange eine aktuelle Kopie besteht.
3. Eine bestätigte Änderung der Einstellungen geht nicht verloren.
4. Eine veraltete Kopie wird nie ohne ausdrückliche Entscheidung gestartet.

**Die Prüfungen:**
- **Rechenmodell:** Millionen zufälliger Abläufe mit verlorenen, doppelten und verspäteten Nachrichten, abstürzenden Hosts und ungenauen Zeitgebern. Jeder Fehler lässt sich mit seinem Startwert genau wiederholen.
- **Emulator:** drei Hosts, denen Tests mitten in der Arbeit Strom, Netzwerk oder Datenträger entziehen. Ein Programm in der VM führt Buch über jede bestätigte Schreibaktion und vergleicht danach.
- **Echte Hardware:** Vor allem Watchdog, Netzwerkkarten und Zwischenspeicher der Datenträger lassen sich nur dort verlässlich prüfen. Bis dahin gilt der automatische Neustart als Versuch.

## Noch zu entscheiden

- **Zahl der Hosts:** Davon hängt ab, ob der Zeuge gleich am Anfang nötig ist.
- **TPM, UEFI-Einstellungen und Snapshots:** TPM und UEFI-Einstellungen sollen mitgespiegelt werden. Snapshots bleiben zunächst auf ihrem Host.
- **Zweiter Standort:** Entfernte Hosts eignen sich für die Kopie im Takt. Der Sofort-Spiegel ist für dasselbe Gebäude gedacht.

## Grenzen dieser Recherche

Die Angaben zu anderen Lösungen stammen aus deren verlinkter Dokumentation, eigene Vergleichsmessungen gibt es nicht. Die Zeiten für KernVisor sind geplant und noch nicht gemessen.
