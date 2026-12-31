## Eine VM sichern

Klicke bei der VM auf **Mehr** und **Sichern**. Die VM darf dabei weiterlaufen. Am saubersten ist die Sicherung einer heruntergefahrenen VM.

![Dialog VM sichern](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/vm-sichern.png)

| Ziel | Ergebnis |
|---|---|
| Netzlaufwerk | Der Host schreibt die Datei selbst, der Browser darf zu |
| KernVisor-Sicherung | Download als `.kvsicherung` |
| OVA | Download für VMware und VirtualBox, siehe [[Umziehen und Austauschen\|Umziehen-und-Austauschen]] |

Enthalten sind Festplatten, Arbeitsspeichergröße, Prozessoren, Geräteart, UEFI-Einstellungen und TPM. Nicht enthalten sind Snapshots und eingelegte ISOs.

> Sicherungen sind **nicht verschlüsselt** und enthalten alles, was auf den Festplatten steht. Bewahre sie entsprechend sicher auf.

## Netzlaufwerk (NAS) einrichten

1. Schalte auf dem Netzlaufwerk den **NFS-Dienst** ein (Version 3, TCP) und gib einen Ordner für die Adresse des Hosts zum Lesen und Schreiben frei. Das geht mit Synology, QNAP, TrueNAS und jedem Linux-Rechner.
2. Klicke unter **Netzwerke** bei „Sicherungen auf ein Netzlaufwerk“ auf **Einrichten**.
3. Trage Adresse und Ordner ein und klicke auf **Speichern und prüfen**.

![Netzlaufwerk einrichten](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/nas-einrichten.png)

NFS überträgt unverschlüsselt. Nutze es deshalb nur in einem Netz, dem du vertraust.

## Automatisch sichern

Im Dialog **Sichern** führt **Ändern** beim Zeitplan zu Wochentagen, Uhrzeit und Aufbewahrung.

![Zeitplan für Sicherungen](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/sicherung-zeitplan.png)

- Mehrere VMs kommen nacheinander an die Reihe.
- Klappt eine Sicherung nicht, versucht es der Host noch zweimal und zeigt einen Alarm.
- Der Zeitplan löscht nur Dateien, die er selbst angelegt hat.

## Wiederherstellen

Es entsteht immer eine **neue VM** mit eigenen MAC-Adressen. Vorhandene VMs bleiben, wie sie sind.

- **Vom Netzlaufwerk:** Unter **Netzwerke** auf **Sicherungen** klicken und **Wiederherstellen** wählen. Dort stehen auch Sicherungen anderer KernVisor-Hosts.
- **Aus einer Datei:** Bei den VMs auf **Aus Datei** klicken.

![Liste der Sicherungen auf dem Netzlaufwerk](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/nas-sicherungen.png)

## Einstellungen des Hosts sichern

Unter **Netzwerke**, „Einstellungen sichern“ lädst du die Einstellungen als JSON-Datei herunter. Passwörter und Schlüssel sind bewusst nicht enthalten. Beim Wiederherstellen kommen Bezeichnung, Zeit-Einstellungen und virtuelle Netzwerke zurück. Adresse und Konten richtest du neu ein.
