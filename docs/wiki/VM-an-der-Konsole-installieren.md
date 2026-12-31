So legst du eine VM direkt am Bildschirm des Hosts an und installierst darin ein Betriebssystem. Du brauchst nur die Tastatur, kein Netzwerk und keinen Browser. Als Beispiel dient Ubuntu 20.04, alle Aufnahmen stammen aus Version 0.67.

**Kurzfassung:** `I` ISO übernehmen, `N` VM anlegen, `S` starten, `C` Konsole öffnen.

## Vorbereitung

- KernVisor ist auf dem Rechner installiert, siehe [[Installation]]. Beim Start „ohne Installation“ fehlt der Datenspeicher für Festplatten und ISOs.
- Die ISO deines Betriebssystems liegt auf einem USB-Stick mit FAT32, exFAT oder NTFS, höchstens drei Ordner tief. FAT32 fasst nur Dateien bis 4 GB.

> Du möchtest erst einmal nur ausprobieren? Dann überspringe Schritt 1 und wähle in Schritt 2 das **mitgelieferte Linux**. Es läuft ohne Installation.

## 1. ISO vom USB-Stick übernehmen

1. Stecke den Stick an den Host und drücke im Hauptbildschirm `I`.
2. Wähle die ISO mit den Pfeiltasten aus. Erscheint sie noch nicht, sucht `F` erneut.
3. Bestätige mit Enter. Der Stick wird dabei nur gelesen.

![ISO auf dem USB-Stick gefunden](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-iso.png)

Nach dem Kopieren meldet KernVisor, dass die ISO bereitsteht. Mit Enter und danach Esc kommst du zurück zum Hauptbildschirm.

![Meldung nach dem Übernehmen der ISO](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-iso-fertig.png)

## 2. VM anlegen

Drücke `N`. Der Dialog fragt ein Feld nach dem anderen ab, Enter führt jeweils zum nächsten. Esc bricht ab, ohne etwas anzulegen.

Wähle zuerst das **Gastsystem**, also deine ISO:

![Auswahl des Gastsystems](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-gastsystem.png)

Danach folgen die übrigen Angaben:

![Name, Speicher, Prozessoren, Festplatte und Geräte](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-geraete.png)

| Feld | Beispiel | Hinweis |
|---|---|---|
| Name | `ubuntu` | frei wählbar |
| RAM in MB | `1024` | nach den Angaben des Betriebssystems |
| Prozessoren | `2` | erscheint, wenn der Host mehrere Kerne hat |
| Festplatte in MB | `5000` | 1 GB entspricht 1024 MB |
| Geräte | virtio | virtio für Linux, IDE oder AHCI/SATA für Systeme ohne virtio-Treiber |
| Start mit | BIOS | UEFI für neuere Systeme. Bleib nach der Installation bei deiner Wahl |

![Auswahl zwischen BIOS und UEFI](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-startart.png)

Mit dem letzten Enter ist die VM angelegt und steht in der Liste. „Arbeit 24%“ bedeutet, dass die Festplatte noch vorbereitet wird.

![Die neue VM in der Liste](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-angelegt.png)

## 3. Starten und Konsole öffnen

1. Drücke `S`. Wird die Festplatte noch vorbereitet, startet die VM danach von selbst.
2. Sobald in der Liste „läuft“ steht, öffnet `C` die Konsole der VM.
3. Wähle im Menü des Installationsmediums die Installation, bei diesem Beispiel „Install“.

![Der Ubuntu-Installer in der Konsole der VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/konsole-installer.png)

Ab hier führt dich der Installer des Betriebssystems. Alle Tasten gehen jetzt an die VM. Er richtet nur die virtuelle Festplatte ein, die Datenträger des Hosts bleiben unberührt.

Mit **F12** oder **Strg+]** kommst du zurück zum Hauptbildschirm. Die VM läuft dabei weiter, und mit `C` bist du jederzeit wieder in ihrer Konsole.

## 4. Nach der Installation

- Startet nach dem Neustart wieder der Installer, drücke `E`, bis beim CD-Laufwerk „leer“ steht, und starte die VM neu.
- Mit `A` startet die VM künftig zusammen mit dem Host.
- Mit `X` und dann `H` fährst du sie herunter.
- Mit `M` hältst du den frisch installierten Stand als Snapshot fest.

Alle Tasten stehen unter [[Tastatur am Host|Tastatur-am-Host]]. Im Browser geht es genauso, siehe [[Erste Schritte|Erste-Schritte]].
