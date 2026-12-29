<?php
// mbChess-Downloadseite: Einstellungen
// Neue Builds einfach per FTP in builds/windows/, builds/linux/, builds/raspberry/,
// builds/macos/, builds/android/ bzw. builds/amiga/ hochladen.
// Angezeigt wird jeweils die neueste Datei (nach Änderungsdatum), ältere
// Builds erscheinen darunter als "Frühere Versionen".

date_default_timezone_set('Europe/Berlin');

return [
    'title'        => 'mbChess',
    'subtitle'     => 'Das vielseitige, freie Schachprogramm für Windows, Linux, macOS, Raspberry Pi, Android und Amiga',
    // Kontaktadresse für Fehlerberichte (leer lassen = nicht anzeigen)
    'contact'      => '',
    // Link zum Quellcode / Issue-Tracker (leer lassen = nicht anzeigen)
    'repo'         => 'https://github.com/mbergmann-sh/mbChess',
    // Erlaubte Dateiendungen für Builds
    'extensions'   => ['zip', 'exe', 'msi', '7z', 'appimage', 'apk', 'deb', 'dmg', 'pkg', 'tar.gz', 'tar.xz', 'tgz', 'lha', 'lzx', 'adf'],
    // Wie viele Dateien früherer Builds pro System angezeigt werden (0 = keine)
    'older_builds' => 10,
    // SHA-256-Prüfsummen anzeigen (werden einmal berechnet und zwischengespeichert)
    'checksums'    => true,
];
