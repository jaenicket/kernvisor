## Von einem anderen KernVisor-Host übernehmen

Beide Hosts sind eingeschaltet und im selben Netzwerk erreichbar. Öffne die Weboberfläche des **neuen** Hosts:

1. Auf **Von anderem Host** klicken und die Adresse des anderen Hosts eingeben.
2. Den angezeigten Fingerabdruck mit dem Bildschirm des anderen Hosts vergleichen (Taste `W`).
3. Mit einem Konto des anderen Hosts anmelden, das alles verwalten darf.
4. Bei einer VM **Umziehen** oder **Kopieren** wählen.

![Adresse des anderen Hosts eingeben](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/anderer-host-adresse.png)

![VMs des anderen Hosts](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/anderer-host-liste.png)

| | Umziehen | Kopieren |
|---|---|---|
| Original | wird entfernt, sobald am neuen Host alles sicher gespeichert ist | bleibt bestehen |
| MAC-Adressen | bleiben gleich | werden neu vergeben |

**Im laufenden Betrieb** zieht eine VM um, wenn beide Hosts den gleichen Prozessor und dieselbe KernVisor-Version haben. Sie macht nur zum Schluss eine kurze Pause. Sonst fährt sie vorher herunter.

Die Übertragung ist verschlüsselt. Snapshots, ISOs und Zeitpläne ziehen nicht mit um, und die VM hängt zuerst im Hausnetz.

## VM an VMware oder VirtualBox geben

1. Die VM herunterfahren.
2. **Mehr**, **Sichern** und als Ziel **OVA für VMware und VirtualBox** wählen.
3. Die Seite offen lassen, bis der Download beginnt.

Das mitgelieferte Linux lässt sich nicht als OVA ausgeben.

## VM aus VMware oder VirtualBox einlesen

Klicke auf **Aus Datei** und wähle

- eine `.ova`-Datei,
- eine `.ovf`-Datei **zusammen mit allen** `.vmdk`-Dateien oder
- eine einzelne `.vmdk`-Datei im Format streamOptimized.

## Gut zu wissen

- Netzwerkkarten heißen im Gastsystem danach oft anders. Passe dort die Netzwerkeinstellungen an.
- Snapshots, UEFI-Einstellungen, Secure Boot und TPM sind in einer OVA nicht enthalten. Schalte Verschlüsselungen, die am TPM hängen (zum Beispiel BitLocker), vorher aus.
- Der Austausch ist mit nachgebildeten Dateien von ESXi und VirtualBox geprüft, mit einem echten ESXi noch nicht.
