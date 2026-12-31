# Updates installieren

## Aktuelle Beta (feste Basis 8)

[Build 12](Downloads/HaLowDeck-v0.4.0-beta.12.jwu) ist der aktuelle Stand. Die früheren erprobten Beta-Pakete [9](Downloads/HaLowDeck-v0.4.0-beta.9.jwu), [10](Downloads/HaLowDeck-v0.4.0-beta.10.jwu) und [11](Downloads/HaLowDeck-v0.4.0-beta.11.jwu) sind ebenfalls verfügbar. Alte Builds unterhalb der bereits übernommenen technischen Buildnummer werden nicht erneut als OTA angenommen.

1. Das zum Gerät passende .jwu-Paket herunterladen. [SHA256](Downloads/SHA256SUMS.txt) bei Bedarf kontrollieren.
2. Weboberfläche der Kamera öffnen: http://KAMERA_IP:8765.
3. **Updates** auswählen, Datei auswählen, **Prüfen und hochladen** anklicken. Die Kamera prüft die Ed25519-Signatur mit dem öffentlich hinterlegten Projektprüfschlüssel.
4. **Update starten** drücken. Die Erweiterung startet neu; das Originalbild bleibt unabhängig. Nach der Wiederverbindung gegebenenfalls neu anmelden.
5. Bild, Ton und Originalmonitor prüfen und die Testversion über den grünen Knopf übernehmen.
6. Wenn die neue Version nicht übernommen wird, verwendet die Kamera den vorgesehenen Rückfallstand.

Eine SD-Karte wird bei Basis 8 nicht für den Betrieb oder normale Erweiterungsupdates benötigt.

### Wenig interner Speicher bei frühen Beta-Builds

Falls neben dem aktiven Erweiterungspaket nicht ausreichend Platz für ein weiteres Paket vorhanden ist, bleibt die feste Basis als Rückfallstand verfügbar. Auf den bisher getesteten Beta-Builds wird zuerst das neue Paket hochgeladen und signaturgeprüft, dann der Speicherwechsel über den Wartungszugang kontrolliert durchgeführt. Ein bequemer automatischer Wechsel aus der Weboberfläche wird in den nächsten Beta-Builds ergänzt. Ohne verfügbare und geprüfte Basis keine Paketdateien von Hand löschen.

### GitHub-Kanal

Das aktuelle Beta-Paket steht im selben Repository wie der Quellcode. Die Weboberfläche wird für die direkte Beta-Abfrage und den direkten Download aus GitHub ergänzt. Die bisherigen Beta-Builds besitzen eine Versionsprüfung für reguläre GitHub-Releases; das Beta-Update kann bis zur Umstellung manuell aus diesem Repository geladen werden.

## Historische v3

Das [v3-Paket](HaLowDeck-v3.jwu) funktioniert nur mit der bisherigen v3-Basis und einer beschreibbaren SD-Karte. Es wird nicht automatisch in die Beta-Basis umgewandelt. Für v3 gelten die [v3-Installationsanleitung](INSTALLATION.md) und die dort dokumentierte Rückfallprozedur.
