## Häufige Fragen

**Der Browser warnt vor der Verbindung. Ist das normal?**
Ja, beim ersten Besuch. Der Host stellt sein Zertifikat selbst aus. Vergleiche den Fingerabdruck mit dem am Host unter `W`. Mit einer festen Adresse bleibt das Zertifikat länger gleich.

**Die Weboberfläche ist gesperrt.**
Lege zuerst am Host mit `W` und `P` ein Passwort fest.

**Ich erreiche den Host nach einer Netzwerkänderung nicht mehr.**
Warte 3 Minuten. Ohne Anmeldung unter der neuen Adresse kehrt der Host zu den bisherigen Einstellungen zurück.

**Knöpfe sind grau.**
Viele Einstellungen gibt es nur bei ausgeschalteter VM. Fahre mit der Maus über den Knopf, dann erscheint der Hinweis.

**Die Festplatte lässt sich nicht vergrößern.**
Schalte die VM aus und lösche ihre Snapshots.

**Eine angehaltene VM lässt sich nach einer Aktualisierung nicht fortsetzen.**
Wähle „Zustand verwerfen“ und starte sie neu. Fahre VMs künftig vor einer Aktualisierung herunter.

**Meine ISO startet nicht.**
Schalte Secure Boot für die VM aus und prüfe die Wahl zwischen BIOS und UEFI.

## Höchstwerte

| | Je VM |
|---|---|
| Prozessoren | 8 |
| Arbeitsspeicher | 60 GB (geprüft bis 5 GB) |
| Festplatten | 2 |
| Netzwerkkarten | 2 |
| Snapshots | 8 |

Der Host nutzt bis zu 32 Kerne. Möglich sind 8 zusätzliche Netzwerke, 8 weitere Konten und 8 Ressourcenpools.

## Stand der Prüfung

- KernVisor ist in den Emulatoren QEMU und Bochs geprüft, noch nicht auf echter Hardware.
- Als Gastsystem ist Ubuntu 20.04 geprüft, mit BIOS und mit UEFI. Andere Distributionen sind noch nicht getestet.
- Die Geräte für Windows sind vorbereitet, Windows selbst ist noch nicht getestet.
- Hochverfügbarkeit und Cluster gibt es noch nicht.
- Die Trennung der VMs ist nicht gegen Seitenkanalangriffe gehärtet. Setze KernVisor nicht für wichtige Daten ein.

Alle technischen Einzelheiten stehen in der [Anleitung im Repository](https://github.com/jaenicket/kernvisor#readme).
