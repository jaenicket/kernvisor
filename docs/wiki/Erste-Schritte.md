In vier Schritten von der Installation zur ersten laufenden VM. Lieber ohne Browser? Dann hilft [[VM an der Konsole installieren|VM-an-der-Konsole-installieren]].

## 1. Passwort am Host festlegen

Der Host holt sich seine Adresse per DHCP und zeigt sie auf dem Bildschirm. Drücke dort `W` und dann `P` und lege ein Passwort mit mindestens 8 Zeichen fest. Vorher bleibt die Weboberfläche gesperrt.

![Netzwerkseite am Host mit Adresse und Fingerabdruck](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/fingerabdruck-am-host.png)

*Bildschirm des Hosts, Aufnahme aus Version 0.4*

## 2. Im Browser anmelden

1. Öffne an einem Rechner oder Handy im selben Netzwerk `https://<Adresse des Hosts>`.
2. Der Browser zeigt beim ersten Besuch eine Warnung, weil der Host sein Zertifikat selbst ausstellt. Vergleiche den **SHA-256-Fingerabdruck** im Zertifikat mit dem am Host unter `W`.
3. Stimmen beide überein, bestätige die Ausnahme und melde dich als `admin` an.

![Anmeldung im Browser](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/anmeldung.png)

## 3. ISO hochladen

Klicke bei „ISO-Abbilder“ auf **ISO hochladen** und wähle das Installationsmedium deines Betriebssystems. Zum schnellen Ausprobieren geht es auch ohne ISO, KernVisor bringt ein kleines Linux mit.

<details>
<summary>Ohne Netzwerk: ISO vom USB-Stick übernehmen</summary>

1. Kopiere die ISO auf einen Stick mit FAT32, exFAT oder NTFS, höchstens drei Ordner tief. FAT32 fasst nur Dateien bis 4 GB.
2. Wirf den Stick in Windows aus, bevor du ihn abziehst.
3. Drücke am Host `I`, wähle die ISO und bestätige mit Enter. Der Stick wird nur gelesen.

</details>

## 4. VM anlegen und starten

Klicke auf **Neue VM**.

![Dialog zum Anlegen einer VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/neue-vm.png)

| Feld | Empfehlung |
|---|---|
| Gastsystem | die hochgeladene ISO oder das mitgelieferte Linux |
| Prozessoren | 1 oder 2 genügen für den Anfang |
| Arbeitsspeicher | nach den Angaben des Betriebssystems |
| Start mit | UEFI für neuere Systeme, sonst BIOS. Nach der Installation dabei bleiben |
| Virtuelle Geräte | virtio für Linux, AHCI/SATA für Systeme ohne virtio-Treiber |

Danach auf **Anlegen**, **Starten** und **Bildschirm** klicken. Die neue Festplatte wird zuerst vorbereitet, bei großen Festplatten dauert das einige Minuten.

Ein Klick auf den Bildschirm der VM fängt die Maus ein, **Esc** gibt sie wieder frei.

![Ubuntu-Installation in einer VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/ubuntu-installer-in-vm.png)

*Installation von Ubuntu in einer VM, Aufnahme aus einer früheren Version*

Glückwunsch, deine erste VM läuft! Alle Einstellungen findest du unter [[Virtuelle Maschinen|Virtuelle-Maschinen]].
