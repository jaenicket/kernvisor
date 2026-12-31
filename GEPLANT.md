# Geplant

[English](ROADMAP.md) · **Deutsch**

Diese Liste zeigt, was für KernVisor vorgesehen ist. Die Reihenfolge ist ein Vorschlag, feste Termine gibt es nicht.

## Große Vorhaben

- [ ] **Schrittweise Umsetzung in Rust:** Zuerst wechseln die Teile, die fremde Dateien und Netzwerkdaten verarbeiten. So schützt die Sprache dort, wo es am meisten nützt, und KernVisor bleibt durchgehend lauffähig. [Vorschläge zur Umsetzung](docs/geplant/rust.md)
- [ ] **Betrieb als Cluster:** Fällt ein Host aus, starten seine VMs automatisch auf einem anderen. Wichtige VMs speichern gleichzeitig auf mehreren Hosts, damit gespeicherte Daten erhalten bleiben. [Ausführliches Konzept](docs/geplant/cluster.md)
- [ ] **Integrierte Firewall für Hosts und VMs:** Einfache Regeln legen fest, wer den Host erreicht und welche Verbindungen jede VM annehmen und aufbauen darf. Der Schutz wirkt außerhalb des Gastsystems und lässt sich von dort nicht abschalten. [Vorschläge zur Umsetzung](docs/geplant/firewall.md)
- [ ] **Externer Speicher über Fibre Channel und S3:** Sicherungen liegen verschlüsselt und vor dem Löschen geschützt auf S3. Laufende VMs nutzen gemeinsamen Speicher über iSCSI und Fibre Channel. [Ausführliches Konzept](docs/geplant/speicher.md)

## Wichtige Verbesserungen

Einzelheiten stehen unter [Geplante Verbesserungen](docs/geplant/verbesserungen.md).

**Zuerst: eine verlässliche Grundlage**

- [ ] Auf echter Hardware erproben
- [ ] Tests bei jeder Änderung automatisch ausführen
- [ ] Windows und weitere Linux-Systeme als Gast prüfen
- [ ] Verschiedene Versionen miteinander verträglich machen

**Danach: Sicherheit und Schutz der Daten**

- [ ] Sicherungen verschlüsseln und nur Änderungen übertragen
- [ ] Freie Gast-Tools für Windows und Linux nutzen
- [ ] Aktualisierungen signieren und im Browser einspielen
- [ ] Anmeldung mit zweitem Faktor
- [ ] VMs besser gegen Seitenkanalangriffe abschirmen

**Später: Leistung und Umfang**

- [ ] Geräte mehrerer VMs gleichzeitig bearbeiten
- [ ] Schnellere Netzwerkkarten unterstützen
- [ ] VM-Festplatten auf gemeinsamem Speicher
- [ ] Dokumentierte Schnittstelle für eigene Skripte
- [ ] PCI-Geräte an VMs durchreichen
