<!-- HALOWDECK-V3-HINWEIS -->
> **Gilt für die veröffentlichte Version v3.** Der Entwicklungsstand 0.4.0-dev nutzt eine neue Basis und ist nicht direkt mit v3 kompatibel. [Entwicklungsstand und Kompatibilität](docs/ENTWICKLUNGSSTAND.md).

# Installation

**Kompatibel:** JolyWell JW-BBM005 / B2, Ingenic T31, Allwinner F133-Monitor, Original-Firmware 2.43.1153. Andere Revisionen wurden nicht geprüft.

Die Anleitung führt von der unveränderten Kamera bis zum ersten zusätzlichen Livebild. Der Monitor behält seine Originalsoftware.

## 1. Voraussetzungen und Programme einrichten

| Benötigt | Zweck |
|---|---|
| 3,3-V-USB-UART-Adapter, Kabel, Lötkolben, Multimeter | Anschluss an die Kamera |
| USB-Datenkabel | Anschluss des Monitors |
| [Installationspaket herunterladen](HaLowDeck-Installation-v3.zip) | HaLowDeck |
| Serielles Terminal (z. B. PuTTY, Tera Term oder MobaXterm) | Kamerakonsole |
| [Python 3.10+](https://www.python.org/downloads/) und [ADB](https://developer.android.com/tools/releases/platform-tools) | PC |
| Linux-System mit Python und squashfs-tools | Flashdatei erstellen |
| microSD-Karte | Updates über WLAN |

### 1.1 Windows-PC vorbereiten

1. Das Installationspaket herunterladen. Rechtsklick auf die ZIP-Datei → **Alle extrahieren**. Der entpackte Ordner muss `installieren.py` und `tools` enthalten. Der Ordnername und Speicherort sind frei wählbar.
2. Python installieren. Beim Installieren **Add python.exe to PATH** aktivieren. Falls Python bereits installiert ist, kann dieser Schritt entfallen.
3. ADB (Android SDK Platform-Tools) herunterladen, entpacken und den Ordner `platform-tools` öffnen. Füge diesen Ordner zur Windows-Umgebungsvariable `Path` hinzu: Startmenü → „Umgebungsvariablen“ → **Umgebungsvariablen** → Benutzervariable **Path** → **Neu** → den vollständigen Pfad zum Ordner einfügen. Bestätigen.
4. Installiere ein serielles Terminal deiner Wahl. Die Anleitung verwendet PuTTY als Beispiel: [PuTTY herunterladen](https://www.chiark.greenend.org.uk/~sgtatham/putty/latest.html). Tera Term oder MobaXterm funktionieren ebenfalls.
5. Öffne den entpackten HaLowDeck-Ordner im Explorer. Klicke in die Adressleiste, tippe `cmd` ein und drücke Enter. So startet die Windows-Eingabeaufforderung direkt im richtigen Ordner. Prüfe:

```bat
python --version
adb version
dir installieren.py
```

Python muss mindestens 3.10 anzeigen, ADB seine Versionsinformationen und `dir` die Datei `installieren.py`. Bei „Befehl nicht gefunden“ die Installation bzw. den Path prüfen und die Eingabeaufforderung neu öffnen.

### 1.2 UART-Adapter und Monitor vorbereiten

1. Den USB-UART-Adapter am PC anschließen. Rechtsklick auf Start → **Geräte-Manager** → **Anschlüsse (COM & LPT)**. Den neuen COM-Port notieren, beispielsweise `COM4`. Fehlt er oder wird ein gelbes Warnzeichen angezeigt, installiere den Treiber des Adapterherstellers (passend zum verbauten USB-UART-Chip).
2. Kamera mit dem Monitor koppeln und über die Original-App mit dem eigenen WLAN verbinden. Das Originalbild und der Originalton auf Platz 1 müssen funktionieren. Plätze 2–4 müssen frei sein.
3. Einen Linux-Rechner bereithalten (z. B. Debian/Ubuntu, auch als VM oder WSL möglich). Er wird nur für die Vorbereitung der eigenen Flashdatei benötigt; er muss nicht dauerhaft laufen.

**Wo gebe ich welchen Befehl ein?**

- **PC (Windows):** die oben geöffnete Eingabeaufforderung im HaLowDeck-Ordner. `COM4` in den Befehlen immer durch deinen eigenen COM-Port ersetzen.
- **UART:** das serielle Terminal mit der Kamera. Befehle erst nach dem angegebenen Prompt eingeben. Bei mehreren Zeilen jede einzeln mit Enter bestätigen und das Ergebnis abwarten.
- **Linux:** Terminal auf dem Linux-Rechner, im dort entpackten HaLowDeck-Ordner.

Die Konsole und das Übertragungsprogramm können nicht gleichzeitig denselben COM-Port benutzen. Wenn die Anleitung „UART trennen“ sagt, schließe nur die Terminalverbindung, nicht den USB-Adapter und nicht den Strom der Kamera.

## 2. Kamera öffnen und UART anschließen

1. Netzteil der Kamera abziehen. Das Gehäuse vorsichtig an der Gehäusenaht mit geeignetem Kunststoffwerkzeug öffnen. Nicht mit Gewalt an den Leitungen ziehen.
2. Die Platine mit der Kameralinse suchen. Die folgende Übersicht zeigt die geöffnete Kamera; es gibt zwei unterschiedliche UART-Anschlüsse.

<img src="docs/images/camera-enclosure.png" width="430" alt="Geöffnete Kamera">

### Falsch: UART auf der HaLow-Platine (GV-TX900M-FB)

<img src="docs/images/uart-wrong-halow.png" width="480" alt="Falscher Anschluss an der HaLow-Platine">

Diese UART-Schnittstelle nicht verwenden.

### Richtig: UART auf der Platine mit der Kameralinse

<img src="docs/images/uart-correct-camera.png" width="480" alt="Korrekt angelötete UART-Leitungen">

<img src="docs/images/camera-uart-pinout.png" width="820" alt="Beschriftung VCC, TXD, RXD, GND">

| Kamera | USB-UART-Adapter |
|---|---|
| GND | GND |
| TXD | RXD |
| RXD | TXD |
| VCC | Nicht verbinden |

3. Bei ausgeschalteter Kamera die drei Leitungen GND, TXD und RXD anlöten und wie in der Tabelle mit dem Adapter verbinden. **VCC bleibt frei.** Vergewissere dich mit dem Multimeter und anhand der Adapterdokumentation, dass die UART-Logik 3,3 V verwendet, nicht 5 V oder RS-232. Kabelfarben können abweichen.
4. USB-UART-Adapter am PC einstecken. In PuTTY **Connection type: Serial** auswählen, unter **Serial line** den eigenen COM-Port eintragen, **Speed: 115200**. Unter **Connection → Serial** Data bits 8, Stop bits 1, Parity None, Flow control None wählen. **Open** klicken.
5. Kamera über ihr normales Netzteil mit Strom versorgen. Im Konsolenfenster müssen Startmeldungen mit Ingenic T31 und U-Boot erscheinen. Bei leerem Fenster COM-Port und GND prüfen; bei unleserlichen Zeichen die Baudrate. Wenn nur Ausgabe sichtbar ist, aber Eingaben nicht funktionieren, TXD/RXD prüfen. Nicht fortfahren, wenn die Hardware abweicht.

## 3. Kamera-Firmware sichern

### 3.1 Wartungsmodus starten

**UART (115200 Baud):** Kamera stromlos machen, die serielle Verbindung geöffnet lassen und wieder einschalten. Sobald der Autoboot-Countdown erscheint, Enter drücken. Bei der Passwortabfrage `gvqrs*&` eingeben und Enter drücken. Es muss der Prompt `isvp_t31#` erscheinen.

Das Passwort ist für das Referenzgerät bestätigt und auch in der [Thingino-Dokumentation](https://github.com/themactep/thingino-firmware/wiki/Camera:-Galayou-G2#stock-firmware-password) öffentlich beschrieben. Bei abweichender Firmware kann der Zugang anders sein.

```sh
setenv bootargs console=ttyS1,460800n8 mem=41296K@0x0 rmem=24240K@0x2854000 init=/bin/sh rootfstype=squashfs root=/dev/mtdblock2 ro mtdparts=jz_sfc:256k(uboot)ro,1792k(kernel)ro,960k(rootfs)ro,5952k(app)ro,384k(config)ro,7040k(music)ro
sf probe
sf read 0x80600000 0x40000 0x1C0000
bootm 0x80600000
```

Die vier Befehle ändern keine dauerhaft gespeicherten Boot-Einstellungen und starten Linux nur für diese Sitzung. Kein `saveenv` ausführen. Nach `bootm` ändert sich die Baudrate. Schließe das PuTTY-Fenster und verbinde erneut mit demselben COM-Port, diesmal mit **460800 Baud**, weiterhin 8N1 ohne Flusssteuerung. Enter drücken, bis der Shell-Prompt `~ #` erscheint.

**UART:**

```sh
mount -t proc proc /proc; mount -t sysfs sysfs /sys; mount -t tmpfs -o mode=1777 tmpfs /tmp; cat /proc/mtd; for f in /sys/class/mtd/mtd[0-5]/flags; do echo "$f"; cat "$f"; done
```

Erwartete Partitionen:

```text
mtd0: 00040000 00008000 "uboot"
mtd1: 001c0000 00008000 "kernel"
mtd2: 000f0000 00008000 "rootfs"
mtd3: 005d0000 00008000 "app"
mtd4: 00060000 00008000 "config"
mtd5: 006e0000 00008000 "music"
```

Unterhalb der Partitionstabelle erscheinen zusätzlich sechs Flags. Alle sechs müssen `0x800` sein (Flash schreibgeschützt). Bei abweichenden Namen, Größen oder Flags stoppen und die Befehle aus 3.1 prüfen. Nicht mit dem Flashen beginnen.

### 3.2 Backup auslesen

PuTTY schließen; Kamera und USB-Adapter eingeschaltet und verbunden lassen.

**PC (Windows):** in der Eingabeaufforderung aus Schritt 1.1:

```text
python installieren.py backup --port COM4
```

COM4 durch eigenen Anschluss ersetzen. Es werden zwei vollständige, unabhängige Kopien gelesen. Das kann einige Minuten pro Kopie dauern. Erst bei `PASS: zwei 16-MiB-Dateien stimmen bytegenau überein.` ist das Backup fertig.

Der Ordner `.halowdeck-private` befindet sich direkt neben `installieren.py`. Öffne ihn im Explorer und überprüfe, dass `camera-a.bin` und `camera-b.bin` jeweils 16.777.216 Byte groß sind. Beide auf einem anderen Datenträger sichern und den Ordner nicht veröffentlichen; er enthält persönliche Geräteeinstellungen.

Bei „Access denied“ PuTTY schließen. Bei Timeout UART wieder öffnen, 460800 Baud und `~ #` prüfen. Bei abgebrochenem oder abweichendem Backup die unvollständigen Dateien in einen separaten Ordner verschieben und zwei neue Kopien erstellen, nicht eine Datei duplizieren.

## 4. Monitor sichern

Monitor eingeschaltet lassen und per USB-Datenkabel mit dem PC verbinden (kein reines Ladekabel). Die Kamera bleibt separat versorgt.

**PC (Windows):** zuerst den Monitor identifizieren:

```text
adb devices -l
```

Unterhalb von `List of devices attached` steht eine Gerätekennung mit dem Status `device`. Notiere diese Kennung. Stecken mehrere Android-Geräte am PC, trenne sie kurzzeitig, damit eindeutig nur der Monitor angezeigt wird. Verwende in allen folgenden ADB-Befehlen diese Kennung anstelle von `MONITOR_SERIENNUMMER`.

Jetzt die Original-Konfiguration sichern:

```bat
adb -s MONITOR_SERIENNUMMER pull /mnt/UDISK/bbscreen.conf .halowdeck-private/monitor-original.conf
```

ADB meldet, dass eine Datei übertragen wurde. Kontrolliere im Ordner `.halowdeck-private`, dass `monitor-original.conf` vorhanden und nicht leer ist. Diese Datei zusammen mit den Kamera-Backups separat aufbewahren. Nicht mit einem Texteditor verändern.

Falls die Liste leer bleibt: Monitor einschalten, Datenkabel und USB-Verbindung prüfen, ADB-Treiber kontrollieren. Bei `unauthorized` eine eventuell angezeigte USB-Debugging-Abfrage am Monitor bestätigen. Wird die Datei nicht gefunden, nicht fortfahren; die Anleitung gilt für das geprüfte Modell.

### Optional: zusätzlich gesamtes Monitor-ROM sichern

Für HaLowDeck reicht die gesicherte Monitor-Konfiguration aus, weil kein Monitor-ROM geflasht wird. Wer zusätzlich ein vollständiges Monitorbackup möchte: [XFEL](https://github.com/xboot/xfel/releases) herunterladen, das Windows-Archiv entpacken, `xfel.exe` in den HaLowDeck-Ordner kopieren. [Zadig](https://zadig.akeo.ie/) bei Bedarf herunterladen. In der Windows-Eingabeaufforderung:

```text
adb -s MONITOR_SERIENNUMMER reboot efex
```

Nur für das FEL-Gerät mit der Hardware-ID `USB\VID_1F3A&PID_EFE8`: falls der Treiber fehlt, in Zadig **Options > List All Devices**, das betreffende Gerät auswählen und **WinUSB** installieren. Nicht den normalen ADB-Treiber ersetzen.

```text
xfel version
xfel spinor
```

Erwartet: Allwinner D1/F133, Chipkennung 0x00185900, NOR 16.777.216 Byte.

```text
xfel spinor read 0x0 0x1000000 .halowdeck-private/monitor-a.bin
xfel spinor read 0x0 0x1000000 .halowdeck-private/monitor-b.bin
fc.exe /b .halowdeck-private/monitor-a.bin .halowdeck-private/monitor-b.bin
```

`fc.exe` muss melden, dass keine Unterschiede gefunden wurden. Danach beide 16-MiB-Dateien separat aufbewahren. Monitor aus- und wieder einschalten, ggf. den USB-Stecker trennen und wieder verbinden. Mit `adb devices -l` sicherstellen, dass der Monitor wieder normal erreichbar ist. **Monitor-ROM nicht flashen.**

## 5. Flashdatei vorbereiten

### 5.1 Linux vorbereiten

**Wenn du ausschließlich einen Windows-PC hast:** Unter Windows 10 ab Version 2004 oder Windows 11 lässt sich Ubuntu über WSL verwenden. Im Startmenü `cmd` suchen, mit Rechtsklick **Als Administrator ausführen** und folgenden Befehl eingeben:

```bat
wsl --install -d Ubuntu
```

Windows nach Aufforderung neu starten. Ubuntu im Startmenü öffnen und beim ersten Start einen Linux-Benutzernamen und ein Linux-Passwort anlegen. Bei Installationsfehlern siehe [Microsofts WSL-Anleitung](https://learn.microsoft.com/de-de/windows/wsl/install). WSL wird nur für die Flashdatei benötigt; USB/UART und ADB bleiben auf Windows.

**Dateien in WSL kopieren:** Im Ubuntu-Terminal `cd ~` und danach `explorer.exe .` eingeben. Im geöffneten Explorer-Fenster den HaLowDeck-Ordner vom Windows-PC mitsamt `.halowdeck-private` hineinkopieren. In Ubuntu mit `cd ~/ORDNERNAME` in den kopierten Ordner wechseln (`ORDNERNAME` ersetzen). Weiter mit der Paketinstallation und Schritt 5.2; die beiden Originaldateien sind durch das Kopieren bereits vorhanden. Für den Rücktransfer nach der Vorbereitung im Ubuntu-Terminal `explorer.exe .` erneut ausführen und `PC-Transfer` in den Windows-Ordner kopieren.

**Alle Linux-Systeme (auch Ubuntu in WSL):**

Ein Linux-Terminal öffnen (Debian/Ubuntu als Beispiel). Falls du als normaler Benutzer angemeldet bist, führe folgende Befehle aus; das System kann nach deinem Linux-Passwort fragen:

```sh
sudo apt update
sudo apt install python3 squashfs-tools
```

### 5.2 Dateien kopieren und vorbereiten

1. Das gleiche HaLowDeck-Installations-ZIP auf dem Linux-System entpacken. Im Terminal mit `cd` in den entpackten Ordner wechseln, z. B. `cd ~/Downloads/HaLowDeck`. Der Pfad muss zu deinem Ordner passen.
2. Mit `ls` prüfen, dass `installieren.py` vorhanden ist. Dann `mkdir -p .halowdeck-private` ausführen.
3. Vom Windows-PC die beiden unveränderten Dateien `camera-a.bin` und `camera-b.bin` in diesen Ordner übertragen (z. B. per USB-Datenträger, Netzwerkfreigabe oder SFTP). In einem Linux-Dateimanager blendet Strg+H versteckte Ordner ein. Prüfe mit `ls -l .halowdeck-private`, dass beide Dateien dort liegen.
4. Folgenden Befehl im HaLowDeck-Ordner auf Linux ausführen:

```sh
python3 installieren.py prepare
```

Das Programm prüft zuerst die beiden Originaldateien und die unterstützte Firmware. Anschließend fragt es nach:

- `Local web password`: ein eigenes Passwort (mindestens acht Zeichen). Eingeben, Enter drücken, bei `Repeat password` wiederholen. Bei der Eingabe werden keine Zeichen angezeigt.
- `Six-digit LDT PIN`: sechsstelliger PIN für die zusätzlichen virtuellen Kameras. Beim geprüften Gerät wurde `666666` verwendet. Das ist nicht das Web-Kennwort oder dein WLAN-Passwort.

Die Vorbereitung endet mit `PASS: zwei identische private App-Images`. Erst dann weitergehen.

| Ausgabe | Was damit tun? |
|---|---|
| `.halowdeck-private/PC-Transfer/` | Den ganzen Ordner `PC-Transfer` vom Linux-System in `.halowdeck-private` im Windows-Installationsordner kopieren. Danach müssen dort auch `checksums.json`, `original-app.bin`, `candidate-app.bin` und der Unterordner `provision` vorhanden sein. Den ganzen Ordner zusätzlich privat sichern; du brauchst ihn für eine Wiederherstellung. |
| `.halowdeck-private/backup/` | Original-Firmware aufbewahren. |

Bei abweichender Original-Firmware stoppt das Programm. Keine fremden Abbilder verwenden. Bei einer fehlgeschlagenen Vorbereitung die bereits erzeugten Unterordner auf Linux separat sichern/umbenennen und nur mit den zwei Original-Backups neu beginnen. Keine privaten Dateien ins GitHub-Projekt hochladen.

## 6. Monitorplätze hinzufügen

**PC (Windows):** Monitor eingeschaltet, über USB angeschlossen und im normalen ADB-Modus. Führe erst `adb devices -l` aus und kontrolliere die Kennung. Anschließend erstelle die neue Konfigurationsdatei:

```text
python tools/monitor_slots.py --original .halowdeck-private/monitor-original.conf --identities .halowdeck-private/PC-Transfer/provision/slot-identities --output .halowdeck-private/monitor-neu.conf
```

Es muss die Meldung erscheinen, dass Platz 1 unverändert blieb und die leeren Plätze 2–4 ergänzt wurden. Bei belegten Plätzen oder fehlender Kopplung stoppt das Programm. Nicht manuell überschreiben.

Jetzt die Datei übertragen und zur Kontrolle erneut auslesen:

```text
adb -s MONITOR_SERIENNUMMER push .halowdeck-private/monitor-neu.conf /mnt/UDISK/bbscreen.conf
adb -s MONITOR_SERIENNUMMER pull /mnt/UDISK/bbscreen.conf .halowdeck-private/monitor-kontrolle.conf
fc.exe /b .halowdeck-private/monitor-neu.conf .halowdeck-private/monitor-kontrolle.conf
```

`fc.exe` muss keine Unterschiede melden. Bei Abweichung die Originaldatei nach [Wiederherstellung](WIEDERHERSTELLUNG.md#2-monitor-konfiguration-wiederherstellen) zurückspielen. Bei Übereinstimmung den Monitor aus- und wieder einschalten. Platz 1 muss weiterhin das Originalbild und den Originalton zeigen; zusätzliche Plätze zeigen erst nach der Einrichtung ein Bild.

## 7. Kamera flashen

### 7.1 Original-App bereitstellen

Die Kamera muss sich wieder im schreibgeschützten [Wartungsmodus aus Schritt 3.1](#31-wartungsmodus-starten) befinden (460800 Baud, `~ #`, sechs schreibgeschützte Partitionen). Falls sie inzwischen neu gestartet wurde, Schritt 3.1 vollständig durchführen. UART-Terminal schließen, Kamera nicht ausschalten.

**PC (Windows):**

    python installieren.py stage original --port COM4

PASS abwarten. **UART** wieder öffnen:

    /tmp/halowdeck-flashcp --help

Das Flashwerkzeug muss seine Hilfe anzeigen. Falls nicht: nicht flashen. Das Original auf dem PC aufbewahren. Hier wurde die Wiederherstellung vorbereitet und noch nichts dauerhaft geschrieben. Der nächste Neustart löscht die in RAM übertragenen Dateien.

### 7.2 Wartungsmodus mit Schreibzugriff

Kamera neu starten, UART auf 115200 Baud öffnen, Autoboot unterbrechen. Bei der Abfrage das U-Boot-Passwort `gvqrs*&` eingeben. Am Prompt `isvp_t31#` die folgenden Befehle eingeben (kein saveenv).

    setenv bootargs console=ttyS1,460800n8 mem=41296K@0x0 rmem=24240K@0x2854000 init=/bin/sh rootfstype=squashfs root=/dev/mtdblock2 ro mtdparts=jz_sfc:256k(uboot)ro,1792k(kernel)ro,960k(rootfs)ro,5952k(app),384k(config),7040k(music)ro
    sf probe
    sf read 0x80600000 0x40000 0x1C0000
    bootm 0x80600000

Nach `bootm` die Sitzung schließen und mit 460800 Baud neu öffnen. Enter drücken, bis `~ #` erscheint. In der isolierten **seriellen Kamera-Shell (UART):**

    mount -t proc proc /proc
    mount -t sysfs sysfs /sys
    mount -t tmpfs -o mode=1777 tmpfs /tmp
    cat /proc/mtd
    for f in /sys/class/mtd/mtd[0-5]/flags; do echo "$f"; cat "$f"; done

Erwartet: die gleiche Partitionstabelle wie in 3.1; `0x800` für mtd0, mtd1, mtd2 und mtd5; `0xc00` nur für mtd3 und mtd4. Prüfe zusätzlich mit `cat /proc/mounts`, dass `/app` nicht eingebunden ist. Bei Abweichung stoppen. Nur diese beiden Partitionen dürfen schreibbar sein.

Serielle Terminalverbindung trennen, Kamera eingeschaltet lassen. **PC-Terminal (Windows):**

    python installieren.py stage candidate --port COM4

COM4 ersetzen. Warten, bis `PASS: App-Image vollstaendig und SHA256 auf Kamera validiert. Kein Flash beschrieben.` angezeigt wird. Bei einem Fehler den UART-Modus und die kopierten Dateien prüfen; noch nicht flashen.

### 7.3 Einstellungen übertragen

**PC (Windows):**

    python installieren.py config --port COM4

Auf `PASS: owner provisioning files staged in RAM only; no flash written.` warten.

**UART** mit 460800 Baud öffnen. Enter drücken, bis `~ #` erscheint. Zuerst eine Sicherheitskopie der Konfigurationspartition im RAM erstellen:

    mknod /tmp/halowdeck-config-ro c 90 9
    cat /tmp/halowdeck-config-ro > /tmp/halowdeck-config-before.bin
    stat -c %s /tmp/halowdeck-config-before.bin

Die letzte Ausgabe muss exakt `393216` lauten. Erst dann die Konfigurationspartition einbinden und die drei persönlichen HaLowDeck-Einstellungsdateien kopieren:

    mknod /tmp/halowdeck-config b 31 4
    mount -t jffs2 -o rw,sync /tmp/halowdeck-config /conf
    [ ! -e /conf/jollywell ] && mkdir /conf/jollywell && chmod 700 /conf/jollywell && cp /tmp/halowdeck-provision/settings /tmp/halowdeck-provision/web-auth /tmp/halowdeck-provision/slot-identities /conf/jollywell/ && chmod 600 /conf/jollywell/settings /conf/jollywell/web-auth /conf/jollywell/slot-identities && sync && md5sum /tmp/halowdeck-provision/settings /conf/jollywell/settings /tmp/halowdeck-provision/web-auth /conf/jollywell/web-auth /tmp/halowdeck-provision/slot-identities /conf/jollywell/slot-identities && umount /conf && echo CONFIG_OK

Erwartet: sechs MD5-Zeilen, wobei jeweils die beiden zu einer Datei gehörenden Werte gleich sind; ganz am Ende `CONFIG_OK`. Falls `/conf/jollywell` bereits existiert oder `CONFIG_OK` fehlt, nicht überschreiben und nicht mit dem nächsten Schritt fortfahren. Die Originalkonfiguration ist weiterhin in deinen vollständigen Kamera-Backups enthalten.

### 7.4 App-Partition flashen

Jetzt wird die Kamera-Firmware tatsächlich geschrieben. Nur die App-Partition `mtd3` wird geflasht. Kamera während des gesamten Vorgangs nicht ausschalten.

**PC (Windows):** Öffne die Eingabeaufforderung im HaLowDeck-Ordner. PuTTY darf dabei geöffnet bleiben, da der folgende Befehl keinen COM-Port verwendet:

```bat
python installieren.py flash-befehl
```

Das Programm prüft die vorbereiteten Dateien und gibt eine lange Befehlszeile mit den richtigen Prüfsummen für deine Kamera aus. Es wird noch nichts geflasht. Bei `STOP` nicht fortfahren. Markiere und kopiere die gesamte ausgegebene Zeile (ab `grep -q` bis `echo FLASH_OK`). Nicht den Python-Befehl kopieren.

**UART (460800 Baud):** Wechsle zu PuTTY. Füge die kopierte Zeile am Prompt `~ #` ein (Rechtsklick in PuTTY) und drücke Enter. Die Zeile prüft nochmals die Partition, die Prüfsumme der aktuellen und der neuen App sowie ob die App ausgehängt ist. Erst wenn alles stimmt, führt sie den Flashvorgang aus.

Währenddessen werden `Erasing`, `Writing` und `Verifying` bis jeweils 100 % angezeigt. Die letzte Meldung muss exakt `FLASH_OK` sein. Erst nach dieser Meldung ist der Schreibvorgang abgeschlossen. Bei einem Fehler oder fehlender Erfolgsmeldung nicht neu starten und [Wiederherstellung](WIEDERHERSTELLUNG.md) verwenden.

## 8. HaLowDeck einrichten

### 8.1 Kamera normal starten

1. Nach `FLASH_OK` die Kamera ausschalten. PuTTY schließen und für eine letzte Kontrolle mit 115200 Baud erneut öffnen. Kamera einschalten; die Bootsequenz nicht mehr unterbrechen.
2. Warten, bis Platz 1 wieder Originalbild und Originalton liefert. Erst danach weitergehen.
3. Kamera-IP im Router suchen (z. B. FRITZ!Box: `fritz.box` → **Heimnetz → Netzwerk**, Kamera in der Geräteliste auswählen). Auf einem PC oder Smartphone im selben WLAN die Adresse `http://KAMERA_IP:8765` öffnen, dabei `KAMERA_IP` durch die gefundene IP-Adresse ersetzen, z. B. `http://192.168.1.50:8765`.
4. Mit dem in Schritt 5 gewählten Web-Passwort anmelden. Nicht das UART-, WLAN- oder Tuya-Passwort. Bei Nichterreichbarkeit Kamera-IP, WLAN, Port 8765 und die normale Kamera-Funktion prüfen. Nicht ins Internet freigeben; die lokale HTTP-Verbindung ist unverschlüsselt.

<img src="docs/images/web-desktop.png" width="850" alt="HaLowDeck Weboberfläche">

### 8.2 Zusätzliche Kamera einrichten

Du brauchst die RTSP-Adresse eines bereits im Heimnetz verfügbaren Kamerastreams, z. B. von einem vorhandenen go2rtc-Server. Beginne mit nur einer Zusatzkamera.

1. **RTSP-Quellen** öffnen. Unter **Server 1** die lokale IP-Adresse und den Port des Stream-Servers eintragen, z. B. `192.168.1.20:8554`, und **Speichern** drücken. Das ist die Adresse des Stream-Servers, nicht die Adresse der Baby-Kamera.
2. **Kameraplätze** öffnen und Platz 2 auswählen. Mobil zunächst **Bearbeiten** drücken.
3. Unter **Name** einen Namen eingeben, z. B. Küche. Bei **RTSP – Vollbild** und **RTSP – Splitscreen (640×360)** die jeweiligen vollständigen Stream-URLs eintragen, z. B. `rtsp://192.168.1.20:8554/kueche` und `rtsp://192.168.1.20:8554/kueche_sub`. Diese Adressen sind Beispiele; die tatsächlichen Namen stammen von deinem Server. Beide Streams müssen bereits existieren.
4. **Vollbild-Auflösung** entsprechend dem tatsächlichen Stream einstellen. **Aktiv** anhaken, **Ton übertragen** zunächst aus lassen, dann **Speichern** drücken. Auf `Gespeichert` warten.
5. Am Monitor Platz 2 öffnen und auf das Livebild warten. Anschließend Vierfachansicht und Platz 1 prüfen. Wenn Bild und Originalkamera stabil funktionieren, Plätze 3 und 4 genauso einrichten.

Bei stockendem Bild zunächst nur einen Zusatzstream aktiv lassen. Als Ausgangswert für den zusätzlichen Split-Stream H.264, 640×360, 10 FPS und 200–340 kbit/s wählen. Streams am RTSP-Server einstellen. Fremder Ton und PTZ werden nicht für alle Quellen unterstützt.

### 8.3 Optional: MQTT konfigurieren

Wenn bereits ein MQTT-Broker im Heimnetz läuft, den Reiter **MQTT** öffnen. Broker-IP, Port (üblicherweise 1883), eine eigene Gerätekennung und die Zugangsdaten eines dafür vorgesehenen MQTT-Benutzers eingeben. **Speichern** drücken. Die MQTT-Funktionen sind noch nicht vollständig am Gerät erprobt. Ohne MQTT arbeitet die Weboberfläche unabhängig davon.

### 8.4 Software aktualisieren und Gehäuse schließen

1. Eine kompatible microSD-Karte in die Kamera einsetzen und prüfen, ob sie erkannt wird.
2. Das fertige [Update installieren](UPDATES.md). Die neue Version erst übernehmen, wenn die Originalkamera sowie die Zusatzstreams korrekt funktionieren.
3. Kamera und Monitor normal neu starten und Bild, Ton, Nachtbetrieb, Babyphone-Alarme und Verbindungsabbruch kontrollieren. Bei einem Funktionsfehler die [Wiederherstellung](WIEDERHERSTELLUNG.md) nutzen.
4. Erst danach das Netzteil abziehen, UART-Leitungen vorsichtig ablöten, auf Lötbrücken prüfen und das Gehäuse schließen. Künftig erfolgen Updates über die Weboberfläche.
