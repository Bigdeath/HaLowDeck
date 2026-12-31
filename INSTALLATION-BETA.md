# Installation – aktuelle Beta (Basis 8 + Build 12)

Die Beta ist der aktuelle Stand auf der Testkamera. Das öffentliche Paket enthält alle HaLowDeck-Erweiterungskomponenten der Basis 8, keine Originalfirmware und keine privaten Einstellungen. Die Flashdatei wird aus den eigenen zwei identischen Backups lokal erzeugt und muss dem geprüften Basis-Abbild entsprechen. Für eine bereits modifizierte v3-Kamera ist ein Wechsel der Basis nötig; sichere vorher den jetzigen Zustand und nutze das Originalbackup. Keine neuere Basis überschreiben.

**Kompatibel:** JolyWell JW-BBM005 / B2, Ingenic T31, Allwinner F133-Monitor, Original-Firmware 2.43.1153. Andere Revisionen wurden nicht geprüft.

## 1. Voraussetzungen

| Benötigt | Zweck |
|---|---|
| 3,3-V-USB-UART-Adapter, Kabel, Lötkolben, Multimeter | Anschluss an die Kamera |
| USB-Datenkabel | Anschluss des Monitors |
| [Installationspaket herunterladen](Downloads/HaLowDeck-Installation-v0.4.0-beta-Basis8.zip) | HaLowDeck |
| Serielles Terminal (z. B. PuTTY, Tera Term oder MobaXterm) | Kamerakonsole |
| [Python 3.10+](https://www.python.org/downloads/) und [ADB](https://developer.android.com/tools/releases/platform-tools) | PC |
| Linux-System mit Python und squashfs-tools (getestet: 4.6.1) | Flashdatei erstellen |
| microSD-Karte (optional) | Aufnahmen und zusätzliche private Sicherungen; für Beta-OTA nicht notwendig |

Vorhandene Programme verwenden. MobaXterm war beim Referenzgerät im Einsatz. Für die UART-Übertragung wird Windows verwendet. Der Adapter benötigt ggf. einen passenden USB-UART-Treiber. Den eigenen COM-Port im Geräte-Manager ermitteln.

Das ZIP in einen beliebigen Ordner entpacken. PC-Befehle in diesem Ordner ausführen. **UART** bezeichnet die Konsole der Kamera, **PC** das lokale Terminal, **Linux** das Linux-System.

Kamera vor Beginn mit dem Monitor und dem eigenen WLAN verbinden. Die Monitorplätze 2–4 müssen frei sein.

## 2. Kamera öffnen und UART anschließen

Strom trennen und Gehäuse öffnen. Auf die Steckverbinder und Antenne achten.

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

3,3-V-Logik verwenden, Pegel vorher prüfen. Die Kamera separat versorgen. Kabelfarben können abweichen.

Serielles Terminal auf **115200 Baud, 8N1, keine Flusssteuerung** einstellen. Kamera einschalten. Die Ausgabe muss Ingenic T31 und U-Boot zeigen. Falls nicht: COM-Port, Baudrate, Masse und TX/RX prüfen.

## 3. Kamera-Firmware sichern

### 3.1 Wartungsmodus starten

**UART (115200 Baud):** Beim Einschalten den Autoboot-Countdown mit Enter unterbrechen. Bei der Passwortabfrage `gvqrs*&` eingeben und Enter drücken. Es muss der Prompt `isvp_t31#` erscheinen.

Das Passwort ist für das Referenzgerät bestätigt und auch in der [Thingino-Dokumentation](https://github.com/themactep/thingino-firmware/wiki/Camera:-Galayou-G2#stock-firmware-password) öffentlich beschrieben. Bei abweichender Firmware kann der Zugang anders sein.

```sh
setenv bootargs console=ttyS1,460800n8 mem=41296K@0x0 rmem=24240K@0x2854000 init=/bin/sh rootfstype=squashfs root=/dev/mtdblock2 ro mtdparts=jz_sfc:256k(uboot)ro,1792k(kernel)ro,960k(rootfs)ro,5952k(app)ro,384k(config)ro,7040k(music)ro
sf probe
sf read 0x80600000 0x40000 0x1C0000
bootm 0x80600000
```

Kein `saveenv` ausführen. Terminal auf **460800 Baud** umstellen, bis `~ #` erscheint.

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

Alle sechs Flags müssen `0x800` sein. Bei Abweichung stoppen.

### 3.2 Backup auslesen

Serielle Terminalverbindung trennen; Kamera eingeschaltet lassen.

**PC (Windows):**

```text
python installieren.py backup --port COM4
```

COM4 durch eigenen Anschluss ersetzen. Auf PASS warten. Die beiden Dateien `camera-a.bin` und `camera-b.bin` im Ordner `.halowdeck-private` müssen je 16 MiB groß und identisch sein. Beide separat sichern. Bei fehlender Verbindung prüfen, ob der COM-Port noch vom seriellen Terminal belegt ist.

## 4. Monitor sichern

Monitor per USB-Datenkabel anschließen.

**PC:**

```text
adb devices -l
adb -s MONITOR_SERIENNUMMER pull /mnt/UDISK/bbscreen.conf .halowdeck-private/monitor-original.conf
```

MONITOR_SERIENNUMMER durch den angezeigten Eintrag ersetzen. Originaldatei sichern. Ein Lindenis-Login bei `adb shell` ist für den Dateizugriff nicht erforderlich. Falls ADB kein Gerät findet: Datenkabel, USB-Modus und Treiber prüfen.

### Optional: komplettes Monitor-ROM sichern

[XFEL](https://github.com/xboot/xfel/releases) herunterladen. Auf Windows ggf. [Zadig](https://zadig.akeo.ie/) nutzen.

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

Beide Backups müssen identisch sein. Monitor normal einschalten. **Monitor-ROM nicht flashen.**

## 5. Flashdatei vorbereiten

**Linux** (Debian/Ubuntu als Beispiel):

```sh
sudo apt install python3 squashfs-tools
```

1. Installationspaket auch auf dem Linux-System entpacken.
2. Die beiden Kamera-Backups in dessen Ordner `.halowdeck-private` kopieren.
3. Im Installationsordner ausführen:

```sh
python3 installieren.py prepare
```

Web-Passwort (mind. 8 Zeichen, zweimal) und sechsstelligen virtuellen Kamera-PIN eingeben (Referenzgerät: 666666). Auf PASS warten. Das Tool vergleicht zwei eigenständig erzeugte Abbilder und die SHA256-Prüfsumme der getesteten Basis 8. Bei einem Fehler kein Flash.

| Ausgabe | Was damit tun? |
|---|---|
| `.halowdeck-private/PC-Transfer/` | Diesen Ordner in den gleichnamigen Ordner auf dem PC kopieren. |
| `.halowdeck-private/backup/` | Original-Firmware aufbewahren. |

Bei abweichender Original-Firmware stoppt das Programm. Keine fremden Abbilder verwenden.

## 6. Monitorplätze hinzufügen

**PC:** Monitor im normalen ADB-Modus.

```text
python tools/monitor_slots.py --original .halowdeck-private/monitor-original.conf --identities .halowdeck-private/PC-Transfer/provision/slot-identities --output .halowdeck-private/monitor-neu.conf
```

```text
adb -s MONITOR_SERIENNUMMER push .halowdeck-private/monitor-neu.conf /mnt/UDISK/bbscreen.conf
adb -s MONITOR_SERIENNUMMER pull /mnt/UDISK/bbscreen.conf .halowdeck-private/monitor-kontrolle.conf
fc.exe /b .halowdeck-private/monitor-neu.conf .halowdeck-private/monitor-kontrolle.conf
```

Sind beide Dateien gleich, Monitor aus- und wieder einschalten. Platz 1 bleibt unverändert. Die übrigen Plätze zeigen erst nach der Einrichtung ein Bild.

## 7. Kamera flashen

### 7.1 Original-App bereitstellen

Kamera befindet sich im schreibgeschützten [Wartungsmodus](#31-wartungsmodus-starten). Serielle Verbindung trennen.

**PC (Windows):**

    python installieren.py stage original --port COM4

PASS abwarten. **UART** wieder öffnen:

    /tmp/halowdeck-flashcp --help

Das Flashwerkzeug muss seine Hilfe anzeigen. Falls nicht: nicht flashen. Das Original auf dem PC aufbewahren. Noch kein Flashvorgang.

### 7.2 Wartungsmodus mit Schreibzugriff

Kamera neu starten, UART auf 115200 Baud öffnen, Autoboot unterbrechen. Bei der Abfrage das U-Boot-Passwort `gvqrs*&` eingeben. Am Prompt `isvp_t31#` die folgenden Befehle eingeben (kein saveenv).

    setenv bootargs console=ttyS1,460800n8 mem=41296K@0x0 rmem=24240K@0x2854000 init=/bin/sh rootfstype=squashfs root=/dev/mtdblock2 ro mtdparts=jz_sfc:256k(uboot)ro,1792k(kernel)ro,960k(rootfs)ro,5952k(app),384k(config),7040k(music)ro
    sf probe
    sf read 0x80600000 0x40000 0x1C0000
    bootm 0x80600000

Auf 460800 Baud wechseln. In der isolierten **seriellen Kamera-Shell (UART):**

    mount -t proc proc /proc
    mount -t sysfs sysfs /sys
    mount -t tmpfs -o mode=1777 tmpfs /tmp
    cat /proc/mtd
    for f in /sys/class/mtd/mtd[0-5]/flags; do echo "$f"; cat "$f"; done

Erwartet: 0x800 für mtd0, mtd1, mtd2, mtd5; 0xc00 nur für mtd3 und mtd4. /app darf nicht eingebunden sein. Bei Abweichung stoppen.

Serielle Terminalverbindung trennen, Kamera eingeschaltet lassen. **PC-Terminal (Windows):**

    python installieren.py stage candidate --port COM4

COM4 ersetzen. PASS abwarten.

### 7.3 Einstellungen übertragen

**PC (Windows):**

    python installieren.py config --port COM4

PASS abwarten.

**UART** mit 460800 Baud öffnen. Config sichern:

    mknod /tmp/halowdeck-config-ro c 90 9
    cat /tmp/halowdeck-config-ro > /tmp/halowdeck-config-before.bin
    stat -c %s /tmp/halowdeck-config-before.bin

Erwartet: 393216 Byte. Dann:

    mknod /tmp/halowdeck-config b 31 4
    mount -t jffs2 -o rw,sync /tmp/halowdeck-config /conf
    [ ! -e /conf/jollywell ] && mkdir /conf/jollywell && chmod 700 /conf/jollywell && cp /tmp/halowdeck-provision/settings /tmp/halowdeck-provision/web-auth /tmp/halowdeck-provision/slot-identities /conf/jollywell/ && chmod 600 /conf/jollywell/settings /conf/jollywell/web-auth /conf/jollywell/slot-identities && sync && md5sum /tmp/halowdeck-provision/settings /conf/jollywell/settings /tmp/halowdeck-provision/web-auth /conf/jollywell/web-auth /tmp/halowdeck-provision/slot-identities /conf/jollywell/slot-identities && umount /conf && echo CONFIG_OK

Erwartet: identische Prüfsummenpaare und CONFIG_OK. Falls /conf/jollywell bereits existiert, nicht überschreiben.

### 7.4 App-Partition flashen

**UART:** Nur mtd3 (app) wird geflasht. Während des Schreibens Strom nicht trennen. Die Werte ORIGINAL_APP_MD5 und NEW_APP_MD5 aus `.halowdeck-private/PC-Transfer/checksums.json` einsetzen.

Vor dem Flash prüfen:

    grep '^mtd3: 005d0000 00008000 "app"$' /proc/mtd
    cat /sys/class/mtd/mtd3/flags
    cat /proc/mounts
    mknod /tmp/halowdeck-app-flash c 90 6
    mknod /tmp/halowdeck-app-ro c 90 7
    md5sum /tmp/halowdeck-app-ro
    md5sum /tmp/halowdeck-app.bin

Nur wenn beide MD5-Werte, Partitionsgröße und Flag stimmen und /app nicht eingebunden ist, den folgenden Befehl ausführen:

    [ "$(cat /sys/class/mtd/mtd3/flags)" = 0xc00 ] && ! grep -q ' /app ' /proc/mounts && md5sum /tmp/halowdeck-app-ro | grep -q '^ORIGINAL_APP_MD5 ' && md5sum /tmp/halowdeck-app.bin | grep -q '^NEW_APP_MD5 ' && /tmp/halowdeck-flashcp -v /tmp/halowdeck-app.bin /tmp/halowdeck-app-flash && sync && md5sum /tmp/halowdeck-app-ro | grep -q '^NEW_APP_MD5 ' && echo FLASH_OK

Erwartet: Erasing, Writing und Verifying jeweils 100 %, anschließend FLASH_OK. Bei einem Fehler nicht neu starten. [Wiederherstellung](WIEDERHERSTELLUNG.md) verwenden.

## 8. HaLowDeck einrichten und auf die aktuelle Beta aktualisieren

1. Nach FLASH_OK Kamera aus- und wieder einschalten. Originalbild und Ton kontrollieren.
2. Kamera-IP im Router suchen. Browser: http://KAMERA_IP:8765. Persönliches Passwort eingeben.
3. Plätze 2–4: Namen, Vollbild-URL, Split-URL und Ton einstellen; speichern und aktivieren.
4. Als Ausgangswert H.264, 640×360, 10 FPS und 200–340 kbit/s je Zusatzstream verwenden.
5. Unter **Wartung** bei Bedarf SSH aktivieren. Zugriff über ssh -p 2222 root@KAMERA_IP; Passwort ist das selbst gesetzte Webpasswort.
6. [Aktuellen signierten Beta-Build herunterladen](Downloads/HaLowDeck-v0.4.0-beta.12.jwu), [OTA-Anleitung](UPDATES.md) befolgen und erfolgreiche Testversion übernehmen.
7. Kamerafunktion, beide nativen RTSP-Streams, Ton und bei Bedarf SSH prüfen. Kamera einmal vollständig vom Strom trennen und ohne SD-Karte starten. Weboberfläche und bestätigten Versionsstand prüfen.
8. Erst dann Kamera stromlos ablöten und wieder zusammenbauen.

[RTSP und Home Assistant](docs/RTSP.md) · [Wiederherstellung](WIEDERHERSTELLUNG.md)

### Bestehende v3-Kamera
Die neue Beta braucht einmalig Basis 8. Eine bereits modifizierte Kamera darf nicht wie ein unverändertes Original behandelt werden. Sichere das aktuelle App-Abbild und die Konfiguration zusätzlich, verwende den ursprünglichen unveränderten Firmwaredump für den Imagebau und prüfe die Partitionsgeometrie vor dem Basiswechsel. Die oben beschriebenen Schreibschritte sind für die Erstinstallation auf der unveränderten Original-App ausgelegt. Der alte v3-Loader kann kein Beta-OTA einspielen. Bei Unsicherheit zunächst die [Wiederherstellungsanleitung](WIEDERHERSTELLUNG.md) lesen.
