Alle Werte stehen bei der VM unter **Mehr** und lassen sich im laufenden Betrieb ändern, sofern nichts anderes dabeisteht.

## Prozessor

KernVisor nutzt bis zu 32 Kerne, eine VM bekommt 1 bis 8 Prozessoren. Die Zahl änderst du bei ausgeschalteter VM.

- **Priorität** zählt, wenn mehr VMs rechnen wollen, als der Host schafft. „Hoch“ bekommt doppelt so viel wie „normal“, „normal“ doppelt so viel wie „niedrig“.
- **Rechenzeit höchstens in %** ist eine feste Obergrenze. 100 % heißt ohne Grenze.

## Arbeitsspeicher

Eine VM bekommt 64 MB bis 60 GB. Die Größe änderst du bei ausgeschalteter VM. Für mehr als 3 GB braucht das Gastsystem 64 Bit.

- **Speicher mindestens** hält der Host für die laufende VM immer frei.
- **Speicher höchstens** begrenzt, was die VM belegen darf. 0 heißt unbegrenzt.

### Mehr zusagen, als vorhanden ist

Der Host vergibt Speicher erst, wenn eine VM ihn wirklich nutzt. Deshalb darf die Summe aller VMs größer sein als der eingebaute Speicher. Der Überblick zeigt dann „überbelegt“.

Freien Speicher holt sich der Host zurück. Am besten gelingt das mit virtio-Geräten und Linux ab Version 5.7, zum Beispiel Ubuntu ab 22.04. Reicht der Speicher trotzdem nicht, hält der Host die betroffene VM mit einer Meldung an und schützt so die übrigen.

## Ressourcenpools

Ein Pool legt Speicherwerte für eine ganze Gruppe fest. Gib den VMs zuerst unter **Mehr** dieselbe Gruppe und klicke dann neben der Gruppe auf **Pool**.

![Dialog für einen Ressourcenpool](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/pool.png)

- **Reservieren:** Dieser Speicher bleibt für die Gruppe frei, auch wenn dort keine VM läuft.
- **Höchstens vergeben:** Eine VM startet nur, wenn die eingeschalteten VMs der Gruppe zusammen darunter bleiben.
- Mit 0 in beiden Feldern endet der Pool. Möglich sind bis zu 8 Pools.

## Netzwerk-Tempo

**Netzwerk höchstens in MBit/s** begrenzt eine VM je Richtung, für beide Netzwerkkarten zusammen. 0 heißt unbegrenzt.
