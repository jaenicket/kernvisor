# KernVisor 0.67

[English](README.md) · **Deutsch**

Ein eigenständiger Typ-1-Hypervisor für x86-64 mit eigenem Kernel. Er ist aus öffentlicher Dokumentation
(Intel SDM, AMD APM, ACPI-, AHCI-, NVMe-, xHCI-, EHCI-, UHCI-, OHCI- und virtio-Spezifikation) neu geschrieben und enthält keinen Code von VMware.

**Herunterladen:** Fertige ISO-Dateien stehen unter [Releases](https://github.com/jaenicket/kernvisor/releases). Bebilderte Hilfe gibt es im [Wiki](https://github.com/jaenicket/kernvisor/wiki). Was als Nächstes kommt, steht unter [Geplant](GEPLANT.md).

## Grundlage der Virtualisierung
KernVisor nutzt **hardwaregestützte Virtualisierung**, also die Virtualisierungsfunktionen, die im Prozessor eingebaut sind:

| Prozessor | Virtualisierung der CPU | Virtualisierung des Speichers |
|---|---|---|
| Intel | VT-x (VMX) mit Unrestricted Guest | Extended Page Tables (EPT) |
| AMD | AMD-V (SVM) | Nested Paging (NPT) |

- **Eigener Hypervisor:** Der Kernel von KernVisor steuert diese Funktionen direkt (`vmx.c`, `svm.c`). Er **baut nicht auf KVM, Xen, Hyper-V oder VMware auf**, und darunter läuft kein Linux.
- **Vollvirtualisierung:** Gastsysteme laufen unverändert. PC-Geräte wie IDE, AHCI und eine Intel-Netzwerkkarte bildet KernVisor selbst nach.
- **Schneller mit virtio:** Bringt das Gastsystem virtio-Treiber mit, kann es für Festplatte und Netzwerk virtio-Geräte nutzen (Paravirtualisierung).
- **Fremde Bestandteile in den VMs:** Als Firmware dient SeaBIOS oder OVMF. Das mitgelieferte Linux ist nur ein Gastsystem.
- **Kein Quellcode von KVM oder QEMU:** Beide sind nicht Teil des Kernels. KernVisor bildet zwei **Schnittstellen** nach, die von Emulatoren bekannt sind, weil die Firmware sie erwartet: `fw_cfg` von QEMU und die Grafikerweiterung von Bochs. Der Code dafür ist eigenständig.
- **QEMU und Bochs** dienen als Testumgebung. Die Patches in `tests/` ändern QEMU für diesen Zweck, stehen unter dessen Lizenz (GPL-2.0) und sind nicht auf der ISO enthalten.

## Installation
1. ISO auf einen USB-Stick schreiben (Rufus im DD-Modus, balenaEtcher oder `dd`) oder als CD in eine Test-VM einlegen.
2. Im BIOS/UEFI Intel VT-x bzw. AMD-V (SVM) einschalten, Secure Boot ausschalten, SATA auf AHCI stellen.
3. Vom Medium starten und „KernVisor installieren“ wählen. „Ohne Installation ausprobieren“ verändert keinen Datenträger.
4. Datenträger wählen und `LOESCHEN` eintippen. **Alle Daten auf diesem Datenträger werden dabei gelöscht.**
5. Medium entfernen und neu starten.

**Aktualisieren:** Liegt auf dem Datenträger schon KernVisor, bietet der Installer mit A eine Aktualisierung an.
VMs, Festplatten und ISOs bleiben dabei erhalten. Zurück zu einer älteren Version geht es danach nicht mehr.

## Netzwerkkarten des Hosts
Für die eigene Netzwerkverbindung des Hosts bringt KernVisor Treiber für die gängigen kabelgebundenen Karten mit:
- **Intel** Gigabit und 2,5 Gigabit (PRO/1000, I210 bis I226 und verwandte Reihen).
- **Realtek** (RTL8139C+, RTL8168/8111 und RTL8169).
- **AMD PCnet-PCI** (Am79C970) – unter anderem die Standardkarte in VirtualBox.

Diese Karten decken die allermeisten Rechner und virtuellen Umgebungen ab. Da zurzeit keine echte Hardware zum Testen zur Verfügung steht, sind die Treiber in Emulatoren (QEMU) geprüft, die dieselben Karten nachbilden. Findet KernVisor beim Start eine Karte, die es noch nicht kennt, meldet es das am Bildschirm; dann hilft eine der genannten Karten weiter.

**Zwei Karten für mehr Ausfallsicherheit.** Stecken zwei bis vier dieser Karten im Host, arbeitet eine davon, die übrigen stehen bereit. Verliert die arbeitende Karte ihre Verbindung, übernimmt die nächste nach etwa einer Sekunde. Der Host behält dabei seine Adresse, und
offene Verbindungen der VMs und der Weboberfläche laufen weiter. Ein Alarm nennt die Karte ohne Verbindung, im „Überblick“ stehen alle Karten. Ist das Kabel wieder verbunden, dient diese Karte als neue Reserve.
Schließe alle Karten an dasselbe Netzwerk an, am besten an zwei verschiedene Switches. Der Host erkennt einen Ausfall an der Leitung zum Switch. Ist erst dahinter etwas unterbrochen, bemerkt er das nicht. Die Karten teilen sich die Last nicht auf.
Bei PCnet-Karten lässt sich ein gezogenes Kabel nicht erkennen.

## Weboberfläche und Netzwerk
1. Netzwerkkabel anschließen. Der Host holt sich per DHCP selbst eine Adresse und zeigt sie auf dem Bildschirm an.
2. Am Host `W` und dann `P` drücken und ein Passwort mit mindestens 8 Zeichen festlegen. Vorher bleibt die Weboberfläche gesperrt.
3. Im Browser eines Rechners oder Handys im selben Netzwerk `https://<Adresse>` öffnen und als `admin` anmelden.
   Beim ersten Besuch warnt der Browser, weil der Host sein Zertifikat selbst ausstellt. Vergleiche den SHA-256-Fingerabdruck im
   Zertifikat mit dem, den der Host unter `W` anzeigt. Stimmen beide überein, kannst du die Ausnahme bestätigen.

Im Browser kannst du VMs anlegen, starten, herunterfahren und löschen, ihren Bildschirm bedienen, ISO-Dateien direkt hochladen,
CDs wechseln, das Protokoll lesen und den Host neu starten. Adresse und VLAN des Hosts
änderst du im Browser unter „Netzwerke“ oder am Host mit `W`.

Unter „Netzwerke“ gibst du dem Host auch eine frei wählbare **Bezeichnung**. Sie erscheint oben in der Weboberfläche und im Titel des Browser-Tabs und hilft, mehrere Hosts auseinanderzuhalten – praktisch, wenn du VMs zwischen Rechnern umziehst.

Ohne weitere Einstellung hängen alle VMs über einen virtuellen Switch im „Hausnetz“, also am Netzwerk des Hosts, jede mit eigener MAC-Adresse.
Sie bekommen ihre Adresse vom selben Router wie deine anderen Geräte. Pakete mit gefälschter Absender-MAC verwirft der Switch.

**Fremde Absenderadressen zulassen:** Standardmäßig lässt der Switch jede VM nur unter ihrer eigenen MAC-Adresse senden; ändert ein Gastsystem seine Adresse oder sendet es unter einer fremden, wird das verworfen. Für Sonderfälle wie verschachtelte Virtualisierung (ein Hypervisor in der VM mit eigenen inneren VMs) oder Lastverteilung kannst du das je VM unter „Mehr“ mit „fremde Absenderadressen zulassen“ erlauben. Der Switch merkt sich dann die zuletzt benutzte Adresse der VM und stellt auch die Antworten darauf zu. Der Schalter wirkt sofort, auch bei laufender VM, und gilt für beide Netzwerkkarten der VM. Lass ihn aus, wo du ihn nicht brauchst; der Schutz erschwert es einer VM, sich für eine andere auszugeben.

**Lauschmodus (alle Pakete empfangen):** Normalerweise bekommt eine VM nur die Pakete, die an sie gerichtet sind, sowie Rundrufe. Für eine VM, die den Verkehr mitschneiden oder überwachen soll (etwa ein Angriffserkennungssystem), kannst du je VM unter „Mehr" den Lauschmodus einschalten („alle Pakete im Netzwerk empfangen"). Die VM sieht dann allen Verkehr ihres Netzwerks, auch den zwischen anderen VMs. Auch dieser Schalter wirkt sofort und gilt für beide Netzwerkkarten. Pakete an andere Empfänger werden weiterhin ganz normal zugestellt; die lauschende VM bekommt nur zusätzlich eine Kopie.

## VMs voneinander trennen
Im Browser legst du unter „Netzwerke“ bis zu 8 weitere Netzwerke an. Welches eine VM nutzt, wählst du beim Anlegen oder unter „Mehr“, auch bei laufender VM. Mit „Umbenennen“ gibst du einem Netzwerk später einen neuen Namen; die zugeordneten VMs bleiben daran, du musst also nichts neu einstellen.
- **Nur zwischen den VMs:** ohne Verbindung nach außen und zum Host. Adressen trägst du entweder in den VMs selbst ein, oder du lässt den Host sie vergeben: Setze bei „Netzwerke" neben dem Netzwerk den Haken „Adressen vergeben". Dann bekommt jede VM in diesem Netzwerk beim Start von selbst eine feste Adresse aus `10.<Netz>.0.0/24` (die VMs stehen ab `.20`), ganz ohne eigenen DHCP-Server. Ein Router ist dafür nicht nötig; die VMs erreichen sich darüber direkt.
- **Über das Netzwerkkabel mit VLAN:** Die Pakete tragen am Kabel die VLAN-Nummer (802.1Q). Dein Netzwerk-Switch muss dieses VLAN am Anschluss des
  Hosts mit Kennzeichnung (tagged) weitergeben. Die VMs selbst merken davon nichts.

VMs in verschiedenen Netzwerken erreichen einander nicht über den virtuellen Switch. Ein Router kann VLANs außerhalb trotzdem verbinden.
Pakete, die eine VM selbst mit einer VLAN-Nummer versieht, verwirft der Switch.
Nach einem Wechsel im laufenden Betrieb braucht die VM meist eine neue Adresse, zum Beispiel durch einen Neustart.

**Sicherheit:** Die Verbindung ist mit TLS 1.2 verschlüsselt (ECDHE, P-256, AES-GCM oder ChaCha20). Aufrufe über HTTP leitet der Host auf
HTTPS um. Jeder Host erzeugt seinen eigenen Schlüssel. Er liegt unverschlüsselt auf dem Datenträger, wie auch die VMs. Das Zertifikat gilt
800 Tage und wird bei neuer Adresse oder kurz vor Ablauf ersetzt, dann ändert sich der Fingerabdruck. Eine feste Adresse vermeidet das.
Gib die Weboberfläche trotzdem nicht ins Internet frei.

