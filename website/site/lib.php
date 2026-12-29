<?php
declare(strict_types=1);

// Rubriken der Seite. "steps": Kurzanleitung zur Installation, `Text in Backticks` wird
// als Code gezeigt.
const MB_PLATFORMS = [
    'windows' => [
        'label' => 'Windows',
        'hint'  => 'Windows 10 / 11, 64 Bit',
        'steps' => [
            'Den Installer in deiner Sprache herunterladen (Deutsch oder English).',
            'Doppelklick auf die .exe. Meldet Windows „Der Computer wurde durch Windows geschützt“, '
            . 'auf „Weitere Informationen“ und dann „Trotzdem ausführen“ klicken (der Installer ist nicht signiert).',
            'Dem Installer folgen. Vorgeschlagen wird `C:\mbChess`, die Engines sind schon ausgewählt, '
            . 'das PDF-Handbuch ist optional.',
            'Eine ältere Version wird dabei ersetzt, Einstellungen und Partien bleiben erhalten.',
            'Starten über das Startmenü „mbChess“. Deinstallieren über Einstellungen > Apps.',
        ],
    ],
    'linux' => [
        'label' => 'Linux',
        'hint'  => 'Debian 12+, Ubuntu und Derivate, PC mit 64 Bit, mit Qt 6 aus der Distribution',
        'steps' => [
            'Debian/Ubuntu: das .deb für dein System nehmen (z. B. `~debian13` oder `~ubuntu24.04` im Namen).',
            'Im Terminal im Download-Ordner: `sudo apt install ./mbchess_<Version>~<System>_amd64.deb` '
            . '(apt holt die Qt-6-Bibliotheken mit).',
            'Starten über das Anwendungsmenü (Spiele) oder mit `mbchess`. '
            . 'Entfernen: `sudo apt remove mbchess`.',
            'Andere Distributionen: das .tar.gz entpacken (`tar xzf mbChess-*.tar.gz`), '
            . 'die Qt-6-Pakete installieren und im Ordner `./mbchess` starten.',
        ],
    ],
    'raspberry' => [
        'label' => 'Raspberry Pi',
        'hint'  => 'Raspberry Pi 4, 400 und 5 mit Raspberry Pi OS 64 Bit (Debian 12 „Bookworm“ oder neuer)',
        'steps' => [
            'Das .deb für deinen Pi nehmen: `rpi4+400` im Namen für Pi 4 und Pi 400, `rpi5` für den Pi 5. '
            . 'Es muss `arm64` im Namen stehen (`amd64` ist für PCs).',
            'Im Terminal im Download-Ordner: `sudo apt install ./mbchess_<Version>~<System>+<Pi>_arm64.deb` '
            . '(apt holt die Qt-6-Bibliotheken mit).',
            'Starten über das Menü (Spiele) oder mit `mbchess`. Entfernen: `sudo apt remove mbchess`.',
            'Stockfish & Co. rechnen auf dem Pi langsamer als auf einem PC. Für flüssiges Spiel '
            . 'unter Engines höchstens 4 Kerne einstellen und den Pi gut kühlen.',
            'Ohne .deb: das `-aarch64.tar.gz` entpacken, die Qt-6-Pakete installieren und im Ordner `./mbchess` starten.',
        ],
    ],
    'macos' => [
        'label' => 'macOS',
        'hint'  => 'macOS 10.15 Catalina oder neuer, Intel (Apple Silicon über Rosetta 2)',
        'steps' => [
            'Das .dmg per Doppelklick öffnen und `mbChess.app` auf den Ordner „Programme“ ziehen.',
            'Beim ersten Start (die App ist nicht von Apple beglaubigt): im Ordner Programme mit '
            . 'gedrückter ctrl-Taste auf mbChess klicken, „Öffnen“ wählen und bestätigen. Danach startet sie normal.',
            'Meldet macOS „beschädigt“, einmal im Terminal: `xattr -dr com.apple.quarantine /Applications/mbChess.app`',
            'Eigene Bücher, Partiesammlungen und Endspiel-Datenbanken gehören nach '
            . '`~/Library/Application Support/mbChess/` (Finder: Gehe zu > Gehe zum Ordner).',
            'Neue Version: einfach über die alte ziehen, Einstellungen bleiben erhalten.',
        ],
    ],
    'android' => [
        'label' => 'Android',
        'hint'  => 'Android 13 bis 16, Tablet und Smartphone',
        'steps' => [
            'Die .apk direkt auf dem Gerät herunterladen (oder per USB-Kabel hinüberkopieren).',
            'Die Datei in der Download-Liste oder in „Dateien“ antippen.',
            'Fragt Android nach der Erlaubnis, Apps aus unbekannten Quellen zu installieren: '
            . 'für Browser bzw. Dateien-App erlauben und zurückgehen.',
            '„Installieren“ antippen. Meldet Google Play Protect eine unbekannte App, '
            . '„Trotzdem installieren“ wählen (die App kommt nicht aus dem Play Store).',
            'Neue Version: die neue .apk genauso über die alte installieren, Einstellungen bleiben erhalten.',
        ],
    ],
    'amiga' => [
        'label' => 'Amiga',
        'hint'  => '„mbChess AMIGA“ für AmigaOS 3.x mit MUI 4 oder 5',
        // "about": erklärender Text (Absätze), "empty": Text, solange kein Build da ist
        'about' => [
            'mbChess AMIGA bringt mbChess auf den klassischen Amiga, mit MUI-Oberfläche: Partien gegen '
            . 'acht Engines, Tutor, Training, Schachuhren, PGN, FICS und Lichess. Im lokalen Netz spielt es '
            . 'auch gegen das große mbChess.',
            'Zur Ausführung ist ein **hoch aufgerüsteter Amiga** erforderlich: eine RTG-Grafikkarte, '
            . 'eine CPU ab MC68020 mit FPU und so viel RAM wie irgend möglich, zum Beispiel ein Amiga mit '
            . 'PiStorm/Emu68 und FrameThrower. Außerdem muss MUI installiert sein.',
        ],
        'steps' => [
            'Das Archiv auf dem Amiga entpacken. Es enthält die Schublade `mbChess` mit Icon.',
            'Die Schublade an einen beliebigen Ort auf der Festplatte ziehen.',
            '`mbChess040` für 68040, 68060 und PiStorm/Emu68 starten, `mbChess020` für 68020 und 68030 mit FPU.',
            'Für Online-Partien ist ein TCP/IP-Stack nötig, für Lichess zusätzlich AmiSSL v6.',
            'Das Handbuch öffnet sich im Programm mit Projekt > Handbuch.',
        ],
    ],
];

