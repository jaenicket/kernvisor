Alles rund um Netzwerke und den Host findest du auf der Startseite unter **Netzwerke**.

![Bereich Netzwerke](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/netzwerke.png)

## Das Hausnetz

Ohne weitere Einstellung hängen alle VMs im **Hausnetz**. Sie bekommen ihre Adresse vom selben Router wie deine anderen Geräte.

## Eigene Netzwerke anlegen

**Neues Netzwerk** legt bis zu 8 weitere Netzwerke an.

![Dialog Neues Netzwerk](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/neues-netzwerk.png)

| Verbindung | Wirkung |
|---|---|
| nur zwischen den VMs | Kein Weg nach außen und zum Host. Mit dem Haken „Adressen vergeben“ verteilt der Host feste Adressen aus `10.<Netz>.0.0/24` |
| über das Netzwerkkabel mit VLAN | Die Pakete tragen am Kabel die VLAN-Nummer. Dein Switch gibt dieses VLAN am Anschluss des Hosts mit Kennzeichnung (tagged) weiter |

Das Netzwerk einer VM wählst du beim Anlegen oder unter **Mehr**, auch im laufenden Betrieb. Danach braucht die VM meist eine neue Adresse, zum Beispiel durch einen Neustart.

## Adresse des Hosts ändern

Klicke bei „Host und Weboberfläche“ auf **Ändern**. Dort stellst du eine feste Adresse, ein eigenes VLAN und IPv6 ein.

![Dialog Netzwerk des Hosts](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/host-netzwerk.png)

**Du kannst dich nicht aussperren:** Neue Einstellungen gelten zuerst nur zur Probe. Melde dich innerhalb von 3 Minuten unter der neuen Adresse an, dann bleiben sie. Sonst gelten wieder die bisherigen.

### IPv6

| Auswahl | Bedeutung |
|---|---|
| automatisch vom Router | Der Router nennt den Bereich, auf Hinweis fragt der Host auch DHCPv6 |
| feste Adresse | zum Beispiel `fd00::50/64` |
| immer über DHCPv6 | Der Host nutzt nur die Adresse des DHCPv6-Servers |

Im Browser steht eine IPv6-Adresse in eckigen Klammern: `https://[fd00::50]`. Deine VMs nutzen IPv6 unabhängig von dieser Einstellung.

## Für besondere Fälle

Beide Schalter stehen bei der VM unter **Mehr** und wirken sofort. Lass sie aus, solange du sie nicht brauchst.

- **Fremde Absenderadressen zulassen:** für verschachtelte Virtualisierung oder Lastverteilung.
- **Lauschmodus:** Die VM empfängt den gesamten Verkehr ihres Netzwerks, etwa zur Angriffserkennung.

## Zwei Netzwerkkarten im Host

Stecken zwei bis vier unterstützte Karten im Host, übernimmt bei einem Ausfall die nächste nach etwa einer Sekunde. Schließe alle an dasselbe Netzwerk an, am besten an verschiedene Switches. Der [[Überblick|Auslastung-und-Alarme]] zeigt, welche Karte gerade arbeitet.

## Sicherheit

Die Weboberfläche ist mit TLS 1.2 verschlüsselt. Gib sie trotzdem nicht ins Internet frei.