## Eigenes Betriebssystem in einer VM installieren
Am einfachsten lädst du die ISO in der Weboberfläche hoch. Ohne Netzwerk geht es so:
1. Die ISO-Datei des Betriebssystems auf einen normalen USB-Stick kopieren, der mit FAT32, exFAT oder NTFS formatiert ist. Sie darf in einem Ordner
   liegen, bis zu drei Ebenen tief. FAT32 fasst nur Dateien bis 4 GB, für größere nimm exFAT oder NTFS. Wirf den Stick in Windows aus, bevor du ihn abziehst. Ebenso geht ein als Abbild beschriebener Stick oder eine CD.
2. In KernVisor `I` drücken, die ISO wählen und mit Enter übernehmen. Danach wird der Stick nicht mehr gebraucht. Er wird nur gelesen, nie verändert.
3. Mit `N` eine VM anlegen und als Gastsystem die ISO wählen, mit `S` starten und mit `C` die Konsole öffnen.
4. Die VM startet zuerst von ihrer Festplatte. Ist diese leer, startet sie von der CD. Esc beim Start zeigt ein Bootmenü.

## Prozessorkerne
KernVisor nutzt bis zu 32 Prozessorkerne des Rechners. Kern 1 kümmert sich um Netzwerk, Weboberfläche und Bildschirm, die anderen führen die VMs
aus. Reichen sie nicht, hilft Kern 1 mit. Eine VM mit eigenem System bekommt 1 bis 8 Prozessoren, höchstens so viele, wie der Host Kerne hat.
Einstellen lässt sich das beim Anlegen und später im Browser unter „Mehr“, solange die VM ausgeschaltet ist. Das mitgelieferte Linux nutzt einen.
Mehr Prozessoren helfen nur Programmen, die sie auch nutzen. Für den Anfang genügen meist einer oder zwei.

Du kannst KernVisor auch zum Ausprobieren in einer VM starten, wenn diese VT-x oder AMD-V weitergibt. Gib ihr dann höchstens so viele Prozessoren, wie der Rechner Kerne frei hat. Bekommt ein Kern zeitweise keine Rechenzeit, arbeiten die übrigen seit Version 0.63 weiter.

Startet ein Rechner mit mehreren Kernen nicht richtig, drücke im Startmenü `e`, ergänze am Ende der Zeile mit `mode=run` das Wort `nosmp` und
starte mit Strg+X. Dann läuft alles auf einem Kern.

## Arbeitsspeicher
Eine VM bekommt 64 MB bis 60 GB. Ändern lässt sich das im Browser unter „Mehr“, solange die VM ausgeschaltet ist. Für mehr als 3 GB braucht das Gastsystem 64 Bit.

**Überbelegung (mehr zugesagter Speicher als vorhanden).** Der Host teilt einer VM ihren Speicher nicht mehr fest beim Start zu, sondern erst, sobald das Gastsystem eine Seite wirklich beschreibt. Noch unberührte Seiten teilen sich eine einzige, nur lesbare Leerseite; beim ersten Schreibzugriff bekommt die Seite eine eigene Kopie (Kopie bei Schreibzugriff). Der Host rechnet dabei in Seiten zu 4 KB. Ist ein Bereich von 2 MB etwa zur Hälfte belegt und genug Speicher frei, legt er ihn zu einem Stück zusammen, damit der Prozessor schneller darauf zugreift. So darf die Summe des zugesagten Speichers aller VMs den vorhandenen übersteigen: Du kannst zum Beispiel sechs VMs mit je 1 GB auf einem Host mit 3 GB starten. Der Host zeigt in der Übersicht, wie viel zusammen zugesagt ist, und meldet „überbelegt“, sobald das mehr ist als der ganze Host-Speicher.

Leere Seiten holt der Host auch bei laufenden VMs von selbst zurück. Er sucht dafür reihum in kleinen Schritten, je nach Größe der VMs dauert eine Runde 20 Sekunden bis wenige Minuten; wird der Speicher knapp, sucht er schneller. „Leer“ heißt: Die Seite enthält nur Nullen. Löscht ein Gastsystem Dateien oder beendet Programme, bleiben deren alte Inhalte meist im Speicher stehen. Solche Seiten sehen von außen weiterhin belegt aus. Damit sie trotzdem zurückkommen, gibt es das Ballon-Gerät, siehe unten. Während eines Umzugs im Betrieb und eines Snapshots mit Arbeitsspeicher ruht die Suche.

**Speicherrückgabe mit dem Ballon-Gerät.** VMs mit dem mitgelieferten Linux und VMs mit virtio-Geräten haben ein Ballon-Gerät (virtio-balloon). Den Treiber bringt Linux mit, er lädt von selbst. Damit geht dreierlei:

- **Freien Speicher melden.** Gibt das Gastsystem Speicher frei, meldet es das, und der Host bekommt ihn meist innerhalb von Sekunden zurück, auch wenn noch alter Inhalt darin steht. Das kann Linux ab Version 5.7, zum Beispiel Ubuntu ab 22.04. Neuere Versionen behalten bis zu einem Achtel des Speichers noch eine Weile für sich.
- **Bei Engpässen abgeben.** Sind weniger als 10 % des Host-Speichers frei, bittet der Host die laufenden VMs schrittweise um Speicher. Eine VM behält dabei immer ihre Reservierung und mindestens die Hälfte ihres Speichers. Sind wieder mehr als 20 % frei, bekommt sie alles zurück.
- **Obergrenze einhalten.** Hat eine VM eine Obergrenze, sieht das Gastsystem ab dem Laden des Treibers entsprechend weniger Speicher und teilt ihn sich ein. Setze die Obergrenze am besten bei ausgeschalteter VM.

Der Überblick zeigt je VM, ob die Speicherrückgabe aktiv ist und wie viel im Ballon steckt. Bei IDE- und AHCI-Geräten fehlt der Ballon, ebenso bei VMs, die in Version 0.58 oder früher angehalten wurden, bis zu ihrem nächsten Neustart.

Belegt eine VM mehr, als der Host noch frei hat, und lässt sich auch nichts mehr zurückgewinnen, hält der Host diese eine VM mit einer Meldung an, statt den ganzen Host zu gefährden.

**Reservierung und Obergrenze je VM.** Unter „Mehr“ lassen sich zwei Grenzen je VM einstellen, auch im laufenden Betrieb:
- **Speicher mindestens (Reservierung).** Diese Menge hält der Host für die VM frei, sobald sie läuft, egal wie viel die anderen VMs gerade brauchen. So bekommt eine wichtige VM ihren Speicher garantiert, selbst bei starker Überbelegung. Der Host lässt eine VM nur starten, wenn die Reservierungen aller laufenden VMs zusammen in den Host passen; sonst meldet er, dass die Zusagen den Speicher übersteigen.
- **Speicher höchstens (Obergrenze).** Mehr als diese Menge belegt die VM nie, auch wenn das Gastsystem danach verlangt. Das bremst eine einzelne gierige VM, damit sie den anderen nicht den Speicher wegnimmt. 0 bedeutet „unbegrenzt“. Die Obergrenze liegt stets zwischen der Reservierung und dem eingestellten Arbeitsspeicher der VM.

Reservierung und Obergrenze ergänzen die Priorität bei der Überbelegung: die Reservierung sichert einer VM ihr Minimum, die Obergrenze deckelt eine andere. Braucht ein Gast tatsächlich mehr, als seine Obergrenze erlaubt, verhält sich das mit Ballon-Treiber wie zu wenig eingebauter Speicher. Ohne Treiber hält der Host die VM an der Grenze mit einer Meldung an.

**Ressourcenpools: Speicher für eine ganze Gruppe.** Neben jeder Gruppe steht in der Weboberfläche der Knopf „Pool“. Er legt zwei Werte fest, die für alle VMs der Gruppe zusammen gelten:
- **Reservieren.** Diese Menge hält der Host für die Gruppe frei, auch solange dort keine VM läuft. Andere VMs können sie nicht belegen. Reservierungen einzelner VMs der Gruppe zählen in diese Menge hinein.
- **Höchstens vergeben.** Der eingestellte Arbeitsspeicher aller eingeschalteten VMs der Gruppe bleibt zusammen unter dieser Grenze. Eine VM, die darüber hinausginge, startet erst, wenn in der Gruppe wieder Platz ist; der Host nennt dabei die Zahlen. So gerät eine laufende VM durch den Pool nie in Speichernot.

Möglich sind bis zu 8 Pools. Mit 0 in beiden Feldern endet ein Pool, die Gruppe bleibt. Pools gelten je Host und stehen in der Sicherung der Host-Einstellungen. Ändern dürfen sie Konten mit Verwaltungsrechten. Die Rechenzeit verteilst du weiterhin je VM.

## Virtuelle Geräte
Beim Anlegen einer VM mit eigener ISO wählst du die Geräte aus. Bei ausgeschalteter VM lässt sich die Wahl im Browser unter „Mehr“ ändern.
- **virtio:** schnell, für Linux die beste Wahl.
- **IDE + Intel-Netz:** Festplatte am IDE-Kanal und Netzwerkkarte Intel PRO/1000 (82540EM) für Systeme ohne virtio-Treiber.
- **AHCI/SATA + Intel-Netz:** Festplatte an einem AHCI-Controller (wie bei heutiger Hardware) und dieselbe Intel-Netzwerkkarte. Für neuere Systeme ohne virtio-Treiber, besonders Windows, das für AHCI einen eingebauten Treiber mitbringt. Schneller und zeitgemäßer als IDE. Startet mit BIOS und, seit 0.60, auch mit UEFI.

Alle Varianten haben APIC, I/O-APIC und eine Maus. Im Browser fängt ein Klick auf den Bildschirm die Maus ein, Esc gibt sie wieder frei. Die Wahl lässt sich bei ausgeschalteter VM jederzeit umstellen; das Gastsystem findet seine Festplatte danach meist von selbst wieder, weil es sie an ihrer Kennung erkennt. Bestehende VMs behalten ihre bisherige Einstellung unverändert.

## Systemangaben für das Gastsystem (SMBIOS/DMI)
Jede VM bekommt von der Firmware vollständige SMBIOS-Tabellen (DMI), also die Angaben, die ein echter Rechner über sich selbst bereitstellt: Hersteller, Modell, BIOS mit Version und Datum, Hauptplatine, Gehäuse, Prozessor mit Kern- und Thread-Zahl sowie der Arbeitsspeicher. KernVisor trägt sich dort als Hersteller **KernVisor** mit dem Modell **KernVisor Virtual Machine** und der laufenden Version ein; Kernzahl und Speichergröße richten sich nach der jeweiligen VM.

Das Gastsystem liest diese Angaben ohne Zusatzprogramm aus – unter Linux zum Beispiel über `/sys/class/dmi/id` oder `dmidecode`, unter Windows über die Systeminformationen (msinfo32) und die übliche Inventar- und Verwaltungssoftware. Das hilft vor allem Windows-Gästen und Werkzeugen, die Geräte anhand dieser Kennung erkennen oder auflisten, und bringt die VM näher an einen echten Rechner heran. Die Tabellen stehen sowohl bei BIOS- als auch bei UEFI-Start und bei beiden Gerätevarianten zur Verfügung.

