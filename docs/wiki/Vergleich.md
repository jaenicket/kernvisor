Diese Seite stellt KernVisor 0.67 neben VMware ESXi 8 und Proxmox VE 9.3. Stand: 31. Dezember 2026.

**Kurz gesagt:** Für den produktiven Einsatz sind ESXi und Proxmox VE die passende Wahl. KernVisor bringt für einen einzelnen Host viele Funktionen mit und eignet sich zum Lernen und Ausprobieren.

## Die wichtigsten Funktionen

| | KernVisor 0.67 | ESXi 8 | Proxmox VE 9.3 |
|---|---|---|---|
| **Basis** | eigener Kernel | eigener Kernel (VMkernel) | Debian mit KVM |
| **Virtualisierung** | eigener Hypervisor auf Intel VT-x oder AMD-V | VMwares Hypervisor auf Intel VT-x oder AMD-V | KVM und QEMU auf Intel VT-x oder AMD-V |
| **Kosten** | kostenlos, eigener Code unter MIT-Lizenz | Abo je Kern, 8.0 U3e auch gratis mit Grenzen | kostenlos, Support ab 120 € je CPU-Sockel und Jahr |
| **Größte VM** | 8 vCPU, 60 GB RAM (geprüft bis 5 GB) | 768 vCPU, 24 TB RAM (gratis: 8 vCPU) | kein offizieller Wert je VM gefunden, Host bis 8192 logische CPUs |
| **Windows als Gast** | noch nicht getestet | ✓ | ✓ |
| **Container** | – | – | ✓ (LXC) |
| **Snapshots mit Arbeitsspeicher** | ✓ | ✓ | ✓ |
| **UEFI, TPM 2.0, Secure Boot** | ✓ | ✓ | ✓ |
| **Umzug im laufenden Betrieb** | ✓, bei gleichem Prozessor und gleicher Version | ✓ mit vCenter | ✓ |
| **Hochverfügbarkeit, Cluster** | – | ✓ mit vCenter | ✓ |
| **Sicherung** | ✓ eingebaut, mit Zeitplan auf NFS | über Zusatzprogramme | ✓ eingebaut, dazu Proxmox Backup Server |
| **Speicher** | lokal, auf Wunsch gespiegelt | lokal, SAN, NFS, vSAN | lokal, ZFS, Ceph, SAN, NFS |
| **Netzwerk** | VLAN | VLAN, verteilte Switches | VLAN, VXLAN, EVPN |
| **Rechte** | 3 Rollen, Freigabe je VM | fein einstellbar | fein einstellbar, mit Zwei-Faktor-Anmeldung |
| **PCI-Geräte durchreichen** | – | ✓ | ✓ |
| **Auf echter Hardware erprobt** | noch offen | ✓ | ✓ |

## Gut zu wissen

- Der Gratis-Version von ESXi fehlen vCenter, der Umzug im laufenden Betrieb, Hochverfügbarkeit und die Schnittstelle für Backup-Programme.
- ESX 9 gibt es nicht als Gratis-Version. Der allgemeine Support für ESXi 8 endet am 11. Oktober 2027.
- VMs lassen sich als OVA zwischen KernVisor und VMware austauschen, siehe [[Umziehen und Austauschen|Umziehen-und-Austauschen]]. Mit einem echten ESXi ist das noch nicht getestet.
- Was KernVisor noch nicht kann, steht unter [[Hilfe und Grenzen|Hilfe-und-Grenzen]].

## Quellen

- Proxmox: [Roadmap](https://pve.proxmox.com/wiki/Roadmap), [Funktionen](https://www.proxmox.com/en/products/proxmox-virtual-environment/features), [Vergleich](https://www.proxmox.com/proxmox-ve/comparison), [Preise](https://proxmox.com/en/products/proxmox-virtual-environment/pricing), [VMs](https://pve.proxmox.com/pve-docs/chapter-qm.html) und [Benutzer](https://pve.proxmox.com/pve-docs/chapter-pveum.html)
- VMware: [Höchstwerte](https://docs.vmware.com/en/VMware-vSphere/8.0/vsphere-vm-administration/GUID-789C3913-1053-4850-A0F0-E29C3D32B6DA.html), [Grenzen der Gratis-Version](https://www.info2soft.com/blogs/esxi-free-limitations.html), [ESX 9 und Support-Ende](https://virtualizationreview.com/articles/2026/12/22/vmware-brought-back-free-esxi-then-left-version-9-behind.aspx)

Einige allgemein bekannte Angaben zu ESXi, etwa zu Speicherarten und Rechten, sind ohne eigene Quelle aufgeführt. Preise und Funktionen können sich ändern.

VMware und ESXi sind Marken von Broadcom, Proxmox ist eine Marke der Proxmox Server Solutions GmbH. KernVisor ist ein unabhängiges Projekt und steht mit beiden in keiner Verbindung.
