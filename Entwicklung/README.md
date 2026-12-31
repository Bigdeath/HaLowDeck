# HaLowDeck – Entwicklung / Beta 0.4.0

Dieser Ordner enthält die weiterentwickelten Quellen, keine Originalfirmware, Gerätekonfigurationen, persönlichen Schlüssel, Hersteller-Zugangsdaten oder vorkompilierten Firmware-Pakete.

- `src/`: nativer RTSP-Server, Leser für den Original-Medienpuffer, Wartungsdienst und Kompatibilitätsschicht.
- `integration/`: bestehende Monitorerweiterung, zusätzliche RTSP-Quellen, MQTT, Weboberfläche, OTA-Zustand und Buildwerkzeuge.
- `tests/`: automatisierte Prüfung von Streaming, Web, MQTT und interner Update-Logik.
- `VERSION` und `BASE_BUILD`: Produkt- und Basiskompatibilität.

## Lokal nachbauen

Zig (getesteter Stand 0.15.2), POSIX-Shell, Python 3, OpenSSL, GCC/Clang, FFmpeg und die SquashFS-Werkzeuge werden je nach Aufgabe benötigt. Für den zur Originalfirmware kompatiblen Slot-Runtime-Build brauchst du das **eigene** extrahierte Root-Dateisystem der Zielkamera. Die Herstellerbibliotheken werden nicht mitgeliefert.

```sh
OEM_ROOTFS=/pfad/zum/eigenen/rootfs ZIG=zig sh build-next.sh
```

Der Build erzeugt eigene Erweiterungsprogramme unter `build/ota-bin`. Er greift nie auf eine laufende Kamera zu. Für ein offline erzeugbares Basis-Prüfimage benötigst du zusätzlich ein lokal gebautes, kompatibles Dropbear-Multi-Binary (xz-komprimiert, `DROPBEAR_RESOURCE`); siehe Upstream-Pin, Patch und Lizenz in `integration/third_party/dropbear/`. Das eigene Original-App-Abbild bleibt lokal. `integration/firmware-build/build_candidate.py --help` beschreibt die Offline-Erzeugung.

## Tests ohne Kamera

```sh
sh tests/run-host-tests.sh
```

Die Medien-Tests benutzen ausschließlich Testbild und künstlichen Ton; sie greifen auf keine echte Kamera zu. Der reale Browser-Test in `tests/test_full_ui.js` kann mit Playwright und Chromium aus `integration/` gestartet werden.

## Eigene Updates

Die Werkzeuge signieren lokal mit einem selbst verwalteten Ed25519-Schlüssel. Private Schlüssel gehören nie ins Repository. Eine Kamera akzeptiert nur Updates mit dem zu ihrer installierten Basis passenden Prüfschlüssel. Die aktuelle öffentliche v3-Basis ist nicht mit der Entwicklungsbasis 8 kompatibel; ein Wechsel muss gesondert geplant und geprüft werden.

Die Versionsnummer ist unabhängig von der monoton steigenden OTA-Buildnummer. `prepare_release.py --help` beschreibt die Veröffentlichung eines geprüften, vollständigen semantischen Release-Pakets. Der aktuelle Beta-Stand ist [öffentlich verfügbar](../README.md); die Veröffentlichung und weitere Entwicklung erfolgen in diesem einen Repository.

[Changelog](../CHANGELOG.md) · [Hardware-Prüfstand](../docs/ENTWICKLUNGSSTAND.md) · [RTSP](../docs/RTSP.md)

Eigener Projektcode: MIT, Copyright © 2026 Bigdeath. Drittkomponenten behalten ihre eigenen Lizenzen; siehe Drittlizenzen und die Lizenzdateien im jeweiligen Drittanbieter-Ordner.