## Start mit BIOS oder UEFI
Beim Anlegen einer VM mit eigener ISO wählst du, ob sie mit BIOS oder mit UEFI startet. UEFI passt zu neueren Systemen und zu Festplatten über 2 TB.
BIOS ist voreingestellt und startet etwas schneller. Bleib nach der Installation bei der gewählten Art, denn ein installiertes System startet meist nur damit.
Zum Umstellen gibt es im Browser unter „Mehr“ das Feld „Start mit“, solange die VM ausgeschaltet ist.

Die UEFI-Einstellungen einer VM, zum Beispiel die Starteinträge der Betriebssysteme, liegen im Datenspeicher und belegen 1 MB je VM.
Ein Klon übernimmt sie. Snapshots enthalten sie nicht. Findet die VM nichts Startbares, versucht sie es über das Netzwerk (PXE).

## TPM und Secure Boot für VMs
VMs mit UEFI können ein eigenes TPM 2.0 und Secure Boot bekommen. Du wählst beides beim Anlegen im Feld „Sicherheit“ oder später unter „Mehr“, solange die VM ausgeschaltet ist.

- **TPM 2.0** ist ein Sicherheitsbaustein, der Schlüssel verwahrt und den Startvorgang misst. Betriebssysteme verschlüsseln damit zum Beispiel ihre Festplatte und öffnen sie beim Start ohne Passwort.
  Jede VM hat ihr eigenes. Sein Inhalt liegt im Datenspeicher neben den UEFI-Einstellungen, in zwei Kopien gegen Stromausfall.
- **Secure Boot** lässt nur Startdateien zu, deren Signatur zu den Schlüsseln von Microsoft passt. Das gilt für Windows und viele Linux-Systeme, zum Beispiel Ubuntu, Debian und Fedora.
  Startet eine Installations-ISO damit nicht, schalte Secure Boot für diese VM aus.

Gut zu wissen:

- Schalte Secure Boot am besten vor der Installation ein. Eine spätere Änderung verändert die Messwerte. Eine mit dem TPM verschlüsselte Festplatte fragt danach nach ihrem Wiederherstellungsschlüssel.
- Bewahre Wiederherstellungsschlüssel immer außerhalb der VM auf.
- Klone, Sicherungen und umgezogene VMs behalten den Inhalt des TPM, damit verschlüsselte Festplatten sich weiter öffnen. Ein Klon hat dann dieselbe TPM-Identität wie das Original.
  Eine neue bekommt er, wenn du das TPM einmal ausbaust und wieder einbaust. Dabei wird der alte Inhalt gelöscht.
- Snapshots der Festplatten enthalten das TPM nicht. Snapshots mit Arbeitsspeicher enthalten es und setzen es mit zurück.
- Eine angehaltene VM mit TPM lässt sich nur mit genau derselben KernVisor-Version fortsetzen. Fahre solche VMs deshalb vor einer Aktualisierung herunter. Auch der Umzug im Betrieb braucht dieselbe Version.
- Das TPM rechnet auf dem Host in einem abgeschotteten Bereich ohne Rechte am übrigen System. Ist sein Inhalt beschädigt, etwa durch eine veränderte Sicherungsdatei, meldet nur das TPM dieser VM einen Fehler. Der Host und die übrigen VMs laufen weiter.
- Der Inhalt des TPM liegt unverschlüsselt im Datenspeicher des Hosts und in den Sicherungsdateien. Er schützt vor Angriffen aus dem Netz und im Gastsystem, nicht vor Personen mit Zugriff auf den Host.
- Die Schlüssel von Secure Boot und alle Einstellungen, die nur die Firmware ändern darf, sind auch vor Angreifern mit vollen Rechten im Gastsystem geschützt. Sobald das Betriebssystem übernimmt, sperrt die Firmware sie.
  Verändert sie danach jemand an der Firmware vorbei, stellt der Host sie beim nächsten Neustart oder Ausschalten wieder her und schreibt das ins Protokoll. Starteinträge und andere erlaubte Variablen kann das Betriebssystem weiter ändern.
- Die Sperrliste von Secure Boot (dbx) darf das Betriebssystem erweitern, aber nicht kürzen. Neue Schlüssel in PK, KEK und db nimmt der Host aus einem laufenden Betriebssystem nicht an, auch nicht aus dessen Aktualisierungen.
  Die Zertifikate von Microsoft aus den Jahren 2011 und 2023 sind bereits enthalten. Eigene Schlüssel kannst du im Einrichtungsmenü der Firmware hinterlegen, oder aus dem Betriebssystem heraus, solange noch kein Hauptschlüssel (PK) da ist.

## Snapshots und Klone
Ein Snapshot hält den Stand der Festplatte fest, auch bei laufender VM. Bei einer laufenden VM nimmt er auf Wunsch den **Arbeitsspeicher** mit auf.
- **Mit Arbeitsspeicher** kehrst du genau zu diesem Augenblick zurück, mit allen offenen Programmen: ausschalten, zurücksetzen, „Fortsetzen“. Beim Anlegen läuft die VM weiter
  und steht nur zum Schluss kurz still. Der Snapshot braucht zusätzlich so viel Platz wie ihr Arbeitsspeicher und lässt sich beliebig oft verwenden.
- Dazu müssen Arbeitsspeichergröße, Prozessoren, Netzwerkkarten und Geräteart so eingestellt sein wie beim Snapshot. Er passt nur zur selben Art von Prozessor. Nach einem
  Update von KernVisor kann es sein, dass nur noch die Festplatte zurückkehrt, der Host sagt das dann. Verbindungen von damals bestehen meist nicht mehr.
- **Ohne Arbeitsspeicher** startet die VM nach dem Zurücksetzen wie nach einem Stromausfall. Am saubersten wird ein solcher Snapshot, wenn sie vorher heruntergefahren ist.
- Bis zu 8 Snapshots je VM. Jeder reserviert im Datenspeicher so viel Platz, wie die Festplatten der VM zusammen groß sind.
- Hat eine VM zwei Festplatten, hält ein Snapshot beide im selben Augenblick fest und setzt sie gemeinsam zurück.
- Zurücksetzen geht bei ausgeschalteter VM. Alles, was nach dem Snapshot gespeichert wurde, geht dabei verloren, auch neuere Snapshots.
- Ist ein Snapshot vorhanden, dauert der erste Schreibzugriff auf jeden Bereich etwas länger, weil der alte Inhalt vorher gesichert wird.
- Ein Stromausfall schadet nicht: Ein begonnenes Zurücksetzen läuft beim nächsten Start weiter.
- Löschen geht auch bei laufender VM, nur der neueste Snapshot braucht dafür eine ausgeschaltete VM. Der einzige Snapshot lässt sich immer löschen.
- Ein **Zeitplan** legt Snapshots von selbst an: im Browser unter „Snapshots“ und „Zeitplan“ mit Wochentagen, Uhrzeit und der Zahl der Snapshots, die
  erhalten bleiben (1 bis 7), am Host mit `M` und `P`. Der älteste aus dem Zeitplan geht erst, wenn der neue gespeichert ist. Reicht der Platz nicht für
  beide, geht er vorher. Selbst angelegte Snapshots bleiben unberührt. War der Host zur geplanten Zeit aus, holt er den Snapshot nach dem Start nach. Hat sich
  auf den Festplatten nichts geändert, entsteht kein neuer. Es gilt die Uhr des Hosts, siehe unten.
- Snapshots liegen auf demselben Datenträger und ersetzen keine Datensicherung. Dafür gibt es „Sichern“, siehe unten.

Ein Klon ist eine unabhängige Kopie mit eigenen Festplatten und eigenen MAC-Adressen. Die Vorlage muss dafür ausgeschaltet sein.

## Überblick über alle VMs
„Überblick“ zeigt im Browser alle VMs auf einen Blick, ohne jede einzeln zu öffnen. Oben stehen die Werte des Hosts: wie viele VMs laufen, die Rechenlast zusammen, der belegte und der zugesagte Arbeitsspeicher (mit Hinweis „überbelegt“, wenn mehr zugesagt ist als vorhanden) und der freie Datenspeicher. Darunter steht je VM eine Zeile mit Status, Prozessorlast, belegtem und eingestelltem Arbeitsspeicher samt Reservierung und Obergrenze sowie dem laufenden Durchsatz von Festplatte und Netzwerk. Die Tabelle aktualisiert sich von selbst, laufende VMs stehen oben. So erkennst du schnell, wo viel los ist und wo Luft bleibt.

Ganz unten steht die **Gesundheit der Datenträger** im Host: Zustand, Temperatur, Abnutzung und Betriebsstunden. Der Host liest sie alle 30 Sekunden aus dem Datenträger selbst (SMART bei SATA, das Gesundheitsprotokoll bei NVMe).
Bei SATA legt jeder Hersteller die Bedeutung mancher Einzelwerte selbst fest, die Abnutzung ist dort deshalb ein Richtwert. Gibt ein Datenträger keine Auskunft, steht das in der Tabelle. USB-Laufwerke fragt der Host nicht ab.
Die Anzeige warnt oft rechtzeitig, aber nicht immer: Manche Datenträger fallen ohne Vorzeichen aus. Regelmäßige Sicherungen bleiben wichtig.

Bei jeder laufenden VM zeigt der Host auch ihre **IP-Adresse** an – im „Überblick“ unter dem Namen und unter „Mehr“ bei den Netzwerkangaben. Dafür ist kein Zusatzprogramm im Gast nötig: Der virtuelle Switch liest die Adresse einfach aus dem Netzverkehr der VM mit, sobald sie eine hat und etwas sendet. Hat eine VM mehrere Adressen, steht die zuletzt gesehene. Nach dem Ausschalten verschwindet die Anzeige wieder.

Ebenso zeigt der Host unter „Mehr" den **Hostnamen** einer laufenden VM, sofern das Gastsystem ihn beim Holen seiner Adresse mitsendet (DHCP-Option 12, wie es die meisten Systeme tun). Das mitgelieferte Linux nutzt dafür den Namen der VM. Auch hierfür ist kein Zusatzprogramm im Gast nötig.

Unter „Mehr" kannst du jeder VM außerdem eine kurze **Notiz** geben – zum Beispiel, wofür sie da ist oder wer sie betreut. Sie steht im „Überblick" unter dem Namen und bleibt über Neustarts hinweg erhalten. Ein Umzug auf einen anderen Host nimmt sie mit.

Ebenfalls unter „Mehr" gibst du einer VM eine frei wählbare **Gruppe** (einen Ordner), etwa „Server", „Test" oder „Kundennetz". Im „Überblick" stehen die VMs dann unter Überschriften nach Gruppen gebündelt – VMs ohne Gruppe zuerst, danach die Gruppen in alphabetischer Reihenfolge. Das hilft, bei vielen VMs den Überblick zu behalten. Eine Gruppe ordnet zunächst nur die Ansicht. Auf Wunsch wird sie zum Ressourcenpool, siehe „Arbeitsspeicher“. Beim Klonen und beim Umzug auf einen anderen Host geht die Gruppe nicht mit.

