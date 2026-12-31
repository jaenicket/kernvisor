# Externer Speicher über Fibre Channel und S3: Konzept

[English](../roadmap/storage.md) · **Deutsch**

**Status:** Entwurf vom 31. Dezember 2026, noch nichts davon ist umgesetzt. Alle Größen und Zeiten sind vorgeschlagene Startwerte.

## Kurzfassung

Fibre Channel und S3 lösen zwei verschiedene Aufgaben:

| | Fibre Channel (FC) | S3 |
|---|---|---|
| Was es ist | ein eigenes, schnelles Netz zu einem Speichersystem | Ablage für Dateien über HTTPS, in der Cloud oder im eigenen Haus |
| Wofür es passt | **laufende VMs** | **Sicherungen**, ISOs und Vorlagen |
| Nötige Hardware | FC-Karte, meist Switch, Speichersystem | keine, das Netzwerk genügt |
| Nutzen im Cluster | alle Hosts erreichen dieselben Festplatten | Kopie außer Haus für den Notfall |

**Empfohlene Reihenfolge:**

1. **Sicherungen auf S3.** Das bringt den größten Schutz vor Datenverlust und braucht keine neue Hardware.
2. **iSCSI** als Grundlage für gemeinsamen Speicher. Es nutzt dieselben Speicherbefehle wie FC, läuft aber über das vorhandene Netzwerk und lässt sich im Emulator prüfen.
3. **Fibre Channel** mit einer Kartenfamilie, sobald Hardware zum Testen da ist.
4. **NVMe über TCP** später, als schneller Weg über gewöhnliche Netzwerke.

```mermaid
flowchart LR
  V["Laufende VMs"] --> L["Lokale Datenträger<br>heute vorhanden"]
  V --> G["Gemeinsame Schicht<br>mehrere Wege, Sperren"]
  G --> I["iSCSI"]
  G --> F["Fibre Channel"]
  G -.-> N["NVMe über TCP"]
  S["Sicherungen"] --> A["NAS über NFS<br>heute vorhanden"]
  S --> O["S3"]
```

## Sofort nutzbar: ein Vermittler

Wer schon ein FC-Speichersystem hat, kann es über einen Umweg für Sicherungen verwenden. Ein kleiner Linux-Server mit FC-Karte bindet den Speicher ein und gibt ihn über NFS weiter. KernVisor sichert dorthin wie auf jedes andere NAS. Diesen Aufbau haben wir noch nicht ausprobiert.

## Was andere Lösungen zeigen

