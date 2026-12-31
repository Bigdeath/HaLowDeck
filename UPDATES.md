<!-- HALOWDECK-V3-HINWEIS -->
> **Gilt für die veröffentlichte Version v3.** Der Entwicklungsstand 0.4.0-dev nutzt eine neue Basis und ist nicht direkt mit v3 kompatibel. [Entwicklungsstand und Kompatibilität](docs/ENTWICKLUNGSSTAND.md).

# Updates installieren

Updates lassen sich nach der Erstinstallation direkt über die Weboberfläche der Kamera installieren. Du brauchst keine UART-Verbindung mehr. Eine kompatible microSD-Karte muss in der Kamera stecken und mindestens 4 MiB freien Speicher haben. Während der Aktualisierung die Kamera nicht ausschalten.

1. Das aktuelle fertige [Updatepaket HaLowDeck-v3.jwu herunterladen](HaLowDeck-v3.jwu). Die Datei nicht entpacken oder umbenennen.
2. Im selben Heimnetz die Weboberfläche `http://KAMERA_IP:8765` öffnen. Die IP-Adresse deiner Kamera verwenden und mit deinem HaLowDeck-Web-Passwort anmelden.
3. Den Reiter **Updates** öffnen. Unter **Signiertes Update (.jwu)** auf die Dateiauswahl klicken und die heruntergeladene Datei auswählen. **Prüfen und hochladen** drücken. Auf die erfolgreiche Prüfung warten.
4. **Update starten** drücken. Warten, bis sich die Oberfläche wieder verbindet. Wenn die automatische Wiederverbindung nicht klappt, **Seite neu laden** wählen und erneut anmelden.
5. Originalbild und Ton sowie die Zusatzstreams am Monitor überprüfen. Erst wenn alles funktioniert, **Getestete Version übernehmen** drücken.

<img src="docs/images/web-ota.png" width="850" alt="Update-Menü von HaLowDeck">

## Update funktioniert nicht?

- Prüfe, ob die microSD-Karte erkannt wird, genug Platz frei ist und die Kamera im Heimnetz erreichbar ist.
- Bei abgelehnter Datei diese erneut vom Projekt herunterladen und die Version prüfen. Eine bereits installierte Version kann nicht nochmals als neues Update installiert werden.
- Funktioniert die neue Version nicht, in **Updates** auf **Vorherige Version** drücken, sofern verfügbar. Die bisherige interne Firmware bleibt erhalten.
- Bei Funktionsfehlern [Original wiederherstellen](WIEDERHERSTELLUNG.md).