function mb_config(): array
{
    static $cfg = null;
    if ($cfg === null) {
        $cfg = require __DIR__ . '/config.php';
    }
    return $cfg;
}

function mb_data_file(string $name): string
{
    return __DIR__ . '/data/' . $name;
}

function mb_has_allowed_ext(string $file): bool
{
    $lower = strtolower($file);
    foreach (mb_config()['extensions'] as $ext) {
        if (str_ends_with($lower, '.' . strtolower($ext))) {
            return true;
        }
    }
    return false;
}

/** Dateinamen mit erlaubter Endung in builds/<ordner>/. */
function mb_scan(string $folder): array
{
    $dir = __DIR__ . '/builds/' . $folder;
    if (!is_dir($dir)) {
        return [];
    }
    $out = [];
    foreach (scandir($dir) ?: [] as $f) {
        if ($f[0] !== '.' && mb_has_allowed_ext($f) && is_file($dir . '/' . $f)) {
            $out[] = $f;
        }
    }
    return $out;
}

/** Paket für den Raspberry Pi? (mbchess_…+rpi5_arm64.deb, mbChess-…-aarch64.tar.gz) */
function mb_is_pi_file(string $name): bool
{
    return (bool)preg_match('/\+rpi|[-_](arm64|aarch64)[._]/i', $name);
}

/** Downloads einer Datei; Pi-Pakete, die früher unter linux gezählt wurden, zählen mit. */
function mb_file_count(array $counts, string $platform, string $name): int
{
    $n = (int)($counts[$platform][$name] ?? 0);
    if ($platform === 'raspberry') {
        $n += (int)($counts['linux'][$name] ?? 0);
    }
    return $n;
}

/** Downloads aller Dateien einer Plattform (auch gelöschter Builds). */
function mb_platform_sum(array $counts, string $platform): int
{
    $sum = 0;
    foreach ($counts as $plat => $files) {
        foreach ((array)$files as $name => $n) {
            $p = ($plat === 'linux' && mb_is_pi_file((string)$name)) ? 'raspberry' : $plat;
            if ($p === $platform) {
                $sum += (int)$n;
            }
        }
    }
    return $sum;
}

/** Alle Builds einer Plattform, neueste zuerst. */
function mb_builds(string $platform): array
{
    if (!isset(MB_PLATFORMS[$platform])) {
        return [];
    }
    // Raspberry-Pi-Pakete gehören in builds/raspberry/. Liegen sie (wie früher) in
    // builds/linux/, erscheinen sie trotzdem unter Raspberry Pi und nicht unter Linux.
    $files = [];
    foreach (mb_scan($platform) as $f) {
        if ($platform !== 'linux' || !mb_is_pi_file($f)) {
            $files[$f] = $platform;
        }
    }
    if ($platform === 'raspberry') {
        foreach (mb_scan('linux') as $f) {
            if (mb_is_pi_file($f) && !isset($files[$f])) {
                $files[$f] = 'linux';
            }
        }
    }
    $list = [];
    foreach ($files as $f => $folder) {
        $f    = (string)$f;
        $path = __DIR__ . '/builds/' . $folder . '/' . $f;
        if (!is_file($path)) {
            continue;
        }
        $list[] = [
            'name'    => $f,
            'path'    => $path,
            'size'    => filesize($path),
            'mtime'   => filemtime($path),
            'version' => preg_match('/(\d+\.\d+\.\d+(?:[-~](?:beta|rc)\d+)?)/i', $f, $m) ? str_replace('~', '-', $m[1]) : '',
        ];
    }
    usort($list, fn($a, $b) => $b['mtime'] <=> $a['mtime'] ?: strcmp($b['name'], $a['name']));
    return $list;
}

