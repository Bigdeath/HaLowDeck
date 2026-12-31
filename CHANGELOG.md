# Changelog

## 0.4.0-beta.12 – aktueller Beta-Stand, 31.12.2026

Der hier dokumentierte Stand wurde auf der JW-BBM005-Testkamera mit B2-Monitor erprobt. Basis 8 und die erprobten Beta-Builds 9–12 werden im selben Repository zum Download angeboten. v3 bleibt als historischer Release erhalten. Produktversionen werden künftig semantisch geführt; die im Gerät angezeigte Buildnummer dient ausschließlich der technischen OTA-Reihenfolge.

### Build 12 – Audio und Benutzeroberfläche
- Audio-Zeitstempel aus der tatsächlichen Anzahl der übertragenen Samples abgeleitet, statt von schwankenden Zeitstempeln des Originalprozesses.
- Messung auf der Kamera: vorher Paketabstände von 23 bis 60 ms, danach 250 Tonpakete, alle 249 Abstände genau 40 ms.
- Hörtest ohne beobachtetes Knacken; langfristige Wiedergabetests bleiben Teil der weiteren Abnahme.
- Abgelaufene Sitzung wird direkt im zentralen Anmeldeformular angezeigt. Browser-Test mit ungültiger Sitzung und erneuter Anmeldung bestanden.
- Internes signiertes Update auf der Hardware übernommen; Weboberfläche zeigt Build 12 und aktive RTSP-Dienste.

### Build 11 – Zwei native Kamera-Streams
- Eigener RTSP/TCP-Server mit zwei gleichzeitig erreichbaren Originalencodern:
  - `/baby/main`: 1920 × 1080, H.265/HEVC, 20 FPS.
  - `/baby/sub`: 640 × 360, H.264, 20 FPS.
  - `/baby`: konfigurierbare Standardadresse für bestehende Verbindungen.
- G.711-A-Law/µ-Law aus tatsächlichem PCM16-Monoton (8 kHz), statt Rohdaten als G.711 zu deklarieren.
- Medienpufferzugriff anhand echter Record-Grenzen, stabiler Lesecursor bei konkurrierenden Schreibvorgängen, Einstieg am letzten vollständigen Schlüsselbild.
- Drei gleichzeitige lokale Clients getestet: VLC und zwei FFmpeg-Clients im Home-Assistant-Container. Haupt- und Substream lieferten jeweils 200 von 200 Videobildern in zehn Sekunden und jeweils 156 KiB dekodierten PCM16-Ton.
- Beide URLs in der Oberfläche mit Auflösung und Codec; keine manuelle Codec-/Kanalumstellung erforderlich.
- Zwei neue schreibgeschützte MQTT-Discovery-Sensoren für Kamera 1. Bild und Ton werden per RTSP übertragen, nicht über MQTT.
- Die MQTT-Entitäten wurden in Home Assistant tatsächlich empfangen. Native Kameraeinträge sind optional und noch nicht eingerichtet.

### Build 10 – Übersicht, Bedienung und erster realer RTSP-Nachweis
- Überflüssige Beschreibung entfernt; Projektname HaLowDeck an prominenter Stelle.
- Globale Statuskarte für aktive Baby-Kamera-RTSP-Dienste und den tatsächlichen GitHub-Versionsstatus.
- F5 erhält eine gültige Sitzung im Browser-Tab und den gewählten Menüpunkt.
- Vollbild und Mehrfachansicht mit eindeutigen Pixelangaben, Erklärung der Monitorauflösung 854 × 480 und der Eingangsstromauflösung.
- RTSP-Quellserver werden aus eingegebenen URLs abgeleitet, statt separat als verpflichtende IP-Liste gepflegt zu werden.
- Optionaler LAN-Zugriff für mehrere Clients, bis zu drei gleichzeitige RTSP-Verbindungen insgesamt.
- Korrektur des Lesepuffers anhand der tatsächlichen OEM-Schreibposition; 304 gültige Medienrecords ohne Kopierfehler nachgewiesen.
- Originaler H.264-Substream und H.265-Hauptstream real auf der Kamera dekodiert.