## Auslastung
„Auslastung“ zeigt im Browser den Verlauf: wie viel Rechenzeit, Festplatten- und Netzwerkverkehr eine VM oder der ganze Host über die Zeit braucht. Zur Wahl stehen die letzten
10 Minuten, die letzte Stunde und der letzte Tag. Fährst du mit der Maus oder den Pfeiltasten durch das Diagramm, erscheinen die genauen Werte.
- 100 % Prozessor heißt bei einer VM, dass alle ihre Prozessoren voll rechnen, und beim Host, dass alle Kerne für VMs rechnen.
- Der Verlauf liegt im Arbeitsspeicher und beginnt nach einem Neustart des Hosts von vorn. Der Tag besteht aus Mittelwerten über je 5 Minuten.

## Rechenzeit verteilen
Unter „Mehr“ stellst du ein, wie viel Rechenzeit eine VM bekommt. Beides wirkt sofort, auch bei laufender VM.
- **Priorität:** Sie zählt nur, wenn mehr VMs rechnen wollen, als der Host schafft. „Hoch“ bekommt dann doppelt so viel wie „normal“ und „normal“
  doppelt so viel wie „niedrig“, gerechnet je Prozessor der VM. Solange Kerne frei sind, bremst eine niedrige Priorität nicht.
- **Rechenzeit höchstens in %:** Mehr nutzt die VM nie, auch wenn der Host sonst nichts zu tun hat. 100 % heißt alle ihre Prozessoren ohne Grenze.
  Mit einer kleinen Zahl startet das System in der VM entsprechend langsamer.

**Uhr der VM unter Last:** Muss eine VM warten, holt KernVisor die verpassten Takte ihres Zeitgebers (PIT) danach der Reihe nach nach, bis zu zwei Sekunden Rückstand. So geht die Uhr auch in Systemen richtig,
die ihre Zeit aus Takten zählen, zum Beispiel DOS oder ältere Linux-Versionen. Braucht ein System für einen Takt länger als bis zum nächsten, bleibt daneben immer Zeit für die Programme.

Ein Klon übernimmt die Einstellungen, eine Sicherungsdatei enthält sie nicht.

## Netzwerk-Tempo begrenzen
Unter „Mehr“ lässt sich je VM einstellen, wie schnell ihr Netzwerk höchstens laufen darf („Netzwerk höchstens in MBit/s“, 0 = unbegrenzt). Das wirkt sofort, auch bei laufender VM. So nimmt eine VM mit viel Verkehr den anderen nicht die ganze Leitung weg. Der Host zählt dafür laufend mit und verwirft die Pakete, die über der Grenze liegen; das Gastsystem drosselt daraufhin von selbst, wie bei einer langsameren Leitung. Die Grenze gilt **je Richtung**: der ausgehende und der ankommende Verkehr dürfen jeweils bis zu diesem Tempo laufen, wie bei einer Netzwerkkarte mit dieser Geschwindigkeit. Sie umfasst beide Netzwerkkarten einer VM zusammen. Im „Überblick“ steht die Grenze bei der betroffenen VM. Ein Klon übernimmt sie, eine Sicherungsdatei enthält sie nicht.

## Benutzerkonten
Neben `admin` kannst du im Browser unter „Benutzer“ bis zu 8 Konten mit eigenem Passwort anlegen.
| Rolle | Rechte |
|---|---|
| nur ansehen | Zustand und Auslastung sehen |
| VMs bedienen | zusätzlich VMs starten, herunterfahren und ausschalten, CD wechseln, Bildschirm und Tastatur nutzen, Protokoll lesen |
| alles verwalten | wie `admin` |

Ein Konto sieht zuerst alle VMs. Über „VMs“ neben dem Konto oder beim Anlegen beschränkst du es auf ausgewählte VMs:

- Alle anderen VMs sind für das Konto unsichtbar und lassen sich auch nicht über direkte Anfragen erreichen.
- Neue, geklonte, wiederhergestellte und von einem anderen Host übernommene VMs gibst du bei Bedarf einzeln frei.
- Das Protokoll des Hosts entfällt, weil es alle VMs nennt. ISO-Abbilder, Netzwerke und die Auslastung des ganzen Hosts bleiben sichtbar.
- Konten mit der Rolle „alles verwalten“ sehen immer alle VMs.

Der Host prüft Rolle und Freigaben bei jeder Anfrage, Änderungen wirken sofort. Jedes Konto kann sein eigenes Passwort ändern.
Das Passwort von `admin` lässt sich am Bildschirm des Hosts mit `W` und `P` neu festlegen, dabei werden alle Konten abgemeldet.

Im Browser zeigt der „Benutzer“-Dialog unter **„Angemeldete Sitzungen“** alle gerade angemeldeten Zugänge – mit Konto, Rolle, Adresse und seit wann. Mit **„Abmelden“** beendest du eine fremde Sitzung sofort; der betroffene Zugang muss sich danach neu anmelden. Die eigene Sitzung beendest du wie gewohnt über „Abmelden“ oben rechts. Diese Übersicht sehen und bedienen nur Konten mit Verwaltungsrechten. So erkennst du, wer gerade Zugriff hat, und sperrst im Zweifel eine Sitzung aus. (Sitzungen laufen ohnehin nach 12 Stunden ab und enden mit einem Neustart des Hosts.)

## Zweite Festplatte und zweite Netzwerkkarte
Beides fügst du im Browser unter „Mehr“ hinzu („Festplatten“ und „Zweite Netzwerkkarte“), am Host mit `Z`. Die VM ist dabei ausgeschaltet.
- **Zweite Festplatte:** Sie trennt zum Beispiel Daten vom Betriebssystem. In der VM richtest du sie ein wie eine frisch eingebaute, unter Linux heißt sie
  `/dev/vdb` (virtio) oder `/dev/sdb` (IDE). Das mitgelieferte Linux macht das selbst und zeigt sie unter `/daten`. Hinzufügen und Löschen geht, solange
  die VM keine Snapshots hat. Beim Löschen geht ihr Inhalt verloren, die erste Festplatte bleibt unverändert.
- **Zweite Netzwerkkarte:** Sie hat eine eigene MAC-Adresse und ein eigenes Netzwerk. So wird eine VM zum Beispiel zum Router zwischen dem Hausnetz und
  einem Netzwerk nur für VMs. Das Netzwerk wechselst du auch bei laufender VM.

Klone und Sicherungen enthalten beide Festplatten und beide Karten. Sicherungen von VMs mit Zweitgeräten brauchen zum Wiederherstellen mindestens KernVisor 0.15.

## Festplatte vergrößern und VMs umbenennen
Beides findest du im Browser unter „Mehr“ („Festplatten“ und „Umbenennen“) und am Host mit `G` und `U`. Zum Vergrößern ist die VM ausgeschaltet und hat keine Snapshots.
Liegt hinter der Festplatte schon etwas anderes, zieht sie im Datenspeicher um. Dafür ist kurz Platz für die alte und die neue Festplatte nötig.
Die alte Festplatte gilt, bis die neue vollständig bereit ist. Fällt vorher der Strom aus, bleibt alles beim Alten und du startest den Vorgang noch einmal.

Im Betriebssystem der VM vergrößerst du danach noch die Partition und das Dateisystem, unter Linux zum Beispiel mit `growpart` und
`resize2fs` oder mit GParted.
Das mitgelieferte Linux macht das beim nächsten Start selbst. Eine VM ohne Festplatte bekommt auf diesem Weg eine. Kleiner machen geht nicht.

## Weboberfläche in einem eigenen VLAN
Der Host und seine Weboberfläche liegen zuerst im Hausnetz. Unter „Netzwerke“ kannst du sie im Browser mit „Ändern“ in ein eigenes VLAN legen und
eine feste Adresse vergeben. VMs im Hausnetz erreichen den Host dann nicht mehr direkt, und deine VMs laufen beim Umzug weiter.
Dein Netzwerk-Switch muss das VLAN am Anschluss des Hosts mit Kennzeichnung (tagged) weitergeben.

Damit du dich nicht aussperrst, gelten neue Einstellungen aus dem Browser zuerst nur zur Probe. Melde dich innerhalb von drei Minuten unter der neuen
Adresse an, dann bleiben sie. Sonst und nach einem Neustart in dieser Zeit gelten wieder die bisherigen. Änderungen direkt am Host mit `W` gelten sofort.
VMs in einem Netzwerk mit derselben VLAN-Nummer erreichen den Host weiterhin.

## IPv6 für den Host
IPv6 ist zuerst ausgeschaltet. Du stellst es im selben Dialog wie das VLAN ein oder am Host mit `W` und `I`. Eine lokale Adresse (fe80) bildet der Host
immer selbst. Für alle weiteren Adressen hast du die Wahl:

- **Automatisch vom Router**: eine Adresse für jeden Bereich, den dein Router ankündigt, höchstens drei. Weist der Router auf DHCPv6 hin, fragt der Host dort zusätzlich nach einer Adresse.
- **Feste Adresse**: Du trägst sie selbst ein, zum Beispiel `fd00::50/64`. Der Host prüft zuerst, ob ein anderes Gerät sie schon benutzt, und zeigt dann einen Hinweis.
- **Immer über DHCPv6**: Der Host fragt den DHCPv6-Server auch dann, wenn kein Router darauf hinweist, und übernimmt nur dessen Adresse.

Im Browser gehört die Adresse in eckige Klammern, zum Beispiel `https://[fd00::50]`. Das Zertifikat nennt nur die IPv4-Adresse, der Fingerabdruck am
Bildschirm des Hosts gilt für beide Wege.

Auch Verbindungen, die der Host selbst beginnt, nutzen IPv6: der Umzug von VMs, die Namensauflösung und der Zeitabgleich. Router und DNS-Server erfährt er
aus der Ankündigung des Routers, DNS-Server auch über DHCPv6. Kündigt sich in deinem Netz kein Router an, trägst du ihn bei der festen Adresse ein. Dieser
Router beantwortet dann auch Fragen nach Namen. Fällt einer von mehreren angekündigten Routern aus, nimmt der Host einen anderen.
Änderungen aus dem Browser gelten auch hier zuerst nur zur Probe.

Öffentliche IPv6-Adressen sind grundsätzlich aus dem Internet erreichbar. Lass Zugriffe von außen im Router gesperrt. Bei Heimroutern ist das üblich.
Deine VMs nutzen IPv6 unabhängig von dieser Einstellung.

## Datenspeicher auf zwei Datenträgern (Spiegel)
Mit einem zweiten Datenträger im Host hält KernVisor auf Wunsch eine vollständige, laufend aktuelle Kopie: von allen VMs, Snapshots und ISOs, von den Einstellungen und vom System selbst. **Fällt einer der beiden Datenträger aus, laufen deine VMs weiter.** Auch starten kann der Host dann allein vom übrigen.

