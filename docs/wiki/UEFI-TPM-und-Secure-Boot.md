## BIOS oder UEFI?

UEFI passt zu neueren Systemen und zu Festplatten über 2 TB, BIOS startet etwas schneller. Du wählst beim Anlegen der VM im Feld **Start mit**. Bleib nach der Installation bei der gewählten Art, denn ein installiertes System startet meist nur damit.

![Ubuntu mit UEFI in einer VM](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/ubuntu-mit-uefi.png)

*Installiertes Ubuntu 20.04 mit UEFI, Aufnahme aus einer früheren Version*

## TPM 2.0 und Secure Boot

Beides gibt es für VMs mit UEFI. Du findest es beim Anlegen im Feld **Sicherheit** oder später unter **Mehr**, solange die VM ausgeschaltet ist.

- **TPM 2.0** verwahrt Schlüssel. Betriebssysteme öffnen damit zum Beispiel verschlüsselte Festplatten beim Start ohne Passwort.
- **Secure Boot** lässt nur Startdateien zu, deren Signatur zu den Schlüsseln von Microsoft passt. Das gilt für Windows und viele Linux-Systeme wie Ubuntu, Debian und Fedora.

Startet eine Installations-ISO damit nicht, schalte Secure Boot für diese VM aus.

## Das hilft dir später

- Schalte Secure Boot **vor** der Installation ein. Nach einer späteren Änderung fragt eine mit dem TPM verschlüsselte Festplatte nach ihrem Wiederherstellungsschlüssel.
- Bewahre Wiederherstellungsschlüssel außerhalb der VM auf.
- Wer das TPM ausbaut, löscht seinen Inhalt endgültig.
- Klone und Sicherungen enthalten das TPM. Snapshots enthalten es nur, wenn der Arbeitsspeicher dabei ist.
- Fahre VMs mit TPM vor einer Aktualisierung von KernVisor herunter.
- Der Inhalt des TPM liegt unverschlüsselt auf dem Host und in Sicherungen.
