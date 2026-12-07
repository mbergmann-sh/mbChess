# mbChess – Architektur (Kurzfassung)

Stand: 24.11.2026. Die ausführliche Planung liegt im Projektplan; hier stehen die Regeln,
die beim Programmieren gelten.

## Schichten

1. **Oberfläche** (`src/app`, Qt Widgets): Brett, Notation, Uhr, Engine-Fenster,
   Bewertungsprofil, Datenbank, Training/Kurs, Einstellungen. Andockbare Fenster (`QDockWidget`).
2. **GameManager**: verwaltet Partie, Uhr, Spielmodus und Angebote (Remis, Rücknahme, Aufgabe).
   Brett, Fenster und Gegner reden nie direkt miteinander (Vorbild: KDE Knights).
3. **Spieler-Protokolle** (je Farbe eins): Lokal, DGT-Brett, UCI-Engine, XBoard-Engine, FICS, WLAN-Partner.
4. **Bibliotheken** (statisch, ohne GUI-Code, mit Unit-Tests): `chesscore`, `pgn`, `book`,
   `engine`, `gaviota`, `net`, `dgt`, `training`.
5. **Plattform** (Qt): QProcess, QSerialPort bzw. JNI unter Android, QTcpSocket/QUdpSocket,
   Qt SQL (SQLite), QtMultimedia (nur `QAudioSink` bzw. unter Qt 5 `QAudioOutput`: ein Audiostrom, Wörter im Speicher), Qt Linguist.

## Regeln

- Bibliotheken unter `src/libs` enthalten keine GUI-Klassen (nur `QT = core` bzw. `network`, `sql`).
- Unterstützt werden **Qt 5.15** und **Qt 6.4+**. Versionsabhängiger Code steht nur in
  `src/libs/compat/compat.h`, nirgends sonst ein `#if QT_VERSION`.
- Kein QML (Android bekommt Touch-Layouts mit Qt Widgets).
- Texte im Code auf Englisch mit `tr()`, Übersetzung nach Deutsch in `translations/`.
- Notation intern immer englisches SAN (PGN-Standard); deutsche Figurenbuchstaben nur in der
  Anzeige über `mbc::localizeSan()`.
- Engine-Pfade nur über die Engine-Verwaltung, nie fest im Code.
- Hardware nur über Schnittstellen (`DgtTransport`), damit Android einen eigenen Transport bekommt.

## Phasen

| Phase | Inhalt |
| --- | --- |
| 0 | Grundgerüst, `chesscore` mit Perft-Tests, FEN/SAN, CI (**erledigt**) |
| 1 | Brett-Widget, Mensch gegen Mensch, Mensch gegen Stockfish, Uhr, PGN laden/speichern, DE/EN (**erledigt**) |
| 2 | Farbwahl, andockbare Fenster, Notation mit Varianten (Zugliste), Bewertungsprofil, PGN-Datenbank (Partienliste), .bin-Bücher und Chessbooks, Engine-Verwaltung (**erledigt**) |
| 3 | Engines bauen (**erledigt**), Installer Windows (**erledigt**, noch ungetestet), Engine-Analyse (**erledigt**), Engine gegen Engine (**erledigt**), Engine-Benchmark/Turnier (**erledigt**), Brett-Editor und Mattsuche (**erledigt**), .deb, .dmg → Release 0.5 |
| 4 | DGT-Brett (**USB/Bluetooth Classic erledigt**, Android offen), FICS (**erledigt**), Lichess (**erledigt**), WLAN/Internet gegen anderes mbChess (**erledigt**) |
| 5 | Training und Grundkurs → Release 1.0 |
| 6 | Android (Lenovo TB125FU, moto g67) |

## Fernpartien (Menü Online)

