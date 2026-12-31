# Geplante Verbesserungen

[English](../roadmap/improvements.md) · **Deutsch**

**Status:** Vorschläge auf Grundlage von Version 0.67. Sie ergänzen die großen Vorhaben [Rust](rust.md), [Cluster](cluster.md) und [Firewall](firewall.md).

## Zuerst: eine verlässliche Grundlage

### Auf echter Hardware erproben

- **Heute:** geprüft in den Emulatoren QEMU und Bochs.
- **Ziel:** eine Liste von Rechnern, Netzwerkkarten und Datenträgern, mit denen KernVisor nachweislich läuft.
- **Erster Schritt:** auf einem übrigen PC „ohne Installation ausprobieren“ starten und das Protokoll sichern.
- **Wichtig für:** alles Weitere, besonders den automatischen Neustart im Cluster.

### Tests bei jeder Änderung automatisch ausführen

- **Heute:** Die Tests laufen von Hand auf dem Entwicklungsrechner.
- **Ziel:** GitHub baut jede Änderung und führt schnelle Tests aus, der volle Prüflauf folgt vor jeder Veröffentlichung.
- **Erster Schritt:** den Bau und die Tests ohne Emulator einrichten, zum Beispiel `zip_test.py`.
- **Wichtig für:** Rust, weil altes und neues Modul dabei laufend verglichen werden.

### Windows und weitere Linux-Systeme als Gast prüfen

- **Heute:** Ubuntu 20.04 ist geprüft. Geräte, TPM und Secure Boot für Windows sind vorbereitet.
- **Ziel:** geprüfte Installation von Windows 11, einem aktuellen Ubuntu, Debian und Fedora.
- **Erster Schritt:** mit aktuellem Ubuntu und Debian beginnen, danach Windows mit AHCI/SATA und UEFI.

### Verschiedene Versionen miteinander verträglich machen

- **Heute:** Angehaltene VMs und der Umzug im Betrieb brauchen auf beiden Seiten dieselbe Version.
- **Ziel:** Der gespeicherte Zustand trägt eine Formatnummer, und benachbarte Versionen verstehen einander.
- **Erster Schritt:** das Format beschreiben und einen Test mit der jeweils vorigen Version ergänzen.
- **Wichtig für:** Cluster, damit sich Hosts nacheinander ohne Ausfall aktualisieren lassen.

## Danach: Sicherheit und Schutz der Daten

### Sicherungen verschlüsseln und nur Änderungen übertragen

- **Heute:** Jede Sicherung ist vollständig und unverschlüsselt, ebenso die Übertragung auf das Netzlaufwerk.
- **Ziel:** Nach einer vollständigen Sicherung folgen nur geänderte Blöcke, auf Wunsch verschlüsselt.
- **Erster Schritt:** Die Liste geänderter Blöcke so speichern, dass sie einen Neustart übersteht.
- **Wichtig für:** Cluster, denn die Kopie im Takt braucht dieselbe Liste.

### Freie Gast-Tools für Windows und Linux nutzen

- **Heute:** KernVisor fährt VMs über ACPI herunter und zeigt Hostnamen und IPv4-Adresse ohne Zusatzprogramm an. Eine Sicherung im laufenden Betrieb startet wie nach einem Stromausfall.
- **Ziel:** Der freie [QEMU Guest Agent](https://pve.proxmox.com/wiki/Qemu-guest-agent) hält das Gastsystem für Sicherungen und Snapshots kurz an, damit vorher alles auf der Festplatte steht. Unter Windows geschieht das über den eingebauten Dienst VSS.
- **Erster Schritt:** den Verbindungskanal zur VM (virtio-serial) und die Steuerung im Host bauen, zuerst mit Linux prüfen.
- **Sicherheit:** Der Agent bleibt freiwillig und bekommt nur die nötigen Befehle. Antwortet er nicht, läuft die Sicherung nach kurzer Zeit wie bisher weiter.
- **Windows:** Treiber und Agent gibt es frei auf der [virtio-win-ISO](https://github.com/virtio-win/virtio-win-pkg-scripts). Vorher muss Windows selbst als Gast geprüft sein.

### Aktualisierungen signieren und im Browser einspielen

- **Heute:** Eine Aktualisierung läuft über das Installationsmedium. Eine Prüfsumme zeigt, ob der Download vollständig ist.
- **Ziel:** Der Host prüft die Signatur, bevor er eine neue Version übernimmt, und kehrt bei Startproblemen zur vorigen zurück.
- **Erster Schritt:** Veröffentlichungen signieren. Der geheime Schlüssel bleibt außerhalb des Repositorys.

### Anmeldung mit zweitem Faktor

- **Heute:** Anmeldung mit Name und Passwort.
- **Ziel:** zusätzlich ein Einmalcode aus einer App (TOTP), je Konto einschaltbar, mit Ersatzcodes.
- **Erster Schritt:** das Verfahren samt Prüfung der Uhrzeit bauen. Der Zugang direkt am Host bleibt als Rettungsweg.

### VMs besser gegen Seitenkanalangriffe abschirmen

- **Heute:** Die Trennung der VMs ist dagegen nicht gehärtet.
- **Ziel:** bekannte Schutzmaßnahmen des Prozessors beim Wechsel zwischen VMs nutzen und auf Wunsch keine zwei VMs auf demselben Kern.
- **Erster Schritt:** anzeigen, welche Schwachstellen und Schutzfunktionen der Prozessor meldet.

## Später: Leistung und Umfang

### Geräte mehrerer VMs gleichzeitig bearbeiten

- **Heute:** Zugriffe auf virtuelle Geräte bearbeitet immer nur ein Kern zur Zeit.
- **Ziel:** eine eigene Sperre je VM statt einer für alle.
- **Erster Schritt:** messen, wie viel Zeit VMs mit Warten verbringen.

### Schnellere Netzwerkkarten unterstützen

- **Heute:** Karten von Intel und Realtek mit 1 Gbit/s, dazu Intel mit 2,5 Gbit/s.
- **Ziel:** Realtek 8125 und eine verbreitete 10-Gbit-Karte.
- **Wichtig für:** Cluster, weil der Sofort-Spiegel ein schnelles Netz braucht.

### VM-Festplatten auf gemeinsamem Speicher

- **Heute:** VMs liegen auf den Datenträgern des Hosts, das NAS dient für Sicherungen.
- **Ziel:** VMs direkt von einem Netzlaufwerk betreiben, über iSCSI, Fibre Channel oder NFS. Einzelheiten stehen im [Speicherkonzept](speicher.md).
- **Wichtig für:** Cluster, dort ist es einer der drei Wege.

### Dokumentierte Schnittstelle für eigene Skripte

- **Heute:** Die Weboberfläche nutzt eine interne Schnittstelle, die sich jederzeit ändern kann.
- **Ziel:** beschriebene, stabile Befehle und eigene Zugangsschlüssel mit begrenzten Rechten.

### PCI-Geräte an VMs durchreichen

- **Heute:** VMs sehen nur nachgebildete Geräte.
- **Ziel:** eine Netzwerk- oder Grafikkarte fest einer VM zuordnen.
- **Voraussetzung:** echte Hardware zum Testen und Unterstützung für die Speicherabschirmung des Rechners (IOMMU).

## Was zusammengehört

| Verbesserung | hilft Rust | hilft Cluster |
|---|---|---|
| Automatische Tests | ✓ | ✓ |
| Verträgliche Versionen | | ✓ |
| Liste geänderter Blöcke | | ✓ |
| Schnellere Netzwerkkarten | | ✓ |
| Gemeinsamer Speicher | | ✓ |
