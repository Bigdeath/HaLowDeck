# HaLowDeck – Versionsübersicht

## Version 3 – Entwicklung (noch nicht installiert)

- Neues, eigenständiges HaLowDeck-Branding und Logo. „Dein Monitor. Deine Kameras. Deine Regeln.“
- Autor/Projektlink Bigdeath; keine Behauptung einer offiziellen Herstellerverbindung.
- Desktop-Kamerakarten und ausklappbare Handy-Kameraplätze, Tabs für RTSP, MQTT, Updates, Passwort.
- Hell-/Dunkelumschaltung; nur Darstellungspräferenz wird im Browser gespeichert.
- Anzeige der gespeicherten aktiven Zusatzplätze; echte Versionsanzeige und SD-OTA-Bereitschaft.
- Ungespeicherte Eingaben bleiben beim Tab-/Kartenwechsel erhalten.
- Automatischer Wiederverbindungsbildschirm nach Update oder Rückwechsel; kein erneuter Updateauftrag, keine Passwortspeicherung.
- Lokal mit echtem Web-Backend und Chromium getestet; Desktop und Mobil ohne Überlauf.

## Version 2 – installiert und übernommen, 30.12.2026

- Mit dem eigenen Ed25519-Schlüssel auf dem Besitzer-Server signiert.
- Upload, Signaturprüfung und Übernahme auf der dauerhaft geflashten Kamera vollständig bestätigt.
- Inhalt entspricht dem stabilen Basisstand v1, um die reale Update-Kette isoliert zu prüfen.

## Version 1 – dauerhaft installiert, 30.12.2026

- Originalkamera erhalten, virtuelle Plätze 2–4, konfigurierbare RTSP-Quellen.
- Lokale Webanmeldung mit gesalzenem Passwort-Hash und MQTT-Einstellungen.
- Signierte SD-OTA-Pakete, Trial und Rückkehr; GVFFS-spezifische Synchronisierung, 4-MiB-Freiplatzprüfung und erneute Signaturprüfung.
- Vollständige Sicherung und unabhängig verifizierter UART-Recovery-Weg; App Partition geschrieben und vollständig rückgelesen.