### Build 8/9 – Feste Basis, Wartung und OTA ohne SD-Karte
- Aktive Erweiterungsupdates werden intern gespeichert und nach einem Neustart ohne SD-Karte geladen.
- Komprimierte Ed25519-signierte Pakete; Größenbegrenzung und Prüfung nach dem Kopieren, Testphase mit bewusster Übernahme und Rückfall auf die unveränderliche Basis.
- Unabhängiger, beaufsichtigter Wartungsdienst mit optionalem SSH-Zugang für Benutzer `root` und dem gesetzten Webpasswort. Ist SSH eingeschaltet, bleibt es bis zur manuellen Deaktivierung aktiv.
- Wiederherstellung der Weboberfläche bei beendetem Webprozess; SSH bleibt unabhängig erreichbar.
- Kaltstarts mit und ohne SD-Karte, bestätigtes internes OTA und erneuter vollständiger WLAN-Basisflash derselben Basis mit vollständiger Rückleseprüfung erprobt.
- Automatisierte Kontrolle der Ausführungsrechte im SquashFS-Abbild verhindert einen beim ersten Basiswechsel festgestellten Startfehler.
- Monoton steigende OTA-Buildnummer separat von der Produktversion.
- Name des MQTT-Geräts standardmäßig HaLowDeck, individuell konfigurierbar; vorhandene MQTT-Zugangsdaten und Unique-IDs werden erhalten.
- GitHub-Versionsabfrage durch den Browser, ohne Weitergabe lokaler Sitzungstoken; Installation nur nach bewusster Auswahl.

### Frühere Entwicklungsbuilds 4–7
- Native OEM-Medienpufferanbindung und erster eigener RTSP-Server vorbereitet.
- Ursachen für den Rückfall auf alte Erweiterung nach Neustart analysiert: bisherige SD-Abhängigkeit, begrenzter interner Speicher und fehlerhafte Ausführungsrechte im ersten Basisabbild.
- Wartungszugang über WLAN als Alternative zur wiederholten UART-Arbeit entwickelt.
- Offline- und Hardwaretests dokumentiert; nicht als separate öffentliche Versionen veröffentlicht.

### Weiter offen für den stabilen Release 0.4.0
- Durchgängig cloudloser Kamerabetrieb mit einem abschaltbaren, dauerhaften lokalen Modus.
- Einheitliche interne Pfade und MQTT-Themen ohne historische Bezeichnungen, mit geprüfter Migration bestehender Einstellungen.
- Weitere Hardwareabnahme der Erstinstallation und des Upgrades von v3 auf die neue Basis, komfortabler Speicherwechsel ohne manuelle SSH-Schritte.
- Längere Stabilitäts-, Wiederanlauf- und Netzwerktests sowie klare Home-Assistant-Livekameraanleitung.

## v3 – 30.12.2026, öffentliche Version

- HaLowDeck-Branding und Logo, Weboberfläche für Desktop und Mobil, Hell-/Dunkelumschaltung.
- Vier Kameraplätze mit Originalkamera und drei zusätzlichen RTSP-Quellen; Vollbild und Split.
- Lokale Webanmeldung mit Passwort, MQTT-Einstellungen und konfigurierbare Kameraquellen.
- Signierte WLAN-Updates über SD-Karte, Testaktivierung, Rückfall und Wiederherstellungsanleitung.
- Korrigierter Umgang mit GVFFS beim Übertragen und Ersetzen von OTA-Paketdateien.
- Illustrierte Installationsanleitung und Drittlizenzen.

## v2 – 30.12.2026
- Auf der Testkamera erfolgreich hochgeladene, signierte und übernommene Erweiterung.
- Update-Kette isoliert auf Hardware geprüft.

## v1 – 30.12.2026
- Dauerhaft installierte Erweiterung mit den zusätzlichen Kameraplätzen, lokaler Weboberfläche und MQTT-Konfiguration.
- Erste signierte OTA-Implementierung mit Prüfsummen, Rückfall und SD-Freiplatzprüfung.
- Originalfirmware gesichert und App-Partition nach dem Schreiben vollständig rückgelesen.
