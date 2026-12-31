# Entwicklungsstand 0.4.0-dev · Build 12

Die öffentlich angebotene Version v3 und der aktuelle Entwicklungsstand unterscheiden sich in der Basisarchitektur. Der Entwicklungsquellcode ist zum Nachvollziehen und Weiterentwickeln verfügbar. Er ersetzt **nicht** das kompatible Installationspaket.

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

- [Öffentliche v3-Installation](../INSTALLATION.md) bleibt unverändert.
- [Aktueller Quellcode](../Entwicklung/README.md), einschließlich Testsource und Build-Anweisungen.
- [Changelog](../CHANGELOG.md).
- Ein offizielles neues Installationspaket für 0.4.0 wird separat nach Migrations- und Wiederherstellungstest veröffentlicht.