Bibliothek `src/libs/net` (`QT = core network`): `mbc::net::Session` ist die gemeinsame
Schnittstelle (Zustand, `GameStart`, Züge als ganze UCI-Liste `movesChanged`, `clocksChanged`,
`gameEnded`, Gesuche/Herausforderungen `Offer`, Remis, Konsole). `FicsClient` spricht Telnet mit
FICS (Gast/Konto, `iset ms/seekinfo/nowrap`, `set style 12`), rechnet aus zwei Style-12-Stellungen
den Zug (`moveBetween`), erkennt Rücknahmen, schickt eigene Züge als SAN und zählt sie sofort
(„Illegal move“ nimmt sie zurück). Test: `tests/tst_net` mit einem Fake-Server.
`LichessClient` nutzt nur die Board-API (Fair Play, keine Bot-API): `QNetworkAccessManager` mit
persönlichem Token (Scopes `board:play`, `challenge:write`), NDJSON-Streams `/api/stream/event`
und `/api/board/game/stream/{id}` (`NdjsonReader`), Züge/Remis/Aufgabe/Chat als POST, Gesuch als
offen gehaltener POST `/api/board/seek`, Herausforderungen `/api/challenge/...`. Abgelehnte Züge
setzen die Zugliste auf den Stand des Servers zurück. `MBCHESS_LICHESS_URL` lenkt auf einen
Testserver um. Dazu Arena-Turniere (`GET /api/tournament`, `join`/`withdraw`, Scope
`tournament:write`) und gefolgte Spieler (`/api/rel/following`, Scope `follow:read`, Status über
`/api/users/status` jede Minute); eine Liste der offenen Lobby-Gesuche hat die API nicht.
`LanSession` (`lan.*`) verbindet zwei mbChess direkt („eigener Server“, kein eigenes
Serverprogramm): der Anbieter lauscht auf TCP 16016 und meldet sich alle 2 s per UDP-Broadcast
auf Port 16017 (`LanBrowser` sammelt die Meldungen), der Beitretende schickt `hello` mit
Beitrittscode. Protokoll: ein JSON-Objekt pro Zeile (`hello/welcome/refused/start/move/draw/
resign/abort/flag/over/chat/rematch/ping`), Züge mit Halbzugnummer und den Uhrzeiten nach dem
Zug. Der Anbieter lost die Farben aus (Revanche: vertauscht). Matt/Patt/Remis nach Regeln
erkennt jede Seite selbst (`gameOverOnBoard`). Spielt hier eine Engine, startet
`OnlineController` die Partie im Modus Mensch-gegen-Engine mit der Engine auf der eigenen Farbe;
die menschliche Seite ist dann die entfernte.
Kamera (0.1.40): `hello`/`welcome` tragen `"video":1`; `{"t":"cam","on":…}` meldet die Kamera,
`{"t":"video","len":n}` kündigt n Bytes JPEG an, die roh hinter der Zeile folgen (dieselbe
Verbindung, kein zweiter Port). `sendVideoFrame()` verwirft ein Bild, wenn mehr als 96 KB im
Socket warten, damit Züge nie warten; Bilder gehen nur an Gegner mit `video`. In der App liefert
`CameraSource` (`camera.*`; Qt 6: `QMediaCaptureSession` + `QVideoSink`, Qt 5: `QCamera` +
eigene `QAbstractVideoSurface`) etwa 10 Bilder/s, `encodeCameraFrame()` macht 320×240-JPEGs
(Qualität 60), `CameraPanel` ist das schwebende Fenster „Kamera“. `MBCHESS_FAKE_CAMERA=1` gibt
ein Testbild als Kamera (Tests ohne Webcam). macOS: eigenes `Info.plist` mit
`NSCameraUsageDescription`.

In der App besitzt `OnlineController` (`online.*`) Session, Menü und Fenster `OnlinePanel`.
Beim Partiestart startet er im `GameManager` eine Partie mit `GameSettings::online`: die Seite
`remoteColor` spielt der Gegner, `humanMayMove()` sperrt sie, `afterMove()` meldet eigene Züge
über `localMoveMade`, `applyRemoteMove()` fügt die des Gegners ein, `syncClock()` stellt die Uhr
nach dem Server, Zeitablauf geht als `onlineFlagFell` an die Session. `onMovesChanged` vergleicht
die Liste des Servers mit der Hauptlinie und baut die Partie bei Abweichung neu auf. Das DGT-Brett
braucht dafür nichts Eigenes (es zieht über `humanMayMove()`/`onBoardMove()`). Analyse und Tutor
sind in Fernpartien aus (`isPlayingMode()`), Zugrücknahme ebenso.