**Einrichten:** Öffne den „Überblick“. Unter „Datenträger des Hosts“ steht bei jedem freien Datenträger „Als Spiegel nutzen“. **Alle Daten auf diesem Datenträger werden dabei gelöscht.** Das Füllen läuft im Hintergrund, die VMs arbeiten weiter, der Fortschritt steht in derselben Zeile. Erst wenn dort „auf demselben Stand“ steht, schützt der Spiegel.

**Passende Datenträger:** Der zweite muss mindestens so groß sein wie der erste und dieselbe Blockgröße haben (512 oder 4096 Byte). SATA und NVMe lassen sich mischen, das Tempo beim Schreiben bestimmt dann der langsamere.

**Wenn ein Datenträger ausfällt:** Ein Alarm nennt ihn. Schalte den Host bei Gelegenheit aus, tausche den Datenträger und wähle beim neuen wieder „Als Spiegel nutzen“. Findet der Rechner danach kein System, startet er noch vom neuen, leeren Datenträger. Wähle dann im BIOS oder UEFI den anderen als Startmedium.
Kommt ein ausgefallener Datenträger später wieder zum Vorschein, benutzt der Host seinen veralteten Inhalt nicht. Du kannst ihn neu als Spiegel einrichten oder ohne Spiegel weiterarbeiten.

Gut zu wissen:
- Kann ein Datenträger einzelne Stellen nicht mehr lesen, holt der Host sie vom anderen und schreibt sie neu.
- Nach einem Stromausfall vergleicht der Host beide Datenträger im Hintergrund und gleicht Unterschiede aus. War der Host vorher etwa 20 Sekunden in Ruhe, entfällt das.
- Eine Aktualisierung vom Installationsmedium versorgt beide Datenträger. Lass dafür beide angeschlossen.
- „Spiegel entfernen“ löscht die Kopie auf dem zweiten Datenträger, der Datenspeicher selbst bleibt.
- **Ein Spiegel ersetzt keine Sicherung.** Was in einer VM gelöscht oder beschädigt wird, ist sofort auf beiden Datenträgern weg. Sichere wichtige VMs zusätzlich auf ein anderes Gerät.

## Uhr des Hosts
Im Browser stellst du bei „Netzwerke“ unter „Uhr des Hosts“ die Zeitzone ein. Sommer- und Winterzeit wechseln danach von selbst, mit den Regeln der EU oder
der USA. Auf Wunsch gleicht der Host seine Uhr über das Netzwerk ab (NTP), vorgeschlagen ist ein öffentlicher Zeitserver der Physikalisch-Technischen
Bundesanstalt. Ein Gerät in deinem Netzwerk geht auch, viele Router bieten das an. Der Abgleich ist ausgeschaltet, bis du ihn einschaltest.

Der Host stellt dabei auch die Uhr des Rechners, und zwar auf Weltzeit (UTC). Deine VMs lesen dieselbe Uhr: Linux rechnet richtig damit, bei anderen
Systemen stellst du in der VM ein, dass die Uhr des Rechners auf Weltzeit läuft. Wird der Name des Zeitservers verwendet, fragt der Host den DNS-Server aus
DHCP oder bei fester Adresse den Router. Bekommt er so keine Antwort, versucht er es über IPv6. Der Abgleich ist wie bei NTP üblich nicht verschlüsselt.

Nach dieser Uhr richtet sich auch das Systemprotokoll: Jede Zeile beginnt mit Datum und Uhrzeit in deiner eingestellten Zeitzone, zum Beispiel `[28.12.2026 14:05:31]`. So siehst du im Browser unter „Protokoll" und am Host unter `L` sofort, wann eine VM gestartet ist, wer sich angemeldet hat oder wann ein Hinweis aufkam. Bevor die Uhr steht, zählt die Zeit des Rechners ab Werk.

Im Browser unter „Protokoll" lädst du das ganze Protokoll mit „Herunterladen" als Textdatei herunter, etwa um es aufzubewahren oder weiterzugeben. Mit „Leeren" setzt du es zurück; dieser Knopf steht nur Konten mit Verwaltungsrechten offen, und das Leeren selbst wird als nächster Eintrag wieder festgehalten.

**Protokoll an einen Server senden:** Unter „Netzwerke" stellst du bei „Protokoll an Server senden" eine Server-Adresse ein. Der Host schickt dann jede neue Protokollzeile sofort als Syslog-Nachricht (nach RFC 3164) über UDP an diesen Server, üblicherweise an Port 514. So sammelst du die Protokolle mehrerer Hosts an einer Stelle, zum Beispiel auf einem rsyslog- oder syslog-ng-Server, und behältst sie auch dann, wenn ein Host neu startet. Gib die IP-Adresse des Servers an (IPv4 oder IPv6); die Einstellung steht nur Konten mit Verwaltungsrechten offen. Syslog über UDP ist wie üblich nicht verschlüsselt, nutze es daher im eigenen Netzwerk.

## Alarme
Der Host beobachtet sich laufend selbst und zeigt in der Weboberfläche oben über den VMs ein Band mit **Alarmen**, sobald etwas Aufmerksamkeit braucht. Zurzeit meldet er:
- **Datenspeicher wird knapp** – unter 15 % frei als Warnung, unter 5 % als kritischer Hinweis, jeweils mit der noch freien Größe.
- **Wartungsmodus ist eingeschaltet** – ein ruhiger Hinweis, damit nicht übersehen wird, dass der Host gerade keine VMs startet.
- **Eine VM meldet einen Fehler** – mit Name und Grund der betroffenen VM.
- **Ein Snapshot ist nicht entstanden** – wenn der letzte Snapshot einer VM fehlgeschlagen ist.
- **Eine Sicherung auf das Netzlaufwerk ist nicht gelungen** – mit dem Grund, bis die nächste gelingt.
- **Eine Netzwerkkarte hat ihre Verbindung verloren** – mit dem Hinweis, über welche Karte das Netzwerk weiterläuft. Hast du das Kabel absichtlich gezogen, verschwindet der Alarm mit dem nächsten Neustart des Hosts.
- **Der Datenspeicher ist nicht mehr gespiegelt** – mit dem Namen des Datenträgers, der ausgefallen ist oder fehlt.
- **Ein Datenträger des Hosts braucht Aufmerksamkeit** – wenn er selbst einen Ausfall erwartet, Stellen nicht mehr lesen kann, fast abgenutzt oder sehr warm ist.

Jeder Alarm nimmt sich von selbst wieder zurück, sobald sein Grund wegfällt – etwa wenn wieder Platz frei ist oder der Wartungsmodus endet. Auslösen und Entwarnung schreibt der Host zusätzlich ins Protokoll, sodass sie auch bei einem an einen Server gesendeten Protokoll ankommen. Jedes Konto sieht die Alarme der VMs, die ihm freigegeben sind; Alarme zum ganzen Host sieht jeder.

## Host-Einstellungen sichern
Unter „Netzwerke" sicherst du mit „Sichern" die Einstellungen des Hosts als Datei. Dein Browser lädt eine übersichtliche Textdatei im JSON-Format herunter (`kernvisor-einstellungen-JJJJ-MM-TT.json`). Darin stehen die Bezeichnung des Hosts, die Netzwerk- und IPv6-Einstellungen, die Zeiteinstellungen samt Zeitserver, die angelegten virtuellen Netzwerke und die Benutzerkonten mit ihren Rollen. So hast du deine Einrichtung schwarz auf weiß und kannst sie nach einer Neuinstallation bequem wieder eintragen oder bei Bedarf nachschlagen.

Die Datei enthält bewusst keine Passwörter und keine Schlüssel, damit du sie gefahrlos aufbewahren kannst. Die Sicherung steht nur Konten mit Verwaltungsrechten offen.

**Wiederherstellen:** Mit „Wiederherstellen" wählst du eine solche Datei wieder aus und übernimmst sie – praktisch nach einer Neuinstallation. Der Host liest daraus die **Bezeichnung**, die **Zeit-Einstellungen** samt Zeitserver und die **virtuellen Netzwerke** (jeweils mit VLAN und Adressvergabe) ein; ein Netzwerk, das es unter demselben Namen schon gibt, wird dabei übersprungen. Bewusst nicht übernommen werden die **Netzwerk-Adresse des Hosts** und die **Konten**: Die Host-Adresse stellst du im Anschluss gezielt selbst ein, damit du dich nicht versehentlich aussperrst, und die Konten brauchen ohnehin neue Passwörter, die nicht in der Sicherung stehen. So trägst du das Meiste nach einer Neuinstallation mit einem Klick wieder ein, statt alles von Hand einzugeben. Auch das Wiederherstellen steht nur Konten mit Verwaltungsrechten offen.

## Wartungsmodus
Unter „Netzwerke" schaltest du den **Wartungsmodus** ein, bevor du den Host wartest oder herunterfährst. Solange er an ist, startet der Host keine VMs mehr: weder über die Weboberfläche oder den Host-Bildschirm noch beim Hochfahren (der Autostart ist dann pausiert). Bereits laufende VMs laufen ungestört weiter – du kannst sie in Ruhe herunterfahren oder anhalten. In der Weboberfläche steht oben neben dem Namen deutlich „⚙ Wartungsmodus", damit der Zustand nicht übersehen wird.

Ist der Wartungsmodus an und laufen noch VMs, erscheint die Schaltfläche **„Laufende VMs anhalten"**. Sie hält alle laufenden VMs auf einmal an und sichert dabei ihren Zustand – praktisch, bevor du den Host herunterfährst oder wartest. Mit „Fortsetzen" laufen die VMs später an genau derselben Stelle weiter; das machst du bewusst von Hand, damit beim Eingriff nichts von selbst wieder anläuft.

Sobald du den Wartungsmodus wieder beendest, holt der Autostart die VMs nach, die mit dem Host hochfahren sollen. So bereitest du einen Host gefahrlos auf einen Neustart oder einen Eingriff vor, ohne dass VMs im falschen Moment anlaufen. Die Einstellung steht nur Konten mit Verwaltungsrechten offen.

## Mit dem Host starten – Reihenfolge und Wartezeit
Unter „Mehr" (am Host mit `A`) stellst du ein, dass eine VM beim Start des Hosts von selbst mit hochfährt. Dazu kannst du je VM festlegen:

- **Start-Reihenfolge:** eine Zahl von 1 aufwärts. VMs mit kleinerer Zahl starten zuerst. VMs ohne Zahl (0) starten zuletzt, in der Reihenfolge, in der sie angelegt wurden. So kommt zum Beispiel ein Datenbank-Server vor den Anwendungen hoch, die ihn brauchen.
- **Wartezeit danach:** wie viele Sekunden der Host nach dieser VM wartet, bevor er die nächste startet (bis 600). So bekommt eine VM Zeit, ihre Dienste bereitzustellen, ehe die nächste anläuft. Während der Wartezeit läuft die bereits gestartete VM ganz normal weiter.

Angehaltene VMs, die mit dem Host weiterlaufen sollen, reihen sich mit ein. Ohne Wartezeit und ohne Reihenfolge starten alle zügig nacheinander wie bisher.

