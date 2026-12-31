# HaLowDeck
**Dein Monitor. Deine Kameras. Deine Regeln.**

<img src="docs/images/halowdeck.svg" width="80" alt="HaLowDeck Logo">

HaLowDeck erweitert ein vorhandenes JolyWell/JollyWell JW-BBM005 Babyphone mit dem B2-Monitor (802.11ah Wi-Fi HaLow). Du kannst neben der Originalkamera drei weitere lokale RTSP-Kameras anzeigen und die Einstellungen über die Weboberfläche sowie Home Assistant/MQTT verwalten.

Entwickelt von [Bigdeath](https://github.com/Bigdeath). Der eigene Projektcode steht unter der MIT-Lizenz.

## Aktueller Stand

| | Version | Status |
|---|---|---|
| Öffentliche Installationspakete | **v3** | [Download und Anleitung](INSTALLATION.md) |
| Entwicklung | **0.4.0-dev · Build 12** | Auf der Testkamera installiert; [Entwicklungsstand](docs/ENTWICKLUNGSSTAND.md) |
| Nächste öffentliche Version | **0.4.0** | Erst nach vollständiger Installations- und Wiederherstellungsprüfung |

**Wichtig:** Der neue Entwicklungsstand nutzt eine andere fest installierte Basis als v3. Das Build-12-OTA ist kein direktes Update für v3. Es wird nicht als fertiger Endanwender-Download angeboten.

## Funktionen

| Funktion | v3 | 0.4.0-dev |
|---|---:|---:|
| Originalkamera am Babyphone, zusätzliche RTSP-Kameras 2–4 | ✓ | ✓ |
| Vollbild und Vierfach-Split | ✓ | ✓ |
| Lokale Weboberfläche, Hell oder Dunkel, MQTT | ✓ | ✓ |
| Signierte Erweiterungsupdates per WLAN | SD-Karte | interner Speicher |
| Start ohne SD-Karte mit zuletzt übernommener Version | – | ✓ |
| Optionaler unabhängiger SSH-Wartungszugang | – | ✓ |
| Nativer Baby-Kamera-RTSP-Server, Bild und Ton | – | ✓ |
| Full HD und Substream gleichzeitig | – | ✓ |
| GitHub-Versionsabfrage in der Weboberfläche | – | ✓ |
| Vollständiger Cloud-Aus-Schalter | – | in Entwicklung |

## Downloads und Anleitung für v3

| | Anleitung | Download |
|---|---|---|
| Erstinstallation | [Installieren](INSTALLATION.md) | [Installationspaket v3](HaLowDeck-Installation-v3.zip) |
| Aktualisierung | [Update installieren](UPDATES.md) | [Update v3 (.jwu)](HaLowDeck-v3.jwu) |
| Wiederherstellung | [Original wiederherstellen](WIEDERHERSTELLUNG.md) | Eigenes Originalbackup |

[SHA256-Prüfsummen für v3](SHA256SUMS.txt) · [Changelog](CHANGELOG.md)

![Weboberfläche der veröffentlichten v3 mit Beispieldaten](docs/images/web-desktop.png)

[Mobile Ansicht v3](docs/images/web-mobile.png) · [Update-Menü v3](docs/images/web-ota.png)

## Testhardware und Kompatibilität

- JolyWell/JollyWell **JW-BBM005 / BBM005**, Kamera mit Ingenic XBurst T31, Monitor B2 mit Allwinner F133.
- Original-Kamerafirmware 2.43.1153; Monitorauflösung 854 × 480 Pixel.
- Das interne HaLow-Funknetz der Originalkamera und des Monitors bleibt erhalten.
- Der native Hauptstream der Testkamera liefert H.265/HEVC 1920 × 1080; der Substream H.264 640 × 360, jeweils 20 FPS. Ton über G.711, 8 kHz, mono.
- Abweichende Platinen und Firmwareversionen sind nicht geprüft.

Die native RTSP-Verbindung benötigt keine Tuya-Anmeldung und keinen zusätzlichen Server für die Medienübertragung. Eine vollständige Sperre sämtlicher Internetverbindungen der Originalfirmware ist noch nicht freigegeben.

[RTSP und Home Assistant](docs/RTSP.md) · [Quellcode für Entwickler](Entwicklung/README.md)

## English

HaLowDeck adds up to three local RTSP cameras to the original JollyWell JW-BBM005/B2 baby monitor. The current public installer is v3. The 0.4.0 development version adds a native camera RTSP server (1080p H.265 and 640×360 H.264, both with audio), SD-independent updates, optional SSH maintenance, and MQTT stream URL discovery. Further release and migration validation is required. Do not install the new development OTA on a v3 base.

[Development status](docs/ENTWICKLUNGSSTAND.md) · [Changelog](CHANGELOG.md)