## Spielen und Analysieren

- **Partie** (gegen eine Engine oder mit Uhr): gezogen wird nur am Ende der Partie; man kann
  zurückblättern, die Engine zieht trotzdem weiter am Ende (`m_searchNode`).
- **Analyse** (ohne Engine und Uhr, z. B. geladene PGN): ein Zug an beliebiger Stelle wird zur
  Variante (`Game::addMove`). Das Partieende (Matt, Remis, Ergebnis) gilt nur für das Ende der
  Hauptvariante.
- Farbwahl: Weiß, Schwarz oder Zufall im Dialog „Neue Partie“. Im späteren Turniermodus werden
  die Farben nach den offiziellen Regeln (FIDE-Paarungsregeln) vergeben.

## Eichung der Einsteiger-Gegner

`tools/calibrate-opponents.py` (python-chess) misst die Stufen des Menüs „Spielen“ gegen Texel mit
festem `UCI_Elo` (vom Autor geeicht) als Maßstab: je Gegner drei Matches zu 20 Partien, 0,5 s je Zug,
10 kurze Eröffnungen mit beiden Farben. Ergebnis vom 2026-11-24: Zufallszieher unter −600 (unter
Texels kleinster Stufe, daher ohne Elo im Menü), Figurenjäger etwa 200, Patricia `Skill_Level` 1
etwa 850, 2 etwa 950, 3 etwa 1250 (statt 500/800/1000 laut Patricia). Die Messwerte stehen in
`enginemanager::patriciaSkillLevel()`; Stufe 5 und 6 heißen jetzt „etwa 850“ bzw. „etwa 950“.

## Training

Menü „Training“ (`src/app/trainer.*`, Panel `trainingpanel.*` als Dock neben „Engine“): Aufgaben
laufen als normale Partie auf dem Hauptbrett. `Trainer::prepareMate()`/`prepareEndgame()` liefern
`GameSettings` und Startstellung, `MainWindow::startTraining()` startet sie, `Trainer::started()`
merkt sich `GameManager::gameSerial()`: solange die Nummer gleich ist, gehört die Partie zur Aufgabe.

- **Matt finden**: Aufgaben in `resources/training/mate<N>.txt` (`id;FEN;Gegnerzug;Lösung;Wertung`,
  Lichess-Format: FEN vor dem Gegnerzug), dazu `Training/mate<N>*.txt` und Lichess-CSV-Dateien
  (Thema `mateIn<N>`) neben dem Programm. Der Verteidiger ist `GameSettings::BuiltinTrainer`: der
  `GameManager` fragt `Trainer::defenderMove()`, der mit `mbc::MateSolver` (chesscore, vollbreite
  Suche mit Transpositionstabelle, Matt in 3 unter 0,1 s) die zäheste Verteidigung wählt. Jeder
  Zug des Benutzers geht vorher durch `Trainer::userMove()`; ein Zug, nach dem kein Matt in der
  Restzahl mehr erzwungen ist, wird abgewiesen. Fortschritt in `training/mate<N>/solved` (IDs,
  nur ohne Fehler und ohne Lösung gelöste).
- **Taktik**: `resources/training/tactics.txt` (wie oben, dazu Spalte 6 mit Lichess-Themen),
  `training::tacticThemes()` (22 Themen in 4 Gruppen, dieselbe Liste wie
  `tools/make-tactics-puzzles.py`). Der Verteidiger spielt die Züge der Lichess-Lösung,
  `Trainer::userMove()` nimmt nur den Lösungszug oder ein Matt an. Fortschritt in
  `training/tactics/solved`, verpatzte in `training/tactics/retry` (kommen nach drei anderen wieder).
- **Endspiele**: Zufallsstellungen (`Trainer::generate()`), gegen eine Engine (Texel bevorzugt,
  1 s je Zug). Prüfung nach jedem Benutzerzug: Gaviota (falls geladen) bzw. `mbc::kpk`
  (chesscore, KPK-Tabelle per Rückwärtsanalyse, 0,5 MB, beim ersten Gebrauch berechnet).
