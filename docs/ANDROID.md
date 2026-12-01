# mbChess für Android bauen

Ziel: Android 13 bis 16 (API 33+), ARM64 (`arm64-v8a`), bevorzugt Lenovo Tab M10 TB125FU und
Motorola moto g67. Gebaut wird wie immer mit qmake, am einfachsten in Qt Creator.

## Einmalig einrichten (Windows, Linux oder macOS)

1. **Qt Maintenance Tool**: bei Qt 6.12 zusätzlich **Android** (arm64-v8a) anhaken, außerdem
   für Android **Qt Multimedia** (Klänge) und **Qt Svg**. Qt Serial Port wird für Android nicht
   gebraucht (das DGT-Brett läuft dort über die Android-USB-Schnittstelle).
2. **JDK 17** installieren (z. B. Eclipse Temurin 17).
3. Qt Creator: *Bearbeiten → Einstellungen → Geräte → Android*: JDK-Pfad eintragen, dann
   **„SDK einrichten“** – Qt Creator lädt Android-SDK, NDK und Build-Tools selbst herunter.
4. Optional für die Engine Viridithas (Rust): `rustup target add aarch64-linux-android`.
   Ohne dieses Ziel wird Viridithas für Android übersprungen.

## Bauen

1. `mbChess.pro` öffnen, Kit **„Android Qt 6.12 Clang arm64-v8a“** wählen.
2. *Projekte → Erstellen → Android-APK erstellen*: Ziel-SDK so lassen (mbChess setzt
   min. API 33, Ziel API 35).
3. Erstellen. Die Engines werden zuerst als ARM64-Programme gebaut und landen in
   `android/libs/arm64-v8a/lib<engine>.so` (im Quellordner, nicht in git), Netz- und Buchdateien
   in `android/assets/engines/`. Danach packt androiddeployqt alles in die APK:
   `<Build-Ordner>/src/app/android-build/build/outputs/apk/debug/android-build-debug.apk`.
4. Handy/Tablet mit USB-Debugging anschließen und in Qt Creator *Ausführen* – oder die APK auf
   das Gerät kopieren und dort installieren.

5. **APK zum Hochladen**: Nach jedem Erstellen kopiert der Gradle-Schritt (`android/build.gradle`)
   die fertige APK nach `install/output/mbChess-<Version>-android-arm64.apk` (Debug-APK:
   `…-arm64-debug.apk`), neben die Windows- und Linux-Pakete. Von Hand geht es auch:
   `python tools/collect-apk.py <Build-Ordner>`.

Für eine signierte Release-APK unter *Android-APK erstellen* einen Keystore anlegen/wählen und
„APK signieren“ anhaken.

## Wie es funktioniert

- **Engines**: Android startet Programme nur aus dem Bibliotheksordner der App
  (`nativeLibraryDir`). Deshalb heißen die Engines `lib<engine>.so` (es sind trotzdem normale
  Programme, gebaut mit `-pie`, siehe `engines/engine.pri`). Beim Start legt mbChess in seinem
  privaten Ordner `engines/<name>/<name>` als Verknüpfung auf die Engine an und kopiert deren
  Dateien (z. B. das Arasan-Netz, das GNU-Chess-Buch) daneben (`src/app/androidsupport.cpp`).
  Crafty wird für Android nicht gebaut.
- **DGT SmartBoard**: USB-OTG über die Android-USB-API (CDC-ACM, 9600 8N1):
  `android/src/io/github/mbergmann_sh/mbchess/UsbSerial.java`, angesprochen über JNI von
  `src/libs/dgt/seriallink_android.cpp`. Portnamen: `usb:045b:8111`. Beim Einstecken bietet
  Android mbChess an und erteilt damit die Berechtigung (`android/res/xml/device_filter.xml`).
  Bluetooth-Bretter: unter Android noch nicht.
- **Bedienung**: `src/app/mobile.cpp` – Docks fest, im Hochformat Brett oben und Fenster als
  Reiter darunter, quer Fenster rechts; auf dem Handy alle Menüs hinter einer Menü-Schaltfläche;
  Dialoge passen auf den Bildschirm; Wischen scrollt Listen und Texte.
  Auf dem PC lässt sich das ausprobieren: `MBCHESS_MOBILE=phone` bzw. `MBCHESS_MOBILE=tablet`
  als Umgebungsvariable setzen.
- **Eigene Ordner** (Openings, Chessbooks, Syzygy, …): `Android/data/io.github.mbergmann_sh.mbchess/files/`.
- Noch nicht unter Android: Kamera-Fenster, Sprachaufnahme-Werkzeug, Bluetooth-DGT, Installer.