/** Liest/ändert eine JSON-Datei unter exklusiver Sperre. */
function mb_json_update(string $file, ?callable $change): array
{
    $fh = @fopen($file, 'c+');
    if ($fh === false) {
        return [];
    }
    flock($fh, $change ? LOCK_EX : LOCK_SH);
    $raw  = stream_get_contents($fh);
    $data = json_decode($raw ?: '{}', true);
    if (!is_array($data)) {
        $data = [];
    }
    if ($change) {
        $data = $change($data);
        ftruncate($fh, 0);
        rewind($fh);
        fwrite($fh, json_encode($data, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE));
        fflush($fh);
    }
    flock($fh, LOCK_UN);
    fclose($fh);
    return $data;
}

function mb_counts(): array
{
    return mb_json_update(mb_data_file('counts.json'), null);
}

function mb_count_download(string $platform, string $name): void
{
    mb_json_update(mb_data_file('counts.json'), function (array $d) use ($platform, $name) {
        $d[$platform][$name] = ($d[$platform][$name] ?? 0) + 1;
        return $d;
    });
}

function mb_checksum(array $build): string
{
    if (!mb_config()['checksums']) {
        return '';
    }
    $key   = $build['name'] . '|' . $build['size'] . '|' . $build['mtime'];
    $cache = mb_json_update(mb_data_file('checksums.json'), null);
    if (isset($cache[$key])) {
        return $cache[$key];
    }
    $hash = hash_file('sha256', $build['path']) ?: '';
    mb_json_update(mb_data_file('checksums.json'), function (array $d) use ($key, $hash) {
        $d[$key] = $hash;
        return $d;
    });
    return $hash;
}

/** Teilt die Builds in die neueste Version (alle Dateien davon) und den Rest. */
function mb_split_current(array $builds): array
{
    if (!$builds) {
        return [[], []];
    }
    // Same version as the newest file; files without a version in the name
    // (fixed names like mbChess-Setup-de.exe) are always current.
    $ver = $builds[0]['version'];
    $current = $older = [];
    foreach ($builds as $b) {
        if ($b['version'] === $ver) {
            $current[] = $b;
        } else {
            $older[] = $b;
        }
    }
    usort($current, fn($a, $b) => strcmp($a['name'], $b['name']));
    return [$current, $older];
}

/** Kurzer Name für den Download-Knopf, aus dem Dateinamen. */
function mb_label(string $name): string
{
    $n = strtolower($name);
    $lang = preg_match('/[-_]de[-_.]/', $n) ? 'Deutsch' : (preg_match('/[-_]en[-_.]/', $n) ? 'English' : '');
    if (str_ends_with($n, '.exe') || str_ends_with($n, '.msi')) {
        return $lang !== '' ? 'Installer ' . $lang : 'Installer';
    }
    if (str_ends_with($n, '.apk')) {
        return 'Android-App (.apk)';
    }
    if (str_ends_with($n, '.pkg')) {
        return $lang !== '' ? 'Installer ' . $lang : 'Installer (.pkg)';
    }
    foreach (['.lha' => 'LhA-Archiv (.lha)', '.lzx' => 'LZX-Archiv', '.adf' => 'Disk-Image (.adf)', '.dmg' => 'Disk-Image (.dmg)', '.appimage' => 'AppImage', '.deb' => 'Debian-Paket', '.tar.gz' => 'Archiv (.tar.gz)',
              '.tar.xz' => 'Archiv (.tar.xz)', '.tgz' => 'Archiv (.tgz)', '.zip' => 'Zip-Archiv', '.7z' => '7-Zip-Archiv'] as $ext => $l) {
        if (str_ends_with($n, $ext)) {
            return ($lang !== '' ? $l . ' ' . $lang : $l) . mb_pi_model($n);
        }
    }
    return $lang;
}

/** " für Pi 5" usw. aus dem Dateinamen eines Raspberry-Pi-Pakets. */
function mb_pi_model(string $n): string
{
    if (str_contains($n, '+rpi4+400')) {
        return ' für Pi 4 / 400';
    }
    if (preg_match('/\+rpi(\d+)/', $n, $m)) {
        return ' für Pi ' . $m[1];
    }
    return '';
}

function mb_size(int $bytes): string
{
    if ($bytes >= 1048576) {
        return number_format($bytes / 1048576, 1, ',', '.') . ' MB';
    }
    return number_format(max(1, $bytes / 1024), 0, ',', '.') . ' KB';
}

function h(string $s): string
{
    return htmlspecialchars($s, ENT_QUOTES, 'UTF-8');
}

/** Text einer Anleitung: escaped, `Backticks` werden zu <code>. */
function mb_step(string $s): string
{
    return preg_replace('/`([^`]+)`/', '<code>$1</code>', h($s));
}

mb_config(); // lädt config.php (setzt auch die Zeitzone)