- **Tutor** (Menü Spielen): `Tutor` hat eine eigene `EngineAnalysis` (1 Kern, 64 MB, MultiPV 3),
  die sucht, während der Spieler überlegt (pausiert im Zug des Gegners). `MainWindow::playUserMove()`
  hält den Zug zurück, `Tutor::check()` nimmt die Bewertung vorher (mindestens 1 s Suche) und die
  des Zugs (aus den eigenen Linien oder 1 s Suche nach dem Zug); Maß ist der Verlust an
  Gewinnchance (Lichess-Formel): ab 5/10/15 Punkten Ungenauigkeit/Fehler/grober Fehler, ab 35
  „ganz grob“ (Bild `tutor-gekifft.png`, „Hast du gekifft?!“); ab „Fehler“ auch dann ganz grob,
  wenn der Zug 6 Bauern oder mehr kostet oder ein Matt zulässt (in schon verlorenen oder gewonnenen
  Stellungen fällt die Gewinnchance dabei weniger). `TutorDialog` erklärt und lässt
  wählen. Nicht in Trainingsaufgaben und nicht Engine gegen Engine.
- **Brett und Gedächtnis**: `BoardTrainingDialog`, ein eigenes Fenster mit eigenem `BoardWidget`
  (die Partie auf dem Hauptbrett bleibt unberührt). Dafür kann das Brett Klicks nur melden
  (`setSquareMode`, Signal `squareClicked`) und Felder färben (`setMark`). Die Stellungen für
  „Stellung merken“ und die Zug-Übungen sind die Aufgabenstellungen von Matt finden und Taktik.
  Die Figurenleiste des Brett-Editors ist dafür nach `piecepalette.h` gewandert. Ergebnisse in
  `training/board/<übung>/…`.
- **Eröffnungen**: `Trainer::prepareOpening()` baut einen Baum (Stellungsschlüssel aus den ersten
  vier FEN-Feldern → Züge mit Gewicht): aus einer Repertoire-PGN (`pgn::readFile`, alle Varianten;
  Tags `Repertoire "White"/"Black"`, `Name_de`/`Name_en`; mitgeliefert in
  `resources/training/repertoire/`, eigene in `Training/Repertoire`) oder aus dem PolyGlot-Buch
  (`PolyglotBook`, Tiefe 4..20 Halbzüge). Der Verteidiger zieht gewichtet zufällig
  (`defenderMove`), `userMove()` weist Züge außerhalb ab; die Linie endet, wenn der Baum keine
  Züge mehr hat. Zähler in `training/opening/<file|book>/<white|black>/<tries|perfect>`.
- **Partien von Meistern**: `MasterGamesDialog`, eigenes Fenster mit eigenem `BoardWidget` und
  eigener `EngineAnalysis` (Analyse-Engine, 1 Kern, 64 MB, MultiPV 1). Hauptlinie der Partie aus
  der PGN (`resources/training/masters/classics.pgn` oder eine eigene Datei). Ein anderer Zug als
  der des Meisters: die Engine sucht die Stellung nach dem geratenen und nach dem Meisterzug je die
  eingestellte Zeit; Punkte nach dem Verlust an Gewinnchance (`Tutor::winChance`): ≤1/3/6/10/15
  Punkte → 8/6/4/2/1, sonst 0. Bestergebnis (Prozent) in `training/masters/best/<hash>/<seite>`.
- **Durchhalten**: `Trainer::Kind::Resistance`, normale Partie gegen eine Engine
  (`GameSettings::moveTimeMs`). Nach jedem Engine-Zug prüft `Trainer::checkResistance()` die
  Bewertung, die `GameManager` am Knoten speichert (Weiß-Sicht); fällt sie unter die Grenze (oder
  Matt gegen den Spieler), endet die Partie. Einstellungen und Rekorde unter `training/resistance/…`.
