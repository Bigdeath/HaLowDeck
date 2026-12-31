<!-- HALOWDECK-V3-HINWEIS -->
> **Gilt für die veröffentlichte Version v3.** Der Entwicklungsstand 0.4.0-dev nutzt eine neue Basis und ist nicht direkt mit v3 kompatibel. [Entwicklungsstand und Kompatibilität](docs/ENTWICKLUNGSSTAND.md).

# Original wiederherstellen

Diese Anleitung gilt nur für das in der [Installationsanleitung](INSTALLATION.md) genannte Gerät. Verwende ausschließlich das eigene Originalbackup. Kamera während eines Flashvorgangs nicht ausschalten.

## 1. Original-App wiederherstellen

1. Falls ein Flashvorgang gerade fehlgeschlagen ist, die Kamera eingeschaltet im Wartungsmodus lassen. Andernfalls die Kamera per UART anschließen und den [Wartungsmodus mit Schreibzugriff](INSTALLATION.md#72-wartungsmodus-mit-schreibzugriff) vollständig wie beschrieben starten (460800 Baud, `~ #`).
2. In Windows den entpackten HaLowDeck-Ordner öffnen. In `.halowdeck-private/PC-Transfer` müssen `original-app.bin`, `flashcp` und `checksums.json` vorhanden sein. Verwende die bei der Erstinstallation separat gesicherten Dateien, nicht die eines anderen Geräts.
3. UART-Terminal schließen, Kamera und Adapter eingesteckt lassen. Im HaLowDeck-Ordner eine Eingabeaufforderung öffnen (Explorer-Adressleiste → `cmd` → Enter). **PC (Windows):**

```bat
python installieren.py stage original --port COM4
```

COM4 durch den eigenen Port ersetzen. Auf `PASS` warten; die Original-App liegt jetzt im RAM der Kamera.

4. In derselben Eingabeaufforderung den Wiederherstellungsbefehl ausgeben lassen:

```bat
python installieren.py flash-befehl --original
```

Das Programm prüft die Originaldatei und zeigt eine vollständige Befehlszeile an. Die Zeile ab `grep -q` bis `echo RESTORE_OK` komplett kopieren. Bei `STOP` nicht fortfahren.

5. **UART:** PuTTY mit 460800 Baud öffnen, Enter drücken, bis `~ #` erscheint. Die zuvor kopierte Zeile einfügen und Enter drücken. Es wird nur die App-Partition mit der eigenen Original-App überschrieben. `Erasing`, `Writing`, `Verifying` bis jeweils 100 % abwarten. Die letzte Meldung muss `RESTORE_OK` sein. Andernfalls nicht neu starten.
6. Nach `RESTORE_OK` die Kamera ausschalten, PuTTY bei Bedarf auf 115200 Baud neu öffnen und die Kamera wieder einschalten. Autoboot nicht unterbrechen. Das Originalbild und den Originalton überprüfen.

Die eigene Original-App wird wiederhergestellt; die zusätzlich angelegten HaLowDeck-Einstellungsdateien in der Konfigurationspartition werden dabei nicht gelöscht. Sie werden von der Original-App nicht benötigt. Das vollständige 16-MiB-Kamera-Backup darf nicht auf die einzelne App-Partition geschrieben werden.

## 2. Monitor-Konfiguration wiederherstellen

1. Monitor einschalten und per USB-Datenkabel an den PC anschließen. Im Windows-HaLowDeck-Ordner `adb devices -l` ausführen und die Gerätekennung notieren. `MONITOR_SERIENNUMMER` in den nachfolgenden Befehlen durch diese Kennung ersetzen.
2. Prüfen, dass `.halowdeck-private/monitor-original.conf` die unveränderte eigene Sicherung aus Schritt 4 der Installation ist.
3. Nacheinander in der Windows-Eingabeaufforderung ausführen:

```bat
adb -s MONITOR_SERIENNUMMER push .halowdeck-private/monitor-original.conf /mnt/UDISK/bbscreen.conf
adb -s MONITOR_SERIENNUMMER pull /mnt/UDISK/bbscreen.conf .halowdeck-private/monitor-restore-kontrolle.conf
fc.exe /b .halowdeck-private/monitor-original.conf .halowdeck-private/monitor-restore-kontrolle.conf
```

4. `fc.exe` muss melden, dass keine Unterschiede gefunden wurden. Erst dann Monitor aus- und wieder einschalten. Platz 1, Ton, Nachtbetrieb und Alarme kontrollieren. Die originalen Monitorplätze sind nun wiederhergestellt.

Bewahre die eigenen Sicherungen auch nach erfolgreicher Wiederherstellung auf.
