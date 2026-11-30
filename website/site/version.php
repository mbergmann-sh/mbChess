<?php
// Neueste Version je System als JSON, für die Update-Suche von mbChess
// (Hilfe > Nach Updates suchen). Die Version kommt aus dem Dateinamen des neuesten
// Builds (z. B. mbChess-0.1.51-Setup-de.exe); bei festen Dateinamen ohne Version kann
// sie in builds/<system>/version.txt stehen.
declare(strict_types=1);
require __DIR__ . '/lib.php';

$out = ['platforms' => []];
foreach (array_keys(MB_PLATFORMS) as $platform) {
    $builds  = mb_builds($platform);
    $version = '';
    $date    = '';
    foreach ($builds as $b) {
        if ($b['version'] !== '') {
            $version = $b['version'];
            $date    = date('Y-m-d', $b['mtime']);
            break;
        }
    }
    $file = __DIR__ . '/builds/' . $platform . '/version.txt';
    if ($version === '' && is_file($file)) {
        $version = trim((string)file_get_contents($file));
        if ($builds) {
            $date = date('Y-m-d', $builds[0]['mtime']);
        }
    }
    $out['platforms'][$platform] = ['version' => $version, 'date' => $date];
}

header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-cache');
echo json_encode($out, JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT), "\n";
