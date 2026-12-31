# Lokaler Stream der Originalkamera

Diese Funktion ist im **Entwicklungsstand 0.4.0-dev ab Build 11** vorhanden. In der aktuell veröffentlichten v3 ist nur die Anzeige zusätzlicher RTSP-Quellen auf dem Monitor vorgesehen.

Aktiviere unter **Baby-Kamera RTSP** den lokalen Server. Die Oberfläche zeigt beide Adressen an. Verwende die WLAN-IP der Kamera.

| Stream | Adresse | Auflösung | Codec |
|---|---|---|---|
| Hauptstream | `rtsp://KAMERA_IP:8554/baby/main` | 1920 × 1080 | H.265 / HEVC |
| Substream | `rtsp://KAMERA_IP:8554/baby/sub` | 640 × 360 | H.264 |
| Standard | `rtsp://KAMERA_IP:8554/baby` | in der Oberfläche auswählbar | abhängig von der Auswahl |

Beide Originalencoder liefern auf der getesteten Kamera 20 FPS. Der Ton kann als G.711 A-Law oder µ-Law übertragen oder deaktiviert werden (8 kHz, mono). Der Dienst kodiert das Video nicht erneut. Bis zu drei lokale RTSP-Clients können gleichzeitig verbunden sein; die verfügbare Leistung hängt von Kamera und Netzwerk ab.

## PC / VLC
In VLC **Medien → Netzwerkstream öffnen** (Strg+N), die RTSP-Adresse einfügen und starten. H.265 ist für Full HD erforderlich. Bei einem inkompatiblen Player den H.264-Substream nutzen. Bei Bedarf kann der Player den Netzwerkpuffer anpassen.

## Home Assistant
MQTT meldet unter dem HaLowDeck-Gerät zwei Sensoren mit den aktuellen Adressen der Originalkamera. MQTT überträgt dabei weder Video noch Ton. Für ein Livebild ist die RTSP-Adresse die eigentliche Quelle. Ein kompatibler RTSP-Player bzw. die native Generic-Camera-Integration kann die Adresse verwenden. Die jeweiligen Browser und Wiedergabewege unterscheiden sich bei H.265- und G.711-Unterstützung; der H.264-Substream ist für kompakte Ansichten und breite Videokompatibilität geeignet.

Die native RTSP-Quelle benötigt keine Tuya-Anmeldung, kein separates Docker und keinen Cloud-Videodienst. Das bedeutet noch nicht, dass die gesamte Originalfirmware keinerlei Internetverbindung aufbaut. Der vollständige Cloud-Aus-Modus ist ein separater Entwicklungspunkt.