## VMs anhalten und fortsetzen
„Anhalten“ schreibt Arbeitsspeicher, Prozessoren und Geräte einer laufenden VM in den Datenspeicher und beendet sie. „Fortsetzen“ lädt alles zurück, und
die VM arbeitet an genau derselben Stelle weiter. Im Browser stehen beide Knöpfe bei der VM, am Bildschirm des Hosts sind es `X` und `F` sowie `S`.
Eine angehaltene VM belegt keinen Arbeitsspeicher und übersteht das Ausschalten des Hosts, auch einen Stromausfall.

- Beim Herunterfahren oder Neustarten des Hosts kannst du wählen, ob laufende VMs heruntergefahren oder angehalten werden. Angehaltene VMs laufen
  nach dem nächsten Start des Hosts von selbst weiter.
- Der Zustand braucht im Datenspeicher zeitweise so viel freien Platz wie die VM Arbeitsspeicher hat.
- Solange eine VM angehalten ist, bleiben Festplatten, Snapshots, Prozessoren und Arbeitsspeicher unverändert. „Zustand verwerfen“ gibt sie wieder frei.
  Das wirkt für die VM wie ein Stromausfall: Nicht gespeicherte Daten in ihrem Arbeitsspeicher gehen verloren.
- Fortsetzen gelingt nur mit demselben Prozessor und derselben KernVisor-Version. Fahre VMs deshalb vor einer Aktualisierung herunter.
- Bestehende Netzwerkverbindungen können nach längerer Pause abbrechen. Das mitgelieferte Linux stellt seine Uhr selbst nach, bei anderen Systemen geht
  sie nach, bis der Zeitabgleich über das Netzwerk greift.

## VMs sichern und wiederherstellen
Im Browser speichert „Mehr“ und dann „Sichern“ eine VM als Datei mit der Endung `.kvsicherung`, auf Wunsch gleich auf ein Netzlaufwerk (siehe unten). Leere Bereiche der Festplatte werden
ausgelassen. Enthalten sind die Festplatten, Arbeitsspeichergröße, Prozessoren, Geräteart, UEFI-Einstellungen und der Inhalt des TPM, nicht aber Snapshots und eingelegte ISOs.
Bewahre die Datei auf einem anderen Gerät auf.

**Die VM darf dabei weiterlaufen.** Die Sicherung zeigt ihre Festplatten genau in dem Augenblick, in dem sie begonnen hat. Ändert die VM währenddessen etwas, legt der Host den alten
Inhalt so lange im freien Teil des Datenspeichers ab (bis zu 16 GB). Reicht der Platz dafür nicht, endet die Sicherung mit einer Meldung, und die VM läuft ungestört weiter.
Eine so entstandene Kopie startet wie nach einem Stromausfall: Heutige Dateisysteme und Datenbanken sind darauf vorbereitet. Am saubersten ist die Sicherung einer heruntergefahrenen VM.
Ein- und Ausschalten sowie Anhalten gehen während der Sicherung, Löschen, Vergrößern und Zurücksetzen warten bis zu ihrem Ende.

„Aus Datei“ legt daraus eine neue VM an, auch auf einem anderen Host mit KernVisor. Sie bekommt eigene MAC-Adressen und hängt zuerst mit
allen Karten im Hausnetz. Vorhandene VMs bleiben unverändert. Prüfsummen erkennen beschädigte und unvollständige Dateien, dann entsteht keine VM.
**Die Datei ist nicht verschlüsselt** und enthält alles, was auf den Festplatten der VM steht. VMs mit mehr als 2 TB Festplatte lassen sich noch nicht sichern.

## Automatisch auf ein Netzlaufwerk (NAS) sichern
Der Host sichert VMs selbstständig auf ein Netzlaufwerk, von Hand oder nach Zeitplan. Ein offener Browser ist dafür nicht nötig.
1. Schalte auf dem Netzlaufwerk den **NFS-Dienst** ein (Version 3, über TCP) und gib einen Ordner für die Adresse des Hosts zum Lesen und Schreiben frei. Geräte von Synology, QNAP
   oder TrueNAS bieten das ebenso an wie jeder Linux-Rechner.
2. Unter „Netzwerke“ bei „Sicherungen auf ein Netzlaufwerk“ trägst du die IPv4-Adresse und den vollständigen Pfad der Freigabe ein, zum Beispiel `/volume1/sicherungen`. „Speichern und prüfen“ legt dort
   kurz eine Datei an und nennt den freien Platz. Die Nummern für Benutzer und Gruppe brauchst du nur, wenn auf dem Netzlaufwerk ein bestimmter Benutzer schreiben soll.
3. „Mehr“, „Sichern“ schreibt die VM jetzt auf das Netzlaufwerk. Dort steht auch der **Zeitplan**: Wochentage, Uhrzeit und wie viele Sicherungen erhalten bleiben (1 bis 30).

- Eine Datei bekommt ihren endgültigen Namen erst, wenn das Netzlaufwerk bestätigt hat, dass alles gespeichert ist. Erst danach verschwindet die älteste. Dateien mit der Endung `.teil` sind unfertig.
- Reißt die Verbindung ab, wartet der Host bis zu drei Minuten und macht an derselben Stelle weiter. Startet das Netzlaufwerk mittendrin neu, beginnt die Sicherung lieber von vorn.
  Nach einem Fehlschlag versucht der Host es noch zweimal im Abstand von zehn Minuten. Ein Alarm nennt den Grund, bis wieder eine Sicherung gelingt.
- Mehrere VMs kommen nacheinander an die Reihe. War der Host zur geplanten Zeit aus, holt er die Sicherungen nach.
- Der Zeitplan löscht nur Dateien, die er selbst für diese VM auf diesem Host angelegt hat. Was du von Hand sicherst, bleibt. Der Dateiname enthält VM, Host und Zeitpunkt. Nach dem Umbenennen
  der VM oder des Hosts zählt die Aufbewahrung von vorn, ältere Dateien löschst du dann selbst.
- **Zurückholen:** „Sicherungen“ zeigt alles, was im Ordner liegt (bis zu 512 Dateien), auch von anderen KernVisor-Hosts. „Wiederherstellen“ legt daraus eine neue VM an. So kommen deine VMs auch auf
  einen frisch installierten Host zurück, sobald das Netzlaufwerk dort eingetragen ist.
- NFS überträgt **unverschlüsselt**, und auch die Dateien sind es. Nutze ein Netz, dem du vertraust, und beschränke die Freigabe auf die Adresse des Hosts.
- Jede Sicherung ist vollständig. Sie braucht so viel Platz, wie auf den Festplatten der VM belegt ist. Klone und umgezogene VMs beginnen ohne Zeitplan.

## VMs mit VMware und VirtualBox austauschen
**Ausgeben:** „Mehr“, „Sichern“ und dann das Format „OVA für VMware und VirtualBox“. Der Host liest die Festplatten zuerst einmal durch, den Fortschritt zeigt die
Liste der VMs. Danach beginnt der Download von selbst, lass die Seite so lange offen. Wird die Datei nicht innerhalb von zwei Minuten abgeholt, endet der Export und
die VM ist wieder frei. „Export beenden“ geht jederzeit. Die Datei enthält die Beschreibung (OVF 1.x, virtuelle Hardware Version 13), SHA-256-Prüfsummen und die
gepackten Festplatten (VMDK, streamOptimized).

**Einlesen:** „Aus Datei“ nimmt neben eigenen Sicherungen auch diese Dateien an:
- eine `.ova`-Datei,
- eine `.ovf`-Datei zusammen mit allen zugehörigen `.vmdk`-Dateien, so wie ESXi eine VM exportiert. Wähle dazu alle Dateien auf einmal aus.
- eine einzelne `.vmdk`-Datei im Format streamOptimized. Arbeitsspeicher, Prozessoren und Startart gibst du dann selbst an.

Name, Arbeitsspeicher, Prozessoren, Startart (BIOS oder UEFI) und bis zu zwei Festplatten und Netzwerkkarten kommen aus der Beschreibung. Stehen Prüfsummen in der
Datei, vergleicht der Host sie. Passt etwas nicht, entsteht keine VM.

Gut zu wissen:
- **Geräte ändern sich.** VMware kennt kein virtio, darum hängen die Festplatten dort an einem SATA- oder IDE-Anschluss. Umgekehrt bekommen VMs mit SCSI oder NVMe in KernVisor SATA,
  auf Wunsch auch virtio. Aktuelle Linux-Systeme kommen damit zurecht. Die Netzwerkkarte heißt im Gastsystem danach oft anders, dann passt du dort die Netzwerkeinstellungen an.
- **Nicht enthalten** sind Snapshots, eingelegte ISOs, UEFI-Einstellungen, Secure Boot und der Inhalt des TPM. Schalte Verschlüsselungen, die am TPM hängen (zum Beispiel BitLocker), vorher aus.
- Das mitgelieferte Linux läuft nur in KernVisor und lässt sich nicht als OVA ausgeben.
- Die VMware Tools haben in KernVisor keine Aufgabe und können entfernt werden.
- Geprüft ist der Austausch mit `qemu-img`, mit nachgebildeten Dateien von ESXi und VirtualBox und mit einem Ubuntu, das in QEMU mit SATA und Intel-Netzwerkkarte startet. Mit einem echten
  ESXi ist er noch nicht getestet.

## VMs von einem anderen Host übernehmen
Hast du zwei Rechner mit KernVisor im Netzwerk, holt sich der eine eine VM direkt vom anderen. Im Browser des neuen Hosts klickst du auf „Von anderem Host“:
1. Die IPv4- oder IPv6-Adresse des anderen Hosts eingeben und den angezeigten Fingerabdruck mit dessen Bildschirm (Taste `W`) vergleichen.
2. Mit einem Konto des anderen Hosts anmelden, das alles verwalten darf. Das Passwort wird nicht gespeichert.
3. Bei einer VM „Umziehen“ oder „Kopieren“ wählen.

- **Umziehen im laufenden Betrieb:** Haben beide Rechner den gleichen Prozessor und dieselbe KernVisor-Version, läuft die VM weiter, während Festplatte und
  Arbeitsspeicher übertragen werden. Was sich dabei ändert, folgt in immer kürzeren Runden. Für die letzte macht die VM eine kurze Pause und rechnet dann auf dem neuen
  Host an derselben Stelle weiter, mit allen offenen Programmen. Schreibt sie ständig sehr viel, dauert die Pause länger. Bricht der Umzug ab, läuft sie auf dem
  alten Host weiter, spätestens nach einer Minute. Der neue Host braucht genug freien Arbeitsspeicher. Auch eine angehaltene VM kann umziehen.
  Nutze das nur zwischen eigenen Hosts, denn der neue Host verlässt sich auf den Zustand, den der alte ihm schickt.
- Sind die Prozessoren verschieden, fährt die VM zuerst herunter und startet nach dem Umziehen auf dem neuen Host. Beim Kopieren startet danach das Original wieder.
- Beim **Umziehen** behält die VM MAC-Adressen, Priorität, Rechenzeitgrenze und Autostart. Das Original wird erst gelöscht, wenn auf dem neuen Host alles sicher
  gespeichert ist und niemand das Original inzwischen gestartet hat. Bei einem Stromausfall oder Abbruch bleibt es erhalten.
