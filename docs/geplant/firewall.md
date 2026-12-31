# Integrierte Firewall für Hosts und VMs: Vorschläge

[English](../roadmap/firewall.md) · **Deutsch**

**Status:** Entwurf, noch nichts davon ist umgesetzt.

## Ziel

KernVisor entscheidet selbst, welche Verbindungen erlaubt sind: zum Host, zu jeder VM und von jeder VM. Der Schutz sitzt im virtuellen Switch, also außerhalb der Gastsysteme. Auch wer eine VM übernimmt, kann ihn von dort nicht abschalten.

## Was schon da ist

| Baustein | Nutzen für die Firewall |
|---|---|
| Virtueller Switch (`sw_in` in `net.c`) | Der Verkehr aller VMs kommt hier vorbei, eine Prüfstelle genügt |
| Schutz vor gefälschten Absendern | Regeln können sich auf die MAC-Adresse der VM verlassen |
| Getrennte Netzwerke und VLANs | grobe Trennung, die Firewall ergänzt feine Regeln |
| Wenige offene Dienste am Host | Ports 443 und 80, dazu Antworten auf Ping |
| Probezeit für Netzwerkeinstellungen | Vorbild, damit sich niemand aussperrt |

## Zwei Bereiche

| | Firewall für den Host | Firewall für VMs |
|---|---|---|
| Schützt | Weboberfläche und Umzug von VMs | jede VM einzeln oder eine ganze Gruppe |
| Typische Regel | Verwaltung nur von bestimmten Adressen | „Webserver: nur 80 und 443 von außen“ |
| Voreinstellung | wie heute, alles erlaubt | wie heute, alles erlaubt |

## Drei Arten zu prüfen

| | A: Einzelne Pakete | B: Mit Verbindungen | C: Mit Blick in den Inhalt |
|---|---|---|---|
| Prinzip | jedes Paket für sich, nach Adresse, Protokoll und Port | merkt sich erlaubte Verbindungen und lässt Antworten durch | erkennt Anwendungen und Angriffe |
| Bedienung | Antworten brauchen eigene Regeln | einfach, eine Regel je Dienst | aufwendig |
| Speicher und Rechenzeit | sehr wenig | wenig, je Verbindung ein Eintrag | viel |
| Aufwand | niedrig | mittel | sehr hoch |

**Empfehlung:** A für den Host, weil er nur wenige feste Dienste anbietet, und B für die VMs. C bleibt besser eigenen Systemen überlassen, die als VM laufen. Der Lauschmodus dafür ist schon vorhanden.

## So sieht eine Regel aus

| Feld | Beispiel |
|---|---|
| Richtung | ankommend oder ausgehend |
| Gegenstelle | alle, eine Adresse, ein Bereich wie `192.168.1.0/24`, eine VM oder eine Gruppe |
| Dienst | TCP, UDP oder ICMP, mit Port oder Bereich |
| Aktion | erlauben oder verwerfen |
| Protokoll | auf Wunsch festhalten |

Die Regeln gelten von oben nach unten, die erste passende entscheidet. Am Ende steht eine Voreinstellung je Richtung. **Vorlagen** wie „Webserver“, „Nur Fernwartung“ oder „Kein Internet“ sparen das Eintippen.

## Vorgeschlagene Stufen

Jede Stufe ist für sich nützlich.

1. **Zugriff auf den Host begrenzen.** Eine Liste erlaubter Adressen für die Weboberfläche, Ping wahlweise abschaltbar. Neue Regeln gelten zuerst drei Minuten auf Probe.
2. **Regeln je VM.** Ankommend und ausgehend, für IPv4 und IPv6, mit gemerkten Verbindungen und Vorlagen.
3. **Gruppen.** Eine Regelliste gilt für alle VMs einer Gruppe.
4. **Übersicht und Protokoll.** Treffer je Regel und verworfene Verbindungen, auch über den vorhandenen Syslog-Versand.
5. **Schutz vor Überlastung.** Obergrenzen für neue Verbindungen je VM.
6. **Im Cluster.** Regeln und gemerkte Verbindungen ziehen beim Umzug einer VM mit um.

## Worauf es ankommt

- **Rettungsweg:** Am Bildschirm des Hosts lässt sich die Host-Firewall jederzeit abschalten.
- **IPv4 und IPv6 gleich behandeln.** Sonst bliebe ein Weg offen, den niemand bemerkt.
- **Notwendiges bleibt möglich:** ARP, DHCP und die Nachbarsuche von IPv6 brauchen eigene Behandlung, sonst verliert eine VM ihr Netzwerk.
- **Zerlegte Pakete:** Teilstücke ohne Portangabe dürfen eine Regel nicht umgehen. Zu Beginn verwirft die Firewall sie bei VMs mit Regeln.
- **Feste Grenzen:** Die Liste der Verbindungen ist je VM begrenzt. Eine VM kann so den Speicher der anderen nicht verbrauchen.
- **Rechte:** Regeln ändern nur Konten, die alles verwalten dürfen.
- **Bestehende VMs** behalten ihr Verhalten. Die Firewall greift erst, wenn man sie einschaltet.

## Offene Punkte

- Regeln brauchen Platz in den gespeicherten Einstellungen und gehören in die Sicherung der Host-Einstellungen.
- VMs, die unter fremden Adressen senden dürfen, brauchen eine eigene Entscheidung.
- Der Lauschmodus zeigt den Verkehr des Netzwerks. Festzulegen ist, ob vor oder nach der Prüfung.
- Das Tempo ist zu messen, vor allem bei vielen kleinen Paketen.
- **Rust:** Die Prüfstelle verarbeitet fremde Pakete und ist gut abgegrenzt. Sie eignet sich, um gleich in Rust zu entstehen.

## Woran man den Erfolg misst

Zwei VMs und eine Gegenstelle im Emulator. Tests prüfen jede Regelart über IPv4 und IPv6, senden zufällig veränderte und zerlegte Pakete und füllen die Liste der Verbindungen. Verbotenes kommt nie an, Erlaubtes immer, und der Host bleibt erreichbar.

## Was die Firewall nicht ersetzt

Aktuelle Gastsysteme, sichere Passwörter und die Firewall des Routers bleiben wichtig. Den Inhalt verschlüsselter Verbindungen sieht sie nicht.