| Lösung | Verfahren | Was KernVisor übernimmt |
|---|---|---|
| **Proxmox VE** | Speicher über iSCSI, FC und NVMe wird [gleich behandelt und mit LVM in virtuelle Festplatten geteilt](https://pve.proxmox.com/pve-docs/chapter-pvesm.html). Sperren gelten im ganzen Cluster. | eine gemeinsame Schicht für alle Anschlüsse, Sperren im Cluster |
| **VMware VMFS** | Jeder Host schreibt [alle 3 Sekunden ein Lebenszeichen](https://knowledge.broadcom.com/external/article/330024/vmfs-heartbeat-and-usage-of-ats.html) auf den gemeinsamen Speicher. Ein unteilbarer Vergleichen-und-Schreiben-Befehl verhindert, dass verspätete Zugriffe neuere überschreiben. | derselbe Befehl schützt die Verwaltungsdaten |
| **VMware bei Ausfall aller Wege** | [Zugriffe der VMs werden weiter wiederholt](https://docs.vmware.com/en/VMware-vSphere/8.0/vsphere-storage/GUID-75214ECC-DC3B-4C06-95D4-221A8C03B94A.html), für alles andere gilt eine Grenze von 140 Sekunden. | VM anhalten statt Fehler melden |
| **FreeBSD** | Der Treiber `isp` unterstützt [QLogic-Karten von 4 bis 64 Gbit/s](https://src.rcs.uwaterloo.ca/raw/freebsd-src/share/man/man4/isp.4) und steht unter einer BSD-Lizenz. | Vorlage für den FC-Treiber, die Lizenz verträgt sich mit der MIT-Lizenz von KernVisor |
| **Proxmox Backup Server** | Sicherungen auf S3 mit [eigenem lokalem Zwischenspeicher, empfohlen 64 bis 128 GiB](https://lists.proxmox.com/pipermail/pbs-devel/2025-July/014331.html). Auf einen Speicherbereich darf [nur eine laufende Installation](https://lists.proxmox.com/pipermail/pbs-devel/2025-July/014062.html) zugreifen. | eigener Bereich je Host, HTTPS als Pflicht |
| **LSVD** (Forschung) | Virtuelle Festplatten auf S3 mit [schneller SSD als Zwischenspeicher](https://rs3lab.github.io/assets/papers/2022/hajkazemi-aschenbrenner:lsvd.pdf). Geht die SSD verloren, fehlen auch bestätigte Daten. | Begründung, warum laufende VMs nicht auf S3 liegen sollen |

## Teil 1: Sicherungen auf S3

### Ablauf

1. Die Sicherung wird **vor dem Senden verschlüsselt**. Der Anbieter sieht nur unlesbare Daten.
2. Sie geht in Teilen auf die Reise. S3 erlaubt [bis zu 10.000 Teile mit mindestens 5 MiB](https://docs.amazonaws.cn/en_us/AmazonS3/latest/userguide/qfacts.html), daher wächst die Größe der Teile mit der Festplatte.
3. Jeder Teil trägt eine Prüfsumme. Bei Amazon [rechnet S3 sie nach und nimmt beschädigte Daten nicht an](https://docs.aws.amazon.com/AmazonS3/latest/userguide/checking-object-integrity-upload.md).
4. Reißt die Verbindung ab, geht es beim letzten fertigen Teil weiter.
5. Erst wenn alle Teile da sind, wird die Sicherung sichtbar. Halbe Sicherungen erscheinen so nie in der Liste.
6. Eine [Bedingung beim Schreiben](https://docs.aws.amazon.com/AmazonS3/latest/userguide/conditional-writes.html) verhindert, dass zwei Hosts dieselbe Sicherung überschreiben.
7. Ältere Sicherungen verschwinden erst, wenn die neue vollständig ist, wie heute beim NAS.

### Schutz vor Löschen und Erpressung

S3 kann Dateien für eine feste Zeit sperren ([Object Lock](https://docs.aws.amazon.com/AmazonS3/latest/userguide/object-lock.md)). In der strengen Einstellung kann sie bis dahin kein Benutzer löschen, auch nicht der Inhaber des Kontos. Selbst wer KernVisor übernimmt, kommt dann an diese Sicherungen nicht heran.

- **Empfehlung:** 14 bis 30 Tage sperren. Die milde Einstellung eignet sich zum Ausprobieren.
- **Zugangsdaten:** ein eigener Schlüssel nur für diesen Speicherbereich, ohne das Recht, Sperren aufzuheben.
- **Zu beachten:** Gesperrte Sicherungen kosten bis zum Ablauf Speicherplatz.

### Der Schlüssel

Ohne Schlüssel lässt sich keine Sicherung wiederherstellen. Deshalb zeigt KernVisor ihn beim Einrichten einmal an und lässt sich bestätigen, dass er **außerhalb des Hosts** aufbewahrt wird. Eine Probe-Wiederherstellung prüft das.

### Später: nur Änderungen übertragen

Im zweiten Schritt besteht eine Sicherung aus kleinen Stücken und einem Inhaltsverzeichnis. Gleiche Stücke werden nur einmal gespeichert. Das spart viel Übertragung, verlangt aber mehr Sorgfalt: Ein Stück darf erst verschwinden, wenn es keine Sicherung mehr braucht, und seine Sperre muss so lange gelten wie die der neuesten Sicherung.

### Welcher S3-Speicher passt?

S3 ist heute der Name einer weit verbreiteten Schnittstelle. Nicht jeder Anbieter kann alles, deshalb prüft KernVisor beim Einrichten, was vorhanden ist.

| Ort | Beispiele | Hinweis |
|---|---|---|
| Cloud | Amazon S3 und kompatible Anbieter | Kosten für Speicher, Zugriffe und das Zurückholen vorher prüfen |
| Eigenes Haus | [Ceph, Garage](https://lwn.net/Articles/1077739/) | Ceph ist umfangreich, Garage klein. Garage kennt laut diesem Vergleich keine Versionen, damit entfällt auch die Sperre nach dem Vorbild von Amazon |
| Eigenes Haus | MinIO | für neue Aufbauten nicht mehr zu empfehlen, das freie Projekt wurde [im Februar 2026 archiviert](https://lwn.net/Articles/1077739/) |

Mindestens eine Sicherung sollte außer Haus liegen. S3 auf demselben Gerät wie das NAS schützt nicht vor Brand oder Diebstahl.

### Warum laufende VMs nicht auf S3 gehören

Eine VM schreibt ständig kleine Mengen und wartet auf jede Bestätigung. S3 ist für große, fertige Dateien gemacht. Ein schneller Zwischenspeicher hilft, doch solange Daten nur dort liegen, gehen sie mit ihm verloren. Das widerspricht dem Ziel, möglichst nichts zu verlieren.

## Teil 2: gemeinsamer Speicher über iSCSI und Fibre Channel

### Eine Schicht für alle Anschlüsse

FC und iSCSI übertragen dieselben Speicherbefehle (SCSI). Alles, was sie gemeinsam brauchen, entsteht deshalb nur einmal:

| Baustein | Aufgabe |
|---|---|
| **Mehrere Wege** | Fällt ein Kabel, eine Karte oder ein Switch aus, läuft der Zugriff über den zweiten Weg weiter |
| **Eindeutige Kennung** | Der Host erkennt denselben Speicher auf allen Wegen als einen einzigen |
| **Reservierung** | Der Speicher selbst weist Hosts ohne Berechtigung ab |
| **Viele Anfragen gleichzeitig** | Heute bearbeitet KernVisor Zugriffe nacheinander. Bei entferntem Speicher würde das bremsen |
| **Dauerhaftes Speichern** | Ein Flush der VM reicht bis in das Speichersystem |
| **Freigeben** | Gelöschte Bereiche gibt der Host an das Speichersystem zurück |

### Schutz vor doppeltem Schreiben

Zwei Hosts, die ungeregelt auf denselben Speicher schreiben, zerstören die Daten. Deshalb wächst die Freigabe in zwei Stufen:

1. **Ein Speicherbereich gehört genau einem Host.** Er reserviert ihn beim Speichersystem, andere werden dort abgewiesen. Das ist einfach und sicher.
2. **Mehrere Hosts teilen sich einen Bereich.** Das kommt erst mit dem [Cluster](cluster.md). Jede VM hat dann genau einen Besitzer, und die Mehrheit der Hosts vergibt den Platz.

Beherrscht ein Speichersystem die Reservierung nicht, lehnt KernVisor es für den gemeinsamen Betrieb ab.

### Bezug zum Cluster

- Gemeinsamer Speicher macht Umzüge schnell, weil nur der Arbeitsspeicher wandert.
- Nach einem Hostausfall startet eine VM auf einem anderen Host mit denselben Daten.
- **Das Speichersystem selbst wird zum wichtigsten Einzelteil.** Es braucht zwei Steuerungen, zwei Netzteile und gespiegelte Datenträger. Der Sofort-Spiegel zwischen Hosts kommt ohne ein solches Gerät aus.

### Schritt A: iSCSI

- Läuft über gewöhnliche Netzwerkkarten. Sinnvoll sind 10 Gbit/s, siehe [Schnellere Netzwerkkarten](verbesserungen.md).
- Gehört in ein eigenes Netzwerk oder VLAN, denn iSCSI überträgt die Daten ohne eigene Verschlüsselung.
- Hosts weisen sich gegenseitig mit CHAP aus. Prüfsummen für jedes Paket sind eingeschaltet.
- Freie Gegenstellen für Tests gibt es in Linux.

### Schritt B: Fibre Channel

- **Eine Kartenfamilie zuerst.** Vorschlag: QLogic mit 16 oder 32 Gbit/s (Reihen 2690 und 2740). Der offene FreeBSD-Treiber dient als Vorlage.
- **Code aus Linux scheidet als Vorlage zum Übernehmen aus.** Er steht unter der GPL, KernVisor unter der MIT-Lizenz.
- **Firmware der Karte:** Viele Karten brauchen eine Datei des Herstellers. Sie darf [nur unverändert und nur für zugelassene Produkte](https://scancode-licensedb.aboutcode.org/qlogic-firmware) weitergegeben werden. KernVisor nutzt möglichst die Firmware auf der Karte oder lässt die Datei beim Einrichten hochladen.
- **Zuordnung am Switch und Speicher** (Zoning): Die Oberfläche zeigt die weltweit eindeutige Adresse jeder Karte zum Kopieren an.
- **FC über Ethernet (FCoE) ist nicht vorgesehen.** Red Hat hat die Software dafür schon mit [RHEL 7.4 als veraltet eingestuft](https://access.redhat.com/node/3136321).
- **Hardware zum Testen ist Pflicht.** Unser Emulator bildet keine FC-Karte nach.

### Schritt C: NVMe über TCP

In einem [Vergleich von Dell](https://www.delltechnologies.com/asset/en-us/products/storage/industry-market/h18892-nvme-transport-performance-comparison.pdf) lag NVMe über TCP mit 25 Gbit/s beim Schreiben etwa gleichauf mit FC bei 32 Gbit/s und beim Lesen bis zu 20 % dahinter. iSCSI war dort am langsamsten. Dell verkauft solche Systeme, der Vergleich ist also nicht unabhängig. Für neue Aufbauten ohne vorhandenes FC-Netz ist das trotzdem ein guter Weg.

## Was bei welcher Störung geschieht

| Störung | Verhalten | Verlust |
|---|---|---|
| Ein Weg zum Speicher fällt aus | der zweite Weg übernimmt, Alarm | keiner |
| Alle Wege fallen aus | VMs halten an und laufen weiter, sobald der Speicher wieder da ist | keiner, solange der Host läuft |
| Speichersystem fällt endgültig aus | Wiederherstellung aus der Sicherung | Änderungen seit der letzten Sicherung |
| Speicherbereich ist voll | Warnung ab 80 %, betroffene VMs halten an | keiner |
| Internet fällt während der Sicherung aus | Fortsetzung beim letzten fertigen Teil | keiner |
| S3 meldet falsche Zugangsdaten | Alarm, ältere Sicherungen bleiben | keiner, die neue Sicherung fehlt |
| Jemand löscht Sicherungen mit gestohlenem Zugang | gesperrte Sicherungen bleiben erhalten | keiner innerhalb der Sperrfrist |

## Was im Quellcode schon passt

| Vorhanden | Noch nötig |
|---|---|
| Einheitliche Schnittstelle für Datenträger (`struct blk`) | gleichzeitige Anfragen statt einer nach der anderen |
| Einfache SCSI-Befehle für CD und USB (`scsi_rw`) | große Speicher, Reservierung, mehrere Wege |
| Flush bis zum Datenträger bei SATA und NVMe | dasselbe für entfernten Speicher |
| Sicherung auf NFS mit Zeitplan, Aufbewahrung und Fortsetzen (`nas.c`) | S3 als zweites Ziel mit denselben Regeln |
| Ausgehende HTTPS-Verbindungen (`tls.c`) | Zertifikate üblicher Anbieter: RSA-Signaturen und die Prüfung über Zertifizierungsstellen |
| SHA-256 (`crypto.c`), eine Prüfsumme je Block | Anmeldung an S3 (Signatur Version 4) und Verschlüsselung der Sicherungen |
| Uhrzeit vom Zeitserver und Auflösung seines Namens (`clock.c`) | Namensauflösung auch für S3. Eine richtige Uhr ist Voraussetzung für die Anmeldung |

## Reihenfolge der Umsetzung

| Schritt | Inhalt | Fertig, wenn |
|---|---|---|
| 1 | S3 als Ziel für vollständige, verschlüsselte Sicherungen | eine Sicherung nach zehn Abbrüchen vollständig ist und sich auf einem anderen Host wiederherstellen lässt |
| 2 | Sperre gegen Löschen, Prüfung der Fähigkeiten des Anbieters | Löschversuche innerhalb der Frist scheitern |
| 3 | Gemeinsame Schicht und iSCSI, ein Host je Speicherbereich | eine VM den Ausfall eines Weges unter Last ohne Fehler übersteht |
| 4 | Fibre Channel mit einer Kartenfamilie | dieselben Prüfungen auf echter Hardware bestehen |
| 5 | Nur Änderungen auf S3 übertragen | jede Sicherung auch nach dem Löschen älterer lesbar bleibt |
| 6 | Gemeinsame Speicherbereiche im Cluster | in keinem Test zwei Hosts dieselbe VM beschreiben |
| 7 | NVMe über TCP | Messungen einen Vorteil gegenüber iSCSI zeigen |

## Noch zu entscheiden

- **Welche Hardware ist vorhanden?** FC-Karten, Switch und Speichersystem bestimmen die erste Kartenfamilie. Ohne FC-Netz sind iSCSI oder später NVMe über TCP günstiger.
- **Welcher S3-Speicher?** Für die Sperre gegen Löschen muss der Anbieter sie unterstützen.
- **Starten vom FC-Speicher:** KernVisor selbst startet zunächst weiter von einem lokalen Datenträger.

## Grenzen dieser Recherche

Die Angaben zu anderen Lösungen stammen aus den verlinkten Quellen. Eigene Messungen gibt es nicht. Ob die Firmware auf den genannten Karten genügt, muss ein Versuch mit echter Hardware zeigen.