- Beim **Kopieren** bekommt die Kopie eigene MAC-Adressen.
- Snapshots, eingelegte ISOs und Zeitpläne ziehen nicht mit um. Die VM hängt zuerst im Hausnetz. Eine eingelegte CD ist danach ausgeworfen.
- Die Übertragung ist verschlüsselt, auch die Festplatteninhalte. Es läuft immer eine Übernahme zur Zeit, das Fenster im Browser darfst du schließen.

## Bedienung
| Taste | Wirkung |
|---|---|
| N | neue VM anlegen, mit eigener ISO oder dem mitgelieferten Linux |
| I | ISO-Abbilder verwalten: von USB-Stick oder CD übernehmen, löschen |
| E | CD im Laufwerk der VM wechseln oder auswerfen |
| S / X | VM starten oder fortsetzen / herunterfahren, anhalten oder sofort ausschalten |
| C oder Enter | Konsole der VM öffnen, zurück mit F12 oder Strg+] |
| M | Snapshots der VM: anlegen (N), zurücksetzen (Z), löschen (D), Zeitplan (P) |
| K | VM klonen |
| U | VM umbenennen |
| G | Festplatte vergrößern oder hinzufügen |
| Z | zweite Festplatte und zweite Netzwerkkarte hinzufügen oder entfernen |
| A | Autostart umschalten |
| D | VM samt Festplatten löschen |
| W | Netzwerk und Weboberfläche: Adresse, Passwort |
| L | Systemprotokoll |
| P / R | Host ausschalten / neu starten, laufende VMs werden vorher heruntergefahren oder angehalten |

## VMs herunterfahren
Fährst du ein Betriebssystem in der VM herunter, schaltet sich die VM danach selbst aus (ACPI). Vom Host aus geht es mit `X` und `H` oder
im Browser mit „Herunterfahren“. Das wirkt wie ein kurzer Druck auf den Einschalter: Das Gastsystem beendet seine Programme und schaltet sich aus.
Die Installation und der Startvorgang eines Systems reagieren meist noch nicht darauf. Dafür gibt es „Sofort ausschalten“ (`X` und `A`).

Beim Ausschalten oder Neustarten des Hosts werden zuerst alle VMs heruntergefahren. Der Host wartet bis zu 90 Sekunden, mit Enter geht es am Host
sofort weiter. VMs, die dann noch laufen oder kein ACPI kennen, werden hart ausgeschaltet.

## Voraussetzungen
- 64-Bit-CPU mit Intel VT-x, EPT und Unrestricted Guest (ab etwa 2010) oder AMD-V mit Nested Paging
- mindestens 1 GB RAM, Datenträger ab 256 MB an SATA (AHCI) oder NVMe, mit 512- oder 4096-Byte-Sektoren (4Kn). Von Datenträgern mit 4096-Byte-Sektoren startet KernVisor nur mit UEFI, das liegt am BIOS der Rechner
- Für das Netzwerk eine Karte von Intel (PRO/1000 bis I226, 1 und 2,5 Gbit/s) oder Realtek (8168, 8111, 8169). WLAN, 10-Gbit-Karten und
  Realtek 8125 werden noch nicht unterstützt.
- Tastaturen über PS/2 oder USB und USB-Sticks an allen üblichen Controllern: USB 3 (xHCI), USB 2 (EHCI) und USB 1.1 (UHCI, OHCI). Beides funktioniert auch hinter USB-Hubs, zum Beispiel im Monitor oder in der Tastatur, bis zu fünf hintereinander und mit höchstens 15 Anschlüssen je Hub.
- Sollte ein Rechner beim Start an einem USB-Controller hängen bleiben, hilft das Wort `nousb`: im Startmenü `e` drücken, es an die Zeile mit `kernvisor.elf` anhängen und mit `F10` starten. KernVisor lässt dann alle USB-Geräte in Ruhe

## Grenzen dieser Version
- Zugriffe auf virtuelle Geräte bearbeitet immer nur ein Kern zur Zeit. Rechnen läuft gleichzeitig, viele kleine Ein- und Ausgaben teilen sich die Leistung.
- Geeignet sind Linux-Systeme mit BIOS- oder UEFI-Start. Die Geräte für Windows sind vorbereitet, Windows selbst ist aber noch nicht getestet.
- TPM und Secure Boot sind mit Linux geprüft. Damit sind zwei Voraussetzungen von Windows 11 erfüllt, getestet ist es noch nicht. Das TPM kann RSA mit 2048 und 3072 Bit, ECC mit P-256 und P-384 sowie AES, aber kein RSA mit 4096 Bit.
- Grafikmodi mit 16 Farben werden nicht angezeigt. Die Maus gibt es nur im Browser, nicht am Bildschirm des Hosts.
- IPv6: Umleitungen von Routern (ICMPv6 Redirect) beachtet der Host nicht. Beim Zurückkehren zu einer älteren Version gilt eine feste IPv6-Adresse dort nicht, der Host nimmt dann die vom Router.
- Neue Festplatten werden vor dem ersten Start gelöscht. Bei großen Festplatten dauert das einige Minuten, der Fortschritt steht in der Liste.
- Jede VM hat höchstens 8 Prozessoren, 60 GB RAM, zwei Festplatten und zwei Netzwerkkarten. Geprüft sind bisher 5 GB.
- Auf Sticks mit NTFS lassen sich komprimierte und verschlüsselte Dateien und Sticks mit BitLocker nicht lesen, KernVisor zeigt dann einen Hinweis. Je Suche erscheinen höchstens 8 ISO-Dateien.
- Snapshots nach Zeitplan enthalten nur die Festplatten, nicht den Arbeitsspeicher. Mit Arbeitsspeicher entsteht immer nur ein Snapshot zur selben Zeit.
- Umziehen im laufenden Betrieb geht nur zwischen Rechnern mit gleichem Prozessor. HA und Cluster fehlen.
- Speicher-Überbelegung belegt erst bei Bedarf und teilt leere Seiten. Seiten voller Nullen holt der Host im laufenden Betrieb zurück. Freigegebene Seiten mit altem Inhalt kommen nur zurück, wenn das Gastsystem den Ballon-Treiber geladen hat und freie Seiten meldet (Linux ab 5.7). Wird der Speicher knapp und lässt sich nichts zurückgewinnen, hält der Host die betroffene VM an.
- Die Trennung der VMs ist nicht gegen Seitenkanalangriffe gehärtet. Nicht für wichtige Daten einsetzen.
- Mit Ubuntu 20.04 geprüft: Zweitgeräte und Vergrößern der Festplatte, Installation über das Netzwerk mit virtio-Geräten, sowohl mit BIOS als auch mit UEFI, danach Betrieb mit beiden Gerätevarianten und mit einem oder zwei Prozessoren. Andere Distributionen sind noch nicht getestet.
- Bisher nur in Emulatoren (QEMU, Bochs) geprüft, noch nicht auf echter Hardware. Bei den Netzwerkkarten betrifft das besonders
  Intel I217 bis I226 und alle Realtek-Karten, die der Emulator nicht nachbildet.

## Selbst bauen (Ubuntu 24.04)
    apt install gcc make binutils xorriso grub-pc-bin grub-efi-amd64-bin grub-common mtools dosfstools busybox-static acpica-tools \
      ovmf linux-source-6.8.0 flex bison bc libelf-dev libssl-dev lz4 cpio console-setup-linux python3 g++ nasm uuid-dev patch curl
    ./build.sh            # Ergebnis: build/kernvisor.iso, lädt dabei die Quellen fremder Bestandteile und prüft sie
