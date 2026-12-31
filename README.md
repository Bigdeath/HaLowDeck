# HaLowDeck
**Dein Monitor. Deine Kameras. Deine Regeln.**

<img src="docs/images/halowdeck.svg" width="80" alt="HaLowDeck Logo">

HaLowDeck erweitert ein vorhandenes JolyWell/JollyWell JW-BBM005 Babyphone mit dem B2-Monitor (802.11ah Wi-Fi HaLow). Du kannst neben der Originalkamera drei weitere lokale RTSP-Kameras anzeigen und die Einstellungen über die Weboberfläche sowie Home Assistant/MQTT verwalten.

Entwickelt von [Bigdeath](https://github.com/Bigdeath). Der eigene Projektcode steht unter der MIT-Lizenz.

## Aktueller Stand

| Kanal | Version | Installation |
|---|---|---|
| **Beta (aktueller Stand)** | **0.4.0-beta.12 · Build 12** | [Aktuelle Installation](INSTALLATION-BETA.md) · [Basis 8 herunterladen](Downloads/HaLowDeck-Installation-v0.4.0-beta-Basis8.zip) · [Build 12 OTA](Downloads/HaLowDeck-v0.4.0-beta.12.jwu) |
| Ältere reguläre Version | v3 | [v3-Anleitung](INSTALLATION.md) · [v3-Paket](HaLowDeck-Installation-v3.zip) |

**Der aktuelle Beta-Stand entspricht der Testkamera.** Neue Beta-Pakete und Quellcode werden im selben GitHub-Repository veröffentlicht. Es gibt keine getrennte private und öffentliche Softwarelinie. Basis 8 nutzt denselben öffentlichen Projektschlüssel wie die aktuellen Beta-OTA-Pakete; ein älterer v3-Loader benötigt zunächst die neue Basis.

[Beta-Updates und Prüfsummen](UPDATES.md) · [Hardware-Prüfstand](docs/ENTWICKLUNGSSTAND.md) · [Changelog](CHANGELOG.md)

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

## Downloads

| Datei | Zweck |
|---|---|
| [Basis 8 Installationspaket](Downloads/HaLowDeck-Installation-v0.4.0-beta-Basis8.zip) | Grundinstallation aus deinem eigenen Original-App-Abbild; identischer getesteter Basisstand |
| [Beta Build 12](Downloads/HaLowDeck-v0.4.0-beta.12.jwu) | Aktueller signierter Erweiterungsstand für Basis 8 |
| [Beta Build 11](Downloads/HaLowDeck-v0.4.0-beta.11.jwu) · [10](Downloads/HaLowDeck-v0.4.0-beta.10.jwu) · [9](Downloads/HaLowDeck-v0.4.0-beta.9.jwu) | Frühere erprobte Beta-Builds; für ältere Installationen und Nachvollziehbarkeit |
| [SHA256](Downloads/SHA256SUMS.txt) · [Öffentlicher Prüfschlüssel](Downloads/public.der) | Integritätsprüfung |

[Installieren](INSTALLATION-BETA.md) · [Aktualisieren](UPDATES.md) · [Wiederherstellung](WIEDERHERSTELLUNG.md)

![Weboberfläche der veröffentlichten v3 mit Beispieldaten](docs/images/web-desktop.png)

## Testhardware und Kompatibilität

- JolyWell/JollyWell **JW-BBM005 / BBM005**, Kamera mit Ingenic XBurst T31, Monitor B2 mit Allwinner F133.
- Original-Kamerafirmware 2.43.1153; Monitorauflösung 854 × 480 Pixel.
- Das interne HaLow-Funknetz der Originalkamera und des Monitors bleibt erhalten.
- Der native Hauptstream der Testkamera liefert H.265/HEVC 1920 × 1080; der Substream H.264 640 × 360, jeweils 20 FPS. Ton über G.711, 8 kHz, mono.
- Abweichende Platinen und Firmwareversionen sind nicht geprüft.

Die native RTSP-Verbindung benötigt keine Tuya-Anmeldung und keinen zusätzlichen Server für die Medienübertragung. Eine vollständige Sperre sämtlicher Internetverbindungen der Originalfirmware ist noch nicht freigegeben.

[RTSP und Home Assistant](docs/RTSP.md) · [Quellcode für Entwickler](Entwicklung/README.md)

## English

HaLowDeck adds up to three local RTSP cameras to the original JollyWell JW-BBM005/B2 baby monitor. The current beta installer uses base 8 and beta build 12. The 0.4.0 beta adds a native camera RTSP server (1080p H.265 and 640×360 H.264, both with audio), SD-independent updates, optional SSH maintenance, and MQTT stream URL discovery. Use the matching base installer before installing the beta OTA. The historical v3 downloads remain available.

[Development status](docs/ENTWICKLUNGSSTAND.md) · [Changelog](CHANGELOG.md)
