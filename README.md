# HaLowDeck
**Dein Monitor. Deine Kameras. Deine Regeln.**  
*One screen. All yours.*

<img src="docs/images/halowdeck.svg" width="80" alt="HaLowDeck Logo">

Von [Bigdeath](https://github.com/Bigdeath). Drei zusätzliche RTSP-Kameras auf dem vorhandenen JolyWell-Babyphone-Monitor. Kamera 1 bleibt unverändert.

![Weboberfläche mit Beispieldaten](docs/images/web-desktop.png)

[Mobile Ansicht](docs/images/web-mobile.png) · [Update-Menü](docs/images/web-ota.png)

## Downloads

| | Anleitung | Download |
|---|---|---|
| Erstinstallation | [Installieren](INSTALLATION.md) | [Installationspaket v3](HaLowDeck-Installation-v3.zip) |
| Aktualisierung | [Update installieren](UPDATES.md) | [Update v3 (.jwu)](HaLowDeck-v3.jwu) |
| Wiederherstellung | [Original wiederherstellen](WIEDERHERSTELLUNG.md) | Eigenes Originalbackup |

[SHA256-Prüfsummen](SHA256SUMS.txt)

## Funktionen

- Vier Kameraplätze, Vollbild und Vierfach-Split
- Drei frei konfigurierbare RTSP-Streams
- Lokale Weboberfläche und MQTT-Einstellungen
- WLAN-Updates über SD-Karte

Getestet: JolyWell **JW-BBM005 / B2**, Ingenic T31 / F133-Monitor, Original-Firmware 2.43.1153. Andere Revisionen sind nicht geprüft. Fremder Ton, PTZ, Signalbalken und vollständiger Tuya-Cloud-Aus-Betrieb sind nicht vollständig verfügbar. Die MQTT-Anbindung wurde noch nicht vollständig am Gerät erprobt.

### English

Use up to three additional RTSP cameras on your JolyWell JW-BBM005/B2 monitor. Slot 1 remains the original camera. Installation requires UART access to the camera. Subsequent updates work over the local network with a microSD card.

## Lizenz / License

Der eigene HaLowDeck-Quellcode (einschliesslich v3) steht unter der [MIT-Lizenz](LICENSE). Komponenten Dritter behalten ihre jeweiligen [Lizenzen](Drittlizenzen.txt).
