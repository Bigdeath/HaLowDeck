# Entwicklungsstand 0.4.0-dev · Build 12

Die aktuelle Beta verwendet Basis 8 und die signierte Erweiterung Build 12. Der Basis-Installer erzeugt aus dem eigenen Original-App-Abbild exakt den auf der Testkamera geprüften Flash-Stand. v3 bleibt historisch verfügbar und nutzt einen anderen Loader.

## Auf Hardware bestätigt

| Prüfung | Ergebnis |
|---|---|
| Originalkamera am B2-Monitor | Bild nach Basis- und OTA-Updates weiterhin verfügbar |
| Kaltstart mit und ohne SD | Erfolgreich mit der Basis und bestätigten Erweiterung |
| Unabhängiger SSH-Zugang | Erfolgreich, auch bei Neustart der Weboberfläche |
| WLAN-Basisflash | Gleiches geprüftes Basisabbild vollständig geschrieben und verifiziert, Web und SSH kehrten zurück |
| Internes OTA | Signierte Builds 9, 10, 11 und 12 auf Basis 8 übernommen |
| Full-HD-RTSP | H.265 1920 × 1080, 20 FPS |
| Substream-RTSP | H.264 640 × 360, 20 FPS |
| Drei parallele RTSP-Clients | VLC und zwei FFmpeg-Clients; je 200/200 Bilder in zehn Sekunden |
| Ton | G.711 aus PCM16; danach 250 Pakete/10 s, alle 249 Zeitabstände 40 ms |
| MQTT | Konfigurationseinträge und zwei RTSP-URL-Sensoren der Originalkamera tatsächlich in HA empfangen |
| Vollständiger Cloud-Aus-Betrieb | Noch nicht freigegeben |

Die gemessenen Werte gelten für die getestete Kamera und nicht automatisch für andere Hardwareversionen oder Netzwerke. Ein vollständiger Flash der Basis ohne UART wurde mit identischem Image erfolgreich durchgeführt; dies ist keine Garantie gegen Stromausfall oder Flashdefekte.

## Downloads

- [Aktuelle Beta-Installation](../INSTALLATION-BETA.md) und [Basis-8-Paket](../Downloads/HaLowDeck-Installation-v0.4.0-beta-Basis8.zip).
- [Aktueller Build 12](../Downloads/HaLowDeck-v0.4.0-beta.12.jwu).
- [Aktueller Quellcode](../Entwicklung/README.md), einschließlich Testsource und Build-Anweisungen.
- [Changelog](../CHANGELOG.md).
- Historische v3-Installation bleibt verfügbar. Die neue Beta wird weiter im selben Repository entwickelt.
