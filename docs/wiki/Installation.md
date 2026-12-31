## Das brauchst du

- einen 64-Bit-Rechner mit **Intel VT-x** (mit EPT und Unrestricted Guest, ab etwa 2010) oder **AMD-V** (mit Nested Paging)
- mindestens 1 GB Arbeitsspeicher
- einen Datenträger ab 256 MB an SATA (AHCI) oder NVMe
- eine kabelgebundene Netzwerkkarte:
  - **Intel** mit 1 oder 2,5 Gbit/s (PRO/1000, I210 bis I226)
  - **Realtek** RTL8139C+, 8111, 8168 oder 8169
  - **AMD PCnet-PCI**, zum Beispiel in VirtualBox
- einen USB-Stick für das Installationsmedium

WLAN, 10-Gbit-Karten und Realtek 8125 werden noch nicht unterstützt.

Die fertige ISO-Datei lädst du unter [Releases](https://github.com/jaenicket/kernvisor/releases) herunter. Mit der SHA-256-Prüfsumme neben der Datei prüfst du auf Wunsch, ob der Download vollständig ist. Selbst bauen geht auch, siehe [Anleitung im Repository](https://github.com/jaenicket/kernvisor#selbst-bauen-ubuntu-2404).

## Rechner vorbereiten

Stelle im BIOS oder UEFI des Rechners ein:

1. Intel VT-x oder AMD-V (oft „SVM“) **einschalten**
2. Secure Boot **ausschalten**
3. SATA auf **AHCI** stellen

## Erst ausprobieren

Schreibe die ISO mit Rufus (DD-Modus), balenaEtcher oder `dd` auf den USB-Stick und starte davon. **„Ohne Installation ausprobieren“** verändert keinen Datenträger. So siehst du in Ruhe, ob dein Rechner passt.

## Installieren

1. Vom USB-Stick starten und **„KernVisor installieren“** wählen.
2. Den Datenträger auswählen und `LOESCHEN` eintippen.
3. Den Stick entfernen und neu starten.

> **Achtung:** Bei der Installation werden alle Daten auf dem gewählten Datenträger gelöscht.

Weiter geht es mit den [[ersten Schritten|Erste-Schritte]].

## Aktualisieren

Findet der Installer auf dem Datenträger schon KernVisor, bietet er mit `A` eine Aktualisierung an. VMs, Festplatten und ISOs bleiben erhalten.

- Fahre angehaltene VMs vorher herunter. Sie lassen sich nur mit derselben Version fortsetzen.
- Sichere wichtige VMs vorher, siehe [[Sichern und Wiederherstellen|Sichern-und-Wiederherstellen]].
- Nutzt du einen Spiegel, lass beide Datenträger angeschlossen.
- Zurück zu einer älteren Version geht es danach nicht mehr.

## Wenn der Start hängt

| Beobachtung | Lösung |
|---|---|
| Probleme mit mehreren Kernen | Im Startmenü `e` drücken, am Ende der Zeile mit `mode=run` das Wort `nosmp` ergänzen und mit Strg+X starten |
| Rechner bleibt an einem USB-Controller stehen | Im Startmenü `e` drücken, `nousb` an die Zeile mit `kernvisor.elf` anhängen und mit F10 starten. USB-Geräte sind dann nicht nutzbar |
| Datenträger mit 4096-Byte-Sektoren startet nicht | Den Rechner mit UEFI statt BIOS starten |