- **Wertungspartie** (Menü Spielen): `ratedgame.*` (Namespace `rated` und `RatedGameDialog`).
  `rated::prepare()` wählt die Engine (Texel, Stockfish ab 1320, Arasan ab 1000) mit
  `strengthElo` = eigene Wertung; unter 1600 ohne Bücher. `rated::begin()` legt `rated/pending`
  an, `finish()` rechnet die Elo-Änderung und schreibt den Verlauf; eine offene Partie wird beim
  nächsten Mal als verloren gewertet. `MainWindow` merkt sich die `gameSerial()` der Partie,
  sperrt Zugrücknahme und Tutor und wertet in `onGameEnded()` bzw. `confirmEndGame()` aus.
- **Spielerverwaltung** (Datei > Spieler und Visitenkarte, 0.1.37): `players.*` (Namespace
  `players`: Profile in QSettings `players/<id>/...`, aktiver Spieler, Fotos in
  `<AppData>/players`, Statistik, Voreinstellungen je Spielstärke, `notifier()->activeChanged()`),
  Dialog `playerdialog.*`. Die Wertung von `rated` liegt je Spieler unter `players/<id>/rated`;
  Tutor, Gegnerstärke und Bedenkzeit tauscht `players::setActive()` beim Spielerwechsel.
  `GameSettings::load()` füllt `playerName`/`playerTag`/`Site` aus dem aktiven Profil.
- **Matches und Turniere** (Menü Spielen, 0.1.37): `events.*` (Partie, Match, Rundenturnier nach
  Berger, Schweizer System mit Backtracking ohne Wiederholungen, Tabelle mit Buchholz und
  Sonneborn-Berger; JSON + PGN in `<AppData>/events`), Dialoge `eventsdialog.*`. Das Fenster
  startet die Partie als Mensch gegen Mensch mit `GameSettings::whiteName/blackName/extraTags`
  und trägt das Ergebnis in `onGameEnded` ein (`finishEventGame`).

`tools/puzzletool` (nicht im normalen Build) prüft Aufgabendateien mit dem Matt-Löser;
`tools/make-mate-puzzles.py` wählt aus der Lichess-Datenbank aus.

## Engines

Mitgeliefert und aus dem Quelltext gebaut (`engines/`, siehe [engines/README.md](../engines/README.md)):
Stockfish (GPL-3), Arasan (MIT), Toga II (GPL-2+), Fruit 2.1 (GPL-2+), Glaurung 2.2 (GPL-3), Rodent IV (GPL-3), Phalanx XXV (GPL-2+), Sjeng 11.2 (GPL-2+), GNU Chess (GPL-3, nicht unter
Windows), Viridithas (AGPL-3, nur mit Rust), Texel (GPL-3), Patricia (MIT, C++20), Tarrasch Toy
Engine (MIT, `mbchess_port.h` ersetzt die Windows-Aufrufe). Crafty (XBoard-Protokoll, `xboard.cpp` in
der Engine-Bibliothek) wird nicht mitgeliefert: der Build lädt den Quelltext und kompiliert ihn
nur für den eigenen Gebrauch, der Installer lässt ihn aus (Lizenz erlaubt keine Weitergabe).

Ponder (`GameSettings::ponder`, nur Mensch gegen Engine mit voller Stärke, UCI-Engines mit
Option `Ponder`): nach dem Engine-Zug startet `GameManager::startPondering()` ein `go ponder`
auf den erwarteten Zug (aus `bestmove … ponder`, sonst dem zweiten Zug der Hauptvariante,
`m_ponderNode`/`m_ponderMove`). `startEngineSearch()` schickt bei einem Treffer `ponderhit`
(`UciEngine::ponderHit()`), sonst wird die Ponder-Suche verworfen und neu gesucht. Während
des Ponderns ist `m_searchNode` −1: Info-Zeilen und ein `bestmove` der Ponder-Suche gehen ins
Leere, „Sofort ziehen“ betrifft sie nicht.

Endspiel-Datenbanken (`src/app/tablebases.*`): Syzygy-Ordner für die Engines (`SyzygyPath`),
Gaviota-Ordner für Texel (`GaviotaTbPath`) und für mbChess selbst: `src/libs/gaviota`
(Probecode von Miguel A. Ballicora in `gtb/`, C, MIT; `gaviotatb.h` als C++-Schicht mit
`mbc::Position`, eine globale Tabellenmenge hinter einem Mutex). Die Statuszeile zeigt in der
Analyse das Ergebnis bei bis zu 5 Steinen.

