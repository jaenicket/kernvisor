Neben `admin` legst du unter **Benutzer** bis zu 8 eigene Konten an.

![Dialog Benutzer](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/benutzer.png)

## Rollen

| Rolle | Rechte |
|---|---|
| nur ansehen | Zustand und Auslastung sehen |
| VMs bedienen | zusätzlich starten, herunterfahren, ausschalten, CD wechseln, Bildschirm nutzen, Protokoll lesen |
| alles verwalten | alle Rechte wie `admin` |

## Nur bestimmte VMs freigeben

Klicke neben dem Konto auf **VMs** und wähle „nur ausgewählte VMs“.

![VMs für ein Konto freigeben](https://raw.githubusercontent.com/jaenicket/kernvisor/main/docs/wiki/bilder/vm-freigaben.png)

Alle anderen VMs sind für dieses Konto unsichtbar. Neue VMs gibst du bei Bedarf einzeln frei. Das Protokoll des Hosts entfällt für solche Konten.

## Sitzungen

Unter „Angemeldete Sitzungen“ siehst du, wer gerade Zugriff hat. **Abmelden** beendet eine Sitzung sofort. Sitzungen enden außerdem nach 12 Stunden und bei einem Neustart des Hosts.

## Passwort vergessen?

Das Passwort von `admin` legst du am Bildschirm des Hosts mit `W` und `P` neu fest. Dabei werden alle Konten abgemeldet. Die Passwörter der übrigen Konten setzt du im Dialog **Benutzer** neu.
