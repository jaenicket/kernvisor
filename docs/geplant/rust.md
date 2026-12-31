# Schrittweise Umsetzung in Rust: Vorschläge

[English](../roadmap/rust.md) · **Deutsch**

**Status:** Entwurf. Der Kernel besteht heute aus C und etwas Assembler.

## Ziel

Speicherfehler wie Zugriffe hinter das Ende eines Puffers verhindert Rust weitgehend schon beim Übersetzen, die übrigen Bereichsfehler stoppt es beim Ausführen. Das hilft besonders dort, wo KernVisor Daten von außen annimmt: aus dem Netzwerk, von USB-Sticks und aus den VMs.

Google berichtet für Android von deutlich weniger Speicherfehlern in Rust als in C und C++ und setzt dabei vor allem auf [Rust in neuem Code statt auf ein Umschreiben des alten](https://blog.google/security/rust-in-android-move-fast-fix-things/).

## Drei Wege

| | A: Teil für Teil | B: Nur Neues in Rust | C: Alles neu schreiben |
|---|---|---|---|
| Prinzip | ein C-Modul nach dem anderen ersetzen | vorhandenes C bleibt, neue Funktionen entstehen in Rust | ein neuer Kernel neben dem alten |
| Lauffähig | nach jedem Schritt | immer | erst am Ende |
| Nutzen | wächst mit jedem Modul | nur für neue Teile | am größten, aber spät |
| Risiko | gering, jedes Modul wird gegen das alte geprüft | gering | hoch, bewährte Teile gehen verloren |
| Aufwand | mittel, gut aufteilbar | niedrig | sehr hoch |

**Empfehlung:** A und B zusammen. Gefährdete Module wechseln nacheinander, und Neues wie der [Cluster](cluster.md) entsteht gleich in Rust.

## Vorgeschlagene Reihenfolge

1. **Probe mit `zip.c`** (Packen und Entpacken). Das Modul ist klein, hat nur zwei Funktionen nach außen und mit `zip_test.py` einen eigenen Test. Danach zeigt sich, wie gut Tempo, Größe und Bauablauf passen.
2. **Fremde Dateien und Datenträger:** `fat.c`, `ntfs.c`, `ova.c`. Für alle gibt es Tests mit absichtlich beschädigten Daten.
3. **Neue Funktionen**, vor allem der Cluster.
4. **Netzwerk:** `nas.c`, `move.c`, `ip6.c`, `net.c` und die Anfragen in `web.c`.
5. **Geräte der VMs:** `e1000.c`, `ahci.c`, `pcdev.c`, `flash.c`. Hier kommen die Daten aus dem Gastsystem.
6. **Kern:** `vm.c`, `mem.c`, `vmx.c`, `svm.c` zuletzt oder gar nicht. Sie arbeiten direkt mit der Hardware und brauchen auch in Rust viele ungeprüfte Stellen (`unsafe`), der Gewinn ist dort am kleinsten.

`boot.S` bleibt Assembler. BearSSL und die TPM-Referenz bleiben fremde C-Bibliotheken.

## So passt Rust in den Kernel

- **Ziel `x86_64-unknown-none`:** Es ist für Programme ohne Betriebssystem gedacht und verzichtet wie der heutige C-Code auf [Gleitkomma-Register und Red Zone](https://doc.rust-lang.org/rustc/platform-support/x86_64-unknown-none.html).
- **Einbinden:** Rust wird als Bibliothek übersetzt und vom vorhandenen `Makefile` dazugelinkt. Ein kleiner Versuch mit Rust 1.100 und einer Prüfsummen-Funktion ließ sich so mit freistehendem C verbinden.
- **Schmale Grenze:** Jedes Modul behält seine heutigen Funktionen nach außen. Nur dort steht `unsafe`, mit einer Begründung je Stelle.
- **Speicher:** Zu Beginn feste Puffer wie heute, also ohne dynamischen Speicher.
- **Fehler:** Ein Abbruch in Rust (Panic) würde den ganzen Host treffen. Module melden Fehler deshalb als Rückgabewert, und beschädigte Daten dürfen nie einen Abbruch auslösen.
- **Stabile Version:** Nur Funktionen der stabilen Rust-Ausgabe, mit fest eingetragener Version. Einsprünge für Interrupts bleiben daher in `boot.S`.
- **Fremde Pakete:** zunächst keine. Alles bleibt ohne Internet baubar.

## Prüfung je Modul

- Alte und neue Fassung bekommen dieselben Eingaben und müssen dieselben Ergebnisse liefern.
- Alle vorhandenen Tests des Moduls laufen unverändert, auch die mit beschädigten Daten.
- Der Rust-Teil ist höchstens 10 % langsamer als das C-Modul. Das ist ein Vorschlag als Startwert.
- Erst danach verschwindet die C-Fassung.

## Was Rust nicht löst

Denkfehler, Zeitprobleme mit der Hardware und Fehler in `unsafe`-Stellen bleiben möglich. Tests und Prüfungen auf echter Hardware sind weiterhin wichtig. Außerdem braucht der Bau ein zweites Werkzeug, und eine Zeit lang gibt es zwei Sprachen im Projekt.

## Entscheidung nach der Probe

Nach Schritt 1 vergleichen: Tempo, Größe des Kernels, Bauzeit und Lesbarkeit. Überzeugt das Ergebnis, folgt Schritt 2. Sonst bleibt `zip.c`, wie es ist.