Engine-Benchmark (`src/app/benchmark.*`, `benchmarkdialog.*`, `benchmarkwindow.*`): `BenchmarkRunner`
spielt ein Rundenturnier (Kreismethode, 12 feste Eröffnungen, jede mit beiden Farben), je Partie
zwei frisch gestartete Engines mit gleichen Bedingungen (Zeit, Threads, Hash, kein eigenes Buch,
optional Elo-Begrenzung), eigene Uhr mit Zeitüberschreitung, Ende nach Regeln oder nach 500 Halbzügen.
Zuschauen: der Runner meldet `positionChanged` und `searchInfo`, liefert `currentGame()` (mit
Bewertungen an den Zügen), `clockMs()` und `thinkingSide()`. `MainWindow` (`m_watching`) setzt den
`GameManager` auf `setSuspended(true)`, kopiert die Partie nach `m_game`, stellt die eigene Uhr auf die Restzeiten, sperrt Brett und Eingabe und
beendet dafür die eigene Partie; eine eigene neue Partie oder das Laden einer Partie schaltet das
Zuschauen ab. Zwischen zwei Partien wartet der Runner dann 3 s statt 0,3 s.
Engine gegen Engine im Hauptfenster: der `GameManager` hat eine zweite `UciEngine` für Schwarz,
`engineFor(Farbe)` wählt die Engine, `GameSettings::EngineVsEngine` mit `engine2Path`.

GameManager (`src/app/gamemanager.*`, seit 0.1.11): hält die Partie (`game()`), die Einstellungen,
beide Engines, die Uhr, Eröffnungsbuch und Chessbook und führt den Spielablauf (wer am Zug ist,
Engine-Suche, Buchzüge, Partieende, Rücknahme, Aufgabe, ungesicherte Daten). Er kennt kein
Fenster: `MainWindow` hört auf seine Signale (`changed`, `engineOutputChanged`, `movePlayed`,
`gameEnded`, `playerNamesChanged`, `engineError`, `statusMessage`, `chessbookProgress`) und ruft
seine Funktionen auf (`startGame`, `loadGame`, `usePosition`, `applyMove`, `takeBack`, …).
`MainWindow::m_game` ist nur ein kurzer Name (Referenz) für `m_gm->game()`.

Engine-Analyse (`src/app/engineanalysis.*`): eigene `UciEngine` mit `go infinite`, MultiPV
(Einstellung `analysis/lines`), Engine aus `analysis/engine`. `MainWindow::updateAnalysis()` läuft
am Ende von `updateView()` und übergibt Startstellung + Züge bis zum angezeigten Knoten; gleiche
Stellung = keine neue Suche. Ab Tiefe 10 wird die Bewertung an den Knoten geschrieben, wenn dort
keine tiefere steht (Bewertungen aus PGN ohne Tiefe bleiben). `analysisAllowed()` sperrt die
Analyse in laufenden Partien und beim Zuschauen im Benchmark.

Brett-Editor (`src/app/boardeditordialog.*`): `BoardWidget::setEditMode(true)` schaltet die
Zugeingabe ab; Figuren werden mit `QDrag` (MIME `application/x-mbchess-piece`: „Figur [Quellfeld]“)
zwischen Brett und `PiecePalette` bewegt, das Brett meldet `positionEdited`. `Position` hat dafür
`setPiece`, `setSideToMove`, `setCastlingRights` (gekappt auf `possibleCastlingRights()`),
`setEnPassantSquare` (nur passende Felder), `setMoveCounters`, `isValid`; `inCheck()` verträgt
eine Stellung ohne König. Die übernommene Stellung startet über `GameManager::usePosition()` als
Analysebrett (`m_positionSetUp`: „Neue Partie“ bietet „von der Stellung auf dem Brett“ angehakt an).