Tests: `cd tests && python3 install_test.py sata-bios` (auch `nvme-uefi`, `sata-uefi`, `nvme-bios`, `nvme4k-uefi` und `sata4k-uefi` für 4096-Byte-Sektoren, das letzte braucht ein QEMU mit `ide4k.patch`), benötigt
QEMU ab Version 9 (Umgebungsvariable `QEMU`), `ovmf fdisk` und die Python-Pakete `pyte pillow`. `intel_test.py` benötigt `bochs` und eine ISO, die mit
`KV_DEFAULT=3 python3 mkimage.py /tmp/bochs.iso` gebaut wurde. `web_test.py` prüft Netzwerk, Verschlüsselung und Weboberfläche und braucht ein QEMU mit `libslirp`. `ubuntu_test.py` installiert Ubuntu über das Netzwerk (mit dem Zusatz `uefi` über UEFI),
`acpi_test.py` prüft damit das Herunterfahren, `devices_test.py` Festplatte, Netzwerkkarte und Maus. `apic_test.py` startet ein kleines Prüfsystem aus `apicguest/`.
`smp_test.py` lässt mehrere VMs gleichzeitig rechnen und schaltet sie unter Last aus und ein. Die Umgebungsvariable `KV_SMP` gibt den anderen Tests
mehrere Kerne, `KV_VCPU` den Ubuntu-Tests mehrere Prozessoren in der VM. Die Zeitmessungen in `apic_test.py` brauchen einen sonst ruhigen Rechner.
`snapram_test.py` (Teile a, b, c) prüft Snapshots mit Arbeitsspeicher mit Abbruch, Stromausfall und Last, `snapram_linux_test.py` dasselbe mit Ubuntu.
`snap_test.py` prüft Snapshots und Klone, `plan_test.py` den Zeitplan und das Löschen im laufenden Betrieb, `snap_model.c` rechnet sie mit vielen simulierten Stromausfällen durch.
`mem_test.py` prüft VMs mit mehr als 3 GB Arbeitsspeicher, `overcommit_test.py` die Speicher-Überbelegung (mehr zugesagter als vorhandener RAM), `ova_test.py` den Austausch von OVA-Dateien, `ova_linux_test.py` dasselbe mit Ubuntu in einem fremden System, `ova_fuzz.py` und `zip_test.py` das Einlesen beschädigter Dateien, `balloon_test.py` das Ballon-Gerät mit dem mitgelieferten Linux, `balloon_linux_test.py` mit Ubuntu, `altstand_test.py` angehaltene VMs und Snapshots aus einer älteren Version, `reclaim_test.py` das Zurückholen leerer Seiten im laufenden Betrieb samt Prüfsummen bei knappem Speicher, `reserve_test.py` die Reservierung und Obergrenze je VM, `pool_test.py` die Ressourcenpools und die Alarme für VM-Fehler und Snapshots, `alarm_test.py` die übrigen Alarme, `health_test.py` die Gesundheit der Datenträger samt Alarmen, `mirror_test.py` und `mirror2_test.py` den gespiegelten Datenspeicher, `uplink_test.py` den Wechsel zwischen zwei Netzwerkkarten im Host, `lock_test.py` die Sperre zwischen den Prozessorkernen mit mehr Threads als Prozessoren, `page_test.py` bedient die Weboberfläche in Chrome und findet Fehler im Skript der Seite, `overview_test.py` die Live-Werte für den Gesamtüberblick, `netcap_test.py` die Bandbreitengrenze je VM, `fat_test.py` (benötigt `exfatprogs`) ISO-Dateien auf Sticks mit FAT16, FAT32 und exFAT.
`fat_live_test.py` startet eine VM im Probebetrieb direkt von einer solchen Datei.
QEMU 10.0.2 hat auf AMD mit mehreren Kernen eine Wettlaufsituation: `cpu_clear_ignne()` in `target/i386/tcg/system/fpu_helper.c` ändert bei FPU-Befehlen
jedes Kerns ohne Sperre das Feld `hflags2` des ersten Kerns. Dabei geht selten dessen Nested-Paging-Kennzeichen verloren oder kehrt nach einem VM-Austritt zurück.
Dann startet entweder ein Gastsystem („Neustart nach dreifachem Fehler“) oder der emulierte Host neu. Abhilfe für Tests: Das Feld nur ändern, wenn `HF2_IGNNE_MASK`
gesetzt ist. Echte Prozessoren betrifft das nicht.
Ebenfalls selten stellt QEMU 10.0.2 einem Gast auf AMD denselben Interrupt zweimal zu: `helper_vmrun()` in `target/i386/tcg/system/svm_helper.c` lässt nach
`do_interrupt_x86_hardirq()` den Wert `cs->exception_index` stehen, und eine gleichzeitige Unterbrechung des Emulators wertet ihn als neue Ausnahme. Ein Gastkernel hält
dann mit einer Meldung an. Abhilfe für Tests: den Wert danach auf -1 setzen.
`tests/qemu-10.0.2.patch` enthält diese Anpassungen und auch die Sperre für CR8-Zugriffe (siehe unten), anzuwenden mit `patch -p1` im Quellcode von QEMU 10.0.2.
`ntfs_test.py` liest echte NTFS-Abbilder mit zerstückelten Dateien und zerstückeltem Dateiverzeichnis und beschädigt sie tausendfach (`ntfs_fuzz.c` mit Speicherprüfung). Es läuft vor `fat_test.py` und braucht `ntfs-3g`.
`hub_test.py` prüft Tastaturen und Sticks hinter langsamen und schnellen USB-Hubs, auch beim Umstecken. Dafür braucht QEMU zusätzlich `tests/qemu-hub.patch`: Es ergänzt schnelle Hubs und prüft die Angaben für den Controller streng.
`usb2_test.py` prüft dasselbe an EHCI, UHCI und OHCI sowie an EHCI mit Begleitern wie auf Mainboards um 2010. `usb_bochs_test.py` wiederholt den Kern davon im Emulator Bochs, dessen Nachbildung unabhängig ist. Für `uhci` braucht es dort ein SeaBIOS ohne USB (`CONFIG_USB=n`), angegeben über eine eigene `bochsrc` in `KV_BOCHSRC`.
Übersetzer für langsame Geräte in schnellen Hubs an EHCI bildet kein Emulator nach. Dieser Teil folgt der Spezifikation und ist bisher nicht praktisch geprüft.
`hostnet_test.py` prüft das eigene VLAN der Weboberfläche mit Probezeit, Rückkehr und Stromausfall.
`ip6_test.py` prüft IPv6 mit einer eigenen Gegenstelle, gefälschten Ankündigungen und 6000 veränderten Paketen, `ip6_linux_test.py` mit Ubuntu. `dhcp6_test.py` ergänzt einen DHCPv6-Server mit Fristen, Fälschungen und über 3000 veränderten Antworten sowie die feste Adresse und ihre Speicherung. `ip6_out_test.py` prüft eigene Verbindungen des Hosts mit Routern, DNS- und Zeitserver samt Fälschungen, `peer_test.py d` den Umzug über IPv6.
`net_test.py` prüft die Trennung der Netzwerke und die VLAN-Kennzeichnung am Kabel, `switch_model.py` rechnet den Switch mit zufälligen Paketen durch.
`grow_test.py` prüft das Vergrößern mit Umzug und Stromausfall, das Umbenennen und die Auslastung, `grow_linux_test.py` das Vergrößern mit Ubuntu, `stats_model.c` rechnet deren Verlauf über 30 Stunden durch.
`second_test.py` prüft zweite Festplatte und zweite Netzwerkkarte mit Snapshots, Klon, Sicherung und Stromausfall, `second_linux_test.py` dasselbe Zubehör in Ubuntu mit BIOS und UEFI.
`user_test.py` prüft Benutzerkonten und Rollen, `access_test.py` die Freigabe einzelner VMs samt Umgehungsversuchen, `sched_test.py` Priorität und Obergrenze.
`backup_test.py` prüft das Sichern und Wiederherstellen: Vergleich jedes Sektors, Abbrüche, beschädigte Dateien und Stromausfall.
`nas_test.py` sichert laufende VMs auf einen echten NFS-Server (braucht `nfs-ganesha nfs-ganesha-vfs rpcbind` und läuft als root), nach Zeitplan und mit Störungen, `nas2_test.py` auf einen eigenen, der Antworten zerstückelt, verliert oder verfälscht.
`suspend_test.py` (Teile a, b, c) prüft Anhalten und Fortsetzen mit Stromausfall und Neustart des Hosts, `suspend_linux_test.py` dasselbe mit Ubuntu unter Last, mit BIOS oder UEFI und mit jeder Festplattenart,
`intel_suspend_test.py` in Bochs auf dem Intel-Weg.
`peer_test.py` prüft die Übernahme zwischen zwei Hosts (`a`), im laufenden Betrieb (`c`) und mit gefälschten Gegenstellen (`b`), `peer_linux_test.py` zieht ein installiertes Ubuntu im Betrieb hin und zurück um, `blk_test.py` vergleicht zufällige Zugriffe auf beide Sektorgrößen mit einem Modell, `takt_test.py` zählt die Takte des Zeitgebers in VMs mit wenig Rechenzeit (Testsystem in `takt.asm`, braucht `nasm`), `trk_test.py` vergleicht den nebenher kopierten Arbeitsspeicher Byte für Byte und zählt getippte Zeichen nach, `clock_test.py` prüft Zeitabgleich, Sommerzeit und gefälschte Antworten, `clock_model.py` vergleicht die Zeitzonen mit der Zeitzonendatenbank.
`uefi_test.py` prüft den UEFI-Start mit einer ISO aus `mkuefios.sh`: Installation, Start von der Platte, gespeicherte Einstellungen und Klone.
`tpm_test.py` prüft TPM und Secure Boot mit einer ISO aus `mktpmos.sh` (signierte Startkette von Ubuntu und `tpm2-tools`): nachgerechnete Messwerte, versiegeltes Geheimnis, abgelehnte Startdatei ohne Signatur und Klone.
`tpm_move_test.py` lässt das TPM dauernd rechnen und hält die VM dabei an, setzt Snapshots zurück, sichert sie und zieht sie zwischen zwei Hosts um. `tpm_host.sh` baut das TPM als normales Programm mit Speicherprüfung,
vergleicht es mit OpenSSL und verändert Befehle zufällig (`tpm_fuzz.c`). `tpm_forge_test.py` schiebt dem Host gefälschte TPM-Inhalte unter.
`nvram_test.py` greift die UEFI-Einstellungen aus dem Gastsystem heraus an (`nvangriff.c`), mit dem Zusatz `alt` zur Gegenprobe gegen eine Version ohne Schutz. `nvram_move_test.py` prüft dasselbe mit Anhalten, Snapshots und Umzug.
`flash_fuzz.c` zerstört die Einstellungen auf dem Entwicklungsrechner zufällig und lässt beim Speichern den Strom ausfallen.
QEMU 10.0.2 bricht dabei selten mit „assertion failed: bql_locked“ ab, weil es bei CR8-Zugriffen einer VM eine eigene Sperre auslässt.
`os_test.py` und `intel_iso_test.py` prüfen fremde Systeme mit einer ISO aus `mktestos.sh`.

## Fremde Bestandteile auf der ISO
BearSSL 0.6 (MIT, Thomas Pornin, unverändert, https://bearssl.org) ist in den Kernel eingebunden, der Lizenztext liegt auf der ISO.
OVMF aus EDK II (BSD-2-Clause-Patent und weitere freie Lizenzen), gebaut aus dem Ubuntu-Quellpaket `edk2` 2024.02-2ubuntu0.10 mit den Einstellungen in `guest/mkuefi.sh` und einer kleinen Ergänzung (`guest/uefi.patch`). Der Lizenztext liegt auf der ISO.
TPM 2.0: Referenz der Trusted Computing Group von Microsoft (BSD, https://github.com/microsoft/ms-tpm-20-ref, Stand `ee21db0a`) mit den Korrekturen in `src/tpm/referenz.patch`, darunter CVE-2025-2884, CVE-2026-6726 und CVE-2026-6727. Es rechnet mit BearSSL. Der Lizenztext liegt auf der ISO.
Die Schlüssel für Secure Boot stammen von Microsoft und Ubuntu und kommen aus dem Ubuntu-Paket `ovmf`.
SeaBIOS 1.16.3 (LGPL-3.0, unverändert, https://github.com/coreboot/seabios, Einstellungen in `build.sh`),
Linux 6.8 (GPL-2.0), BusyBox 1.36.1 (GPL-2.0) und GRUB 2.12 (GPL-3.0) aus den Ubuntu-24.04-Quellpaketen, unverändert,
Quellen: `apt source linux busybox grub2`. Bildschirmschrift: Terminus (SIL OFL 1.1).

## Aufbau
`boot.S` Start und VM-Eintritt · `vmx.c` Intel · `svm.c` AMD · `smp.c` Prozessorkerne · `vm.c` Geräte und Scheduler · `pcdev.c` PC-Geräte für fremde Systeme · `ova.c` OVA und VMDK · `zip.c` Deflate · `apic.c` Interrupts · `flash.c` Speicher der UEFI-Einstellungen und Secure Boot · `tpm.c`, `tpm/` TPM 2.0 · `e1000.c` Intel-Netzwerkkarte · `snap.c` Snapshots · `clock.c` Uhr, Zeitzone und Zeitabgleich · `suspend.c` Anhalten und Fortsetzen · `backup.c` Sicherungsdateien · `move.c` Übernahme von einem anderen Host · `store.c` Partitionen, Datenspeicher,
Installation · `net.c` Switch und TCP/IP · `ip6.c` IPv6 des Hosts · `nic.c` Netzwerkkarten · `tls.c` Verschlüsselung · `web.c`, `page.html` Weboberfläche · `block.c` SATA/NVMe · `mir.c` Spiegel · `ntfs.c` NTFS · `fat.c` Dateien auf USB-Sticks · `xhci.c`, `input.c` Tastatur · `usb2.c` ältere USB-Controller · `con.c` Bildschirm · `ui.c` Oberfläche

## Lizenz
Der eigene Code von KernVisor steht unter der [MIT-Lizenz](LICENSE). Für fremde Bestandteile gelten eigene Lizenzen, siehe [Lizenzhinweise](LIZENZHINWEISE.md).
