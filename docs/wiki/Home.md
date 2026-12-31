**KernVisor** macht aus einem PC einen Host für virtuelle Maschinen (VMs). Es läuft direkt auf dem Rechner, ohne Windows oder Linux darunter, und du bedienst es im Browser. Der Kernel ist eigenständig entwickelt und enthält keinen Code von VMware.

**Grundlage der Virtualisierung** sind die eingebauten Funktionen des Prozessors: Intel VT-x mit EPT oder AMD-V mit Nested Paging. KernVisor steuert sie mit seinem eigenen Kernel und baut nicht auf KVM, Xen oder Hyper-V auf.

Dieses Wiki beschreibt **Version 0.67**.

![Startseite der Weboberfläche mit vier VMs](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/startseite.png)

## Schnell zum Ziel

| Ich möchte … | Seite |
|---|---|
| KernVisor auf einen Rechner bringen | [[Installation]] |
| mich anmelden und die erste VM starten | [[Erste Schritte\|Erste-Schritte]] |
| eine VM nur mit der Tastatur am Host installieren | [[VM an der Konsole installieren\|VM-an-der-Konsole-installieren]] |
| eine VM einstellen, vergrößern oder anhalten | [[Virtuelle Maschinen\|Virtuelle-Maschinen]] |
| Prozessor, Speicher und Netzwerk-Tempo verteilen | [[Ressourcen verteilen\|Ressourcen-verteilen]] |
| VMs voneinander trennen oder VLANs nutzen | [[Netzwerke]] |
| vor einer Änderung den Stand festhalten | [[Snapshots und Klone\|Snapshots-und-Klone]] |
| VMs sichern, auch automatisch auf ein NAS | [[Sichern und Wiederherstellen\|Sichern-und-Wiederherstellen]] |
| VMs umziehen oder mit VMware austauschen | [[Umziehen und Austauschen\|Umziehen-und-Austauschen]] |
| moderne Systeme mit UEFI, TPM und Secure Boot starten | [[UEFI, TPM und Secure Boot\|UEFI-TPM-und-Secure-Boot]] |
| anderen Personen Zugriff geben | [[Benutzer und Rechte\|Benutzer-und-Rechte]] |
| sehen, wie es dem Host geht | [[Auslastung und Alarme\|Auslastung-und-Alarme]] |
| Uhr, Spiegel, Wartung und Protokoll einrichten | [[Host verwalten\|Host-verwalten]] |
| direkt am Bildschirm des Hosts arbeiten | [[Tastatur am Host\|Tastatur-am-Host]] |
| KernVisor mit ESXi und Proxmox vergleichen | [[Vergleich]] |
| eine Frage klären oder Grenzen nachlesen | [[Hilfe und Grenzen\|Hilfe-und-Grenzen]] |

## Gut zu wissen

> KernVisor ist bisher in Emulatoren geprüft, noch nicht auf echter Hardware. Nutze es zum Lernen und Ausprobieren und bewahre wichtige Daten an einem anderen Ort auf.

Die Screenshots zeigen die Weboberfläche von Version 0.67 mit Beispieldaten. Die Bilder der Konsole zeigen den echten Bildschirm des Hosts. Drei Bilder stammen aus früheren Versionen und sind entsprechend gekennzeichnet.