Mattsuche (`src/app/matesearchdialog.*`): eigene `UciEngine`, MultiPV 4 für Nebenlösungen.
Stockfish bekommt `go mate N` (`GoParameters::mate`) und hört selbst auf; andere Engines suchen mit
`go infinite`, bis Zeile 1 ein Matt ≤ N meldet, dann noch bis Tiefe +4 oder 3 s (kürzeres Matt,
Zeilen festigen sich). Beendet sich die Engine, werden ihre `info string ERROR`-Zeilen gezeigt.
`MainWindow::confirmEndGame()` fragt vor Editor, Mattsuche und FEN nach, wenn eine Partie läuft;
die Mattsuche macht die Partie zum Analysebrett (`toAnalysisBoard()`).

DGT-Brett (`src/libs/dgt`, nur mit Qt Serial Port; sonst `MBCHESS_HAVE_DGT` nicht gesetzt):
`dgtprotocol.*` nach dem DGT-Protokollpapier 1.2.1 (Befehle, Nachrichten, Figurencodes, Feld 0 = a8,
Empfänger als Zustandsautomat), `dgt::Board` (QSerialPort 9600 8N1; Reset, Trademark, Version,
Board-Dump, Update-Modus; Stellung gilt 300 ms nach dem letzten Feld-Update als ruhig;
Auto-Drehung bei verdrehter Grundstellung), `dgt::Scanner` (Ports, VID 045B und Bluetooth zuerst,
Probe im Thread mit blockierendem QSerialPort; auch Wiederverbinden läuft nur über die Probe,
damit ein hängendes Bluetooth-`open()` die Oberfläche nie blockiert). Keep-alive: `Board` fragt alle
4 s die Seriennummer ab; ohne jede Antwort nach drei Anfragen gilt die Verbindung als verloren.
`MainWindow::dgtWatch()` (Timer 2 s) probt neu erschienene Anschlüsse und, wenn das Brett an
sein soll, alle 6 s den gespeicherten. `dgtStartupCheck()` läuft in `main()`; der Startbildschirm
(`splashscreen.*`, `startup::progress()`) wartet darauf höchstens 4 s. `MainWindow::onDgtBoardChanged()` spielt den Zug,
dessen Stellung genau der Brettstellung entspricht, `updateDgtStatus()` zeigt Übereinstimmung,
den auszuführenden Gegnerzug oder die Zahl abweichender Felder. Einstellungen `dgt/enabled`,
`dgt/port`, `dgt/autoScan`, `dgt/orientation`. Test ohne Brett: Pseudo-Terminal als Brett-Simulator
(Python `os.openpty`), Port-Name direkt im Dialog/Einstellung.

Endspiel-Datenbanken (`src/app/tablebases.*`, `tablebasedialog.*`): Einstellungen
(`tablebases/use`, `tablebases/folder`, Vorgabe `datafolders::syzygyFolder()`), Liste der 145
Tabellen mit 3–5 Steinen, Bestandsprüfung. `applyToEngine()` setzt beim `optionsKnown` die
UCI-Option `SyzygyPath`, falls die Engine sie hat; für Crafty bietet `xboard.cpp` eine virtuelle
Option `SyzygyPath`, die `tbpath <Ordner>` und `egtb` sendet. Der Pfad steckt in der
Buch-Signatur des Hauptfensters, eine Änderung startet die Engine also neu. Der Downloader
(`QNetworkAccessManager`, daher `QT += network`) lädt Datei für Datei als `.part`, prüft die
Magic Bytes (WDL `71 e8 23 5d`, DTZ `d7 66 0c a5`), benennt dann um und versucht bei Fehlern die
anderen Server; vorhandene Dateien werden übersprungen. Ein eigener Spiegel lässt sich mit der
Umgebungsvariable `MBCHESS_SYZYGY_URL` voranstellen.

Engine-Verwaltung (Menü „Engines“, `src/app/enginemanager.*`, `enginedialog.*`): Liste aus den
Engines im Ordner plus vom Benutzer hinzugefügten, eigener Anzeigename und die UCI-Optionen der
Engine (von der Engine erfragt, nur geänderte Werte gespeichert, beim Start vor dem ersten
`isready` gesetzt). Spielstärke, Kerne, Hash und Bücher setzt weiterhin mbChess selbst.

Das Programm sucht Engines nur im Ordner `engines` neben dem Programm (eine Ebene tief,
`mbc::engine::findEngines()`); andere Engines wählt der Benutzer von Hand.
