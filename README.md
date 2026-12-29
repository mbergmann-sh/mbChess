# mbChess

**Das vielseitige, freie Schachprogramm für Windows 10/11, Linux, macOS, Raspberry Pi und Android.**
*The versatile free chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android.*

mbChess ist in C++/Qt geschrieben und steht unter der GPL (Version 3 oder neuer). Es spielt und
analysiert mit freien UCI-Engines (Stockfish 19 und Stockfish (dev), Arasan, Fruit, Toga II, GNU Chess, Viridithas, Texel,
Patricia, Rodent IV, Phalanx, Sjeng und weitere werden mitgebaut, eigene UCI-Engines lassen sich einbinden), bringt eine
Schachschule für Einsteiger und viele Trainingsmodi mit und spielt mit dem elektronischen
**DGT SmartBoard**. Das Programm spricht Deutsch und Englisch.

![mbChess mit Engine-Analyse, Pfeilen und Bewertungsgraph im hellen Design](docs/screenshots/mbchess-analyse.png)

## Plattformen

| System | Paket | DGT SmartBoard (USB) |
| --- | --- | --- |
| Windows 10/11 (64 Bit) | Installer Deutsch/Englisch (Qt Installer Framework) | ✅ getestet |
| Linux: Debian 12+, Ubuntu 24.04+ und Derivate (x86_64) | `.deb` und `.tar.gz` | ✅ getestet |
| macOS ab 10.15 Catalina | `.dmg` (nicht von Apple signiert) | ✅ getestet |
| Raspberry Pi 4/400/5 (Raspberry Pi OS 64 Bit, arm64) | `.deb` und `.tar.gz`, auf dem Pi gebaut | ✅ getestet auf einem Raspberry Pi 400 |
| Android 13 bis 16 (Tablet und Smartphone, arm64) | `.apk` | ✅ getestet (USB-OTG) auf Lenovo Tab M10 und Motorola moto g67 |

Das DGT SmartBoard (USB) wurde vom Autor auf Windows, Linux, macOS, einem Raspberry Pi 400 und
unter Android (Tablet Lenovo Tab M10 TB125FU, Smartphone Motorola moto g67) erfolgreich getestet.
Die DGT-Unterstützung entstand mit
freundlicher Unterstützung durch die Firma Digital Game Technology, Niederlande.

<img src="docs/screenshots/mbchess-android-moto.png" alt="mbChess auf dem Smartphone (moto g67): Partie gegen Stockfish 19 mit DGT-Brett" width="300">

*mbChess auf dem Smartphone (Motorola moto g67, Hochformat): Partie gegen Stockfish 19, das
DGT-Brett hängt per USB-OTG dran.*

## Was mbChess kann

- **Spielen** gegen jede UCI-Engine (Farbe, Spielstärke, CPU-Kerne, Hash, Bedenkzeit mit
  Inkrement, Ponder), Mensch gegen Mensch, Engine gegen Engine, Blitzschach, fertige Gegner vom
  Anfänger bis zum Meister, **Wertungspartien** mit eigener Elo-Zahl, **Partie mit Tutor**,
  **Schach960** (Fischer-Random), Engine-Turniere sowie Matches und Turniere unter Spielern.
- **Analysieren** mit einer Analyse-Engine (bis 5 Zeilen), Pfeilen auf dem Brett,
  Bewertungsgraph, **Partie-Analyse** einer ganzen Partie, **Eröffnungsbaum**, Mattsuche,
  Syzygy- und Gaviota-Endspieltabellen.
- **Partien und Datenbanken**: PGN mit Varianten, Kommentaren und `[%eval]`, große
  Partiesammlungen, Brett-Editor, FEN, ChessBase-Bücher (CTG) und -Datenbanken (CBH),
  Diagramme als PNG/PDF.
- **Eröffnungen**: PolyGlot-Bücher (`.bin`), ein eingebautes Buch, „Chessbooks“ aus eigenen
  PGN-Sammlungen, 11 mitgelieferte Repertoires zum Erklären und Üben.
- **Lernen und Trainieren**: Schachschule mit 47 animierten Kapiteln und rund 300 Übungen,
  Matt in 1 bis 3, über 2.300 Taktikaufgaben in 22 Themen, Endspiele, Partien von Meistern,
  Durchhalten, Brett und Gedächtnis, Notation lesen (animierte Beispiele und Übungen),
  Blindschach, Fehler-Repertoire, Aufgaben-Wertung. Den Kurs gibt es auch als Buch
  „Lerne Schach mit mbChess“ (PDF, deutsch und englisch) mit einem Glossar von über 110 Schachbegriffen
  und Eröffnungen, von FEN und PGN bis zur Spanischen Partie.
- **Online** auf FICS und Lichess (Board API), gegen ein anderes mbChess im WLAN oder Internet,
  Einladung per E-Mail.
- **DGT SmartBoard** über USB oder Bluetooth Classic, mit automatischer Erkennung und
  Wiederverbindung.
- **Aussehen und Klang**: über 180 Brettthemen und fast 60 Figurensätze, helles System-Design
  oder „Dunkles Design“, Zuggeräusche und Zugansagen (eigene Stimmen mit der Sprachaufnahme).
- **Handbuch** auf Deutsch und Englisch als PDF und (Windows) als CHM-Hilfe mit F1.

## Neu in 1.0.2

- **Remis gegen ein anderes mbChess**: Spielt auf Ihrer Seite eine Engine, bleibt ein Remisangebot des
  Gegners einige Züge lang gültig. Bisher verfiel es mit dem nächsten Zug, und die Annahme kam oft nicht an.
- **Neue Verbindung**: Beim Anbieten, Beitreten und Anmelden wird der Nachrichtenverlauf geleert; steht noch
  die letzte Online-Partie auf dem Brett, wird es zurückgesetzt.
- **Port belegt**: Ist der Port 16016 schon vergeben (zum Beispiel durch WinUAE mit `slirp_ports=16016`), nimmt
  mbChess beim Anbieten den nächsten freien ab 16018 und zeigt ihn an.
- Handbuch: Hinweise zu WinUAE mit SLIRP berichtigt.

## Neu in 1.0.1

- **Revanche gegen ein anderes mbChess**: Möchte der Gegner eine Revanche, fragt mbChess in einem
  Fenster nach (Annehmen oder Ablehnen). Bisher stand das nur im Nachrichtenfeld, und die neue Partie
  begann erst nach einem Klick auf **Revanche**.

## Neu in 1.0.0

Gegenüber 1.0.0-rc2 nur Fehlerkorrekturen, keine neuen Funktionen:

- **Lange Partien mit Engines**: Sjeng stürzte ab, wenn eine Partie mit mehr als 300 Halbzügen auf
  einmal übergeben wurde. GNU Chess (ab etwa 810 Halbzügen) und Rodent IV (ab etwa 800) bekamen
  nur einen Teil der Züge und rechneten an einer alten Stellung, auch die Zugspeicher von Phalanx und
  Sjeng sind jetzt groß genug. Geprüft bis 2.400 Halbzüge.
- **Dreifache Stellungswiederholung**: Nach einem Doppelschritt des Bauern zählt das
  En-passant-Feld nur noch, wenn der Schlagzug wirklich möglich ist. Das Remis wurde sonst zu spät
  erkannt; in einer Netzpartie gegen mbChess AMIGA konnte die Partie auf einer Seite schon zu Ende sein
  und auf der anderen nicht.
- **FICS und Lichess**: Dreifache Wiederholung und 50-Züge-Regel beenden die Partie nicht mehr von
  selbst, denn dort muss das Remis beansprucht werden. Wiederholte Stellungs- und
  Statusmeldungen des Servers nehmen den eigenen, gerade gesendeten Zug nicht mehr zurück.
- **Eigener Server**: Eine Verbindung, die sich nicht als mbChess meldet, blockiert den Platz nur noch
  10 statt 40 Sekunden.
- **PGN**: „12. ... Sf6“ (Punkte mit Leerzeichen) und „e.p.“ hinter einem Zug werden gelesen; vorher ging der
  Rest der Partie verloren.
- **Bau unter Windows**: Der g++ 13.1 von Qt stürzte beim Übersetzen von Stockfish ohne AVX2 ab
  („internal compiler error“ in `search.cpp`), das Programm für ältere Prozessoren fehlte dann. Der
  betroffene Optimierungsschritt ist dort abgeschaltet; außerdem versucht der Bau jede Engine, die
  nicht übersetzt, ein zweites Mal ohne ihn.
- **FEN**: Stellungen mit mehr als 16 Figuren einer Farbe werden abgelehnt, ein unmögliches
  En-passant-Feld wird weggelassen.

## In English

mbChess is a free (GPL-3.0-or-later) chess program written in C++/Qt for Windows 10/11, Linux,
macOS, Raspberry Pi and Android, in German and English. It plays and analyses with free UCI
engines that are built along with it (Stockfish 19 and Stockfish (dev), Arasan, Fruit, Toga II, GNU Chess, Viridithas,
Texel, Patricia, Rodent IV, Phalanx, Sjeng and more; any other UCI engine can be added), reads and writes PGN databases,
uses PolyGlot and ChessBase opening books and Syzygy/Gaviota tablebases, has ready-made opponents
of every strength, rated games, Chess960, engine tournaments, game analysis, an opening tree,
a tutor, a chess school for beginners, many training modes
(mates, tactics, endgames, openings, master games) and online play on FICS and Lichess.
The **DGT SmartBoard** (USB) was successfully tested by the author on Windows, Linux, macOS and a
Raspberry Pi 400 and on Android (Lenovo Tab M10 tablet, Motorola moto g67 phone). Build instructions below are in German; the
[manual](docs/manual) is available in both languages.

<details>
<summary><b>Alle Funktionen im Detail</b> (zum Aufklappen)</summary>

> Enthalten sind die Bibliotheken `chesscore` (Zuggenerator,
> FEN, SAN/UCI, Partiebaum mit Varianten), `pgn` (Lesen/Schreiben mit Varianten, Kommentaren,
> NAGs und `[%eval]`) und `engine` (UCI-Protokoll), Unit-Tests und das Programm: Brett in
> Holzoptik mit Maus- und Tastatureingabe, Partie gegen Stockfish oder jede andere UCI-Engine
> (Farbwahl Weiß/Schwarz/Zufall, Spielstärke, CPU-Kerne, Hash), Schachuhr mit Bedenkzeit und
> Inkrement, PGN laden und speichern, FEN setzen/kopieren, Zug zurücknehmen, Aufgeben,
> Deutsch/Englisch.
>
> Andockbare Fenster (Uhr, Engine, Notation, Bewertung; Menü „Ansicht“, Anordnung wird
> gespeichert). Die Notation zeigt Varianten und Kommentare; ein Klick auf einen Zug oder in den
> Bewertungsgraphen springt dorthin, Pfeiltasten/Pos1/Ende blättern. Ohne Engine und Uhr
> (Analyse, geladene PGN) wird ein Zug mitten in der Partie zur Variante; Kontextmenü: Variante
> hochstufen, ab hier löschen, Kommentar bearbeiten. In einer Partie gegen die Engine kann man
> zurückblättern, gezogen wird aber nur am Ende. Die Bewertungen der Engine werden an den Zügen
> gespeichert und als `[%eval]` in die PGN geschrieben. Die Notation ist eine Zugliste (ein Zug
> pro Zeile: Nummer, Weiß, Schwarz); Kommentare und Varianten stehen in eigenen Zeilen.
>
> Partiedatenbanken: Eine PGN-Datei mit mehreren Partien erscheint im Fenster „Partien“ (Liste mit
> Spielern, Elo, Ergebnis, Zügen, ECO, Datum, Turnier, Ort; sortierbar, Suchfeld). Doppelklick
> oder Enter lädt eine Partie, Strg+Bild↑/Bild↓ blättert durch die (gefilterte) Liste. Große Dateien
> (60.000 Partien, 16 MB in wenigen Sekunden) werden im Hintergrund eingelesen; die Partie selbst
> wird erst beim Öffnen gelesen.
>
> Engines: Stockfish 19, Stockfish (dev) (Entwicklungsversion), Arasan, Fruit, Toga II, Glaurung, GNU Chess, Viridithas, Texel, Patricia,
> Rodent IV (mit Persönlichkeiten), Phalanx, Sjeng und die Tarrasch Toy Engine liegen im Quelltext in
> `engines/` und werden mitgebaut (Netze lädt der Build einmalig herunter). Crafty (XBoard)
> lädt der Build als Quelltext herunter und kompiliert es nur für den eigenen Gebrauch (Lizenz
> verbietet die Weitergabe, daher nicht im Installer). Das Programm sucht
> Engines nur im Ordner `engines` neben dem Programm; siehe [engines/README.md](engines/README.md).
> Menü „Engines → Engines verwalten“: weitere Engines hinzufügen und entfernen, umbenennen und
> die Optionen jeder Engine einstellen (werden bei jedem Start übergeben).
> „Neue Partie“ → Gegner „Engine gegen Engine“: zwei Engines spielen mit den übrigen
> Einstellungen (Stärke, Kerne, Hash, Bedenkzeit, Bücher) gegeneinander.
> Menü „Datei → Benchmarks → Engine-Turnier“: die ausgewählten Engines spielen ein Rundenturnier
> unter gleichen Bedingungen (Vorgabe 5 min + 3 s, jede Eröffnung mit beiden Farben); vorher und
> während des Laufs wird die erwartete Dauer angezeigt, Fortschritt und Abbruch in der
> Statusleiste, Tabelle (Sieger hervorgehoben) und alle Partien mit Dauer im Ergebnisfenster,
> Partien als PGN speicherbar. Wahlweise (Vorgabe an, auch im Menü umschaltbar) läuft die aktuelle
> Benchmark-Partie auf dem Brett mit, samt Spielernamen, Uhren, Engine-Ausgabe, Notation und
> Bewertungsgraph; eigene Züge sind dann gesperrt, zurückblättern geht.
> Menü „Engines → Engine-Analyse“ (Alt+F2, auch in der Werkzeugleiste): eine wählbare Engine
> („Analyse-Engine“) rechnet ohne Zeitlimit an der Stellung auf dem Brett und zeigt 1 bis 5
> Zeilen („Analyse-Zeilen“, MultiPV); sie folgt jedem Zug und jedem Blättern. Die Bewertung der
> besten Zeile wird am Zug gespeichert (Bewertungsgraph, PGN). Während einer laufenden Partie
> gegen Engine oder Uhr ist die Analyse gesperrt; eine beendete Partie wird zum Analysebrett.
> Menü „Partie → Stellung aufbauen“ (Strg+E, Werkzeugleiste): Brett-Editor mit Figurenleisten
> oben (Schwarz) und unten (Weiß) im eingestellten Figurensatz; Figuren per Drag & Drop oder
> Figur wählen und Felder anklicken; vom Brett ziehen oder Rechtsklick entfernt, Strg+Ziehen
> kopiert. Zugrecht Weiß/Schwarz/vom Programm bestimmt (wer im Schach steht, sonst Weiß),
> Rochaderechte, En passant, Zugnummer, FEN-Zeile, Laden/Speichern als .fen, laufende Prüfung
> der Stellung. Die übernommene Stellung steht als Analysebrett im Hauptfenster; „Neue Partie“
> bietet dann „Von der Stellung auf dem Brett aus spielen“.
> „Training → Schachschule“ (Strg+Umschalt+S): animierter Grundkurs für Einsteiger in 47 Kapiteln
> (Figuren und Regeln, Angriff und Verteidigung, Mattbilder, Taktik, Endspiele, Übungspartien)
> mit Lektionen, rund 300 Übungen und Fortschritt; eigene Kapitel im Ordner `Training/School`,
> geprüft mit `tools/check-school.py`. Der Tutor nennt taktische Motive mit Fachbegriffen
> (Gabel, Fesselung, Spieß, Abzugsschach, ersticktes Matt ...).
> Menü „Training“: „Matt finden“ (Matt in 1, 2, 3; über 2.100 Aufgaben aus der freien
> Lichess-Datenbank (CC0) und eigene, nach Schwierigkeit geordnet; mbChess verteidigt selbst mit
> seinem exakten Matt-Löser, falsche Züge werden abgewiesen; Tipp, Lösung, Fortschritt; weitere
> Aufgaben im Ordner `Training` neben dem Programm, auch Lichess-CSV-Dateien) und „Endspiele“
> (KDK, KTK, KLLK, KLSK gegen eine Engine mit Zuglimit, geprüft mit den Gaviota-Tabellen, falls
> vorhanden; König und Bauer gewinnen bzw. remis halten, geprüft mit der eingebauten KPK-Tabelle).
> „Training → Taktik“: über 2.300 Lichess-Aufgaben (CC0) zu 22 Themen (Gabel, Fesselung, Spieß,
> Abzug, Ablenkung, Opfer, Zwischenzug, Zugzwang, Bauern- und Turmendspiel …) oder gemischt; der
> Gegner spielt die Lichess-Lösung, nur der Lösungszug (oder ein Matt) zählt; verpatzte Aufgaben
> kommen nach drei anderen wieder; weitere im Ordner `Training` (`tactics*.txt`, Lichess-CSV).
> „Spielen → Partie mit Tutor“: In Partien gegen den Computer prüft eine eigene Engine (die
> Analyse-Engine, Vorgabe Stockfish) jeden Zug, bevor er gespielt wird, nach den verlorenen
> Gewinnchancen wie bei Lichess. Bei einem Fehler (einstellbar: Ungenauigkeit, Fehler, grober
> Fehler) erklärt der Tutor kurz, was der Gegner darauf spielt und was besser ist; Zurücknehmen,
> Tutor-Zug oder trotzdem spielen. Bei einem ganz groben Fehler zeigt er ein anderes Bild.
> „Training → Brett und Gedächtnis“ (eigenes Fenster, ohne Engine): Felder finden, Feldnamen
> nennen, Hell oder dunkel? (je 20 Felder gegen die Uhr, Bestzeit), Stellung merken (echte
> Stellungen in sechs Stufen von 3 bis 32 Figuren, aus dem Gedächtnis nachbauen), alle Schachs und
> Schläge finden, alle Züge finden.
> „Training → Notation lesen“ (eigenes Fenster): erklärte Beispiele (kommentierte Partien mit
> Varianten werden in Buchreihenfolge animiert vorgeführt, jeder Zug wird in Figur, Schlagen,
> Zielfeld, Schach, Bewertungszeichen und Engine-Zahl zerlegt), Zug ausführen, Zug aufschreiben,
> Zeichen deuten (je 10 Fragen gegen die Uhr, Bestzeit); eigene Beispiele im Ordner
> `Training/Notation`.
> „Training → Eröffnungen“: Repertoire üben (mitgeliefert: Italienisch mit Weiß, Caro-Kann mit
> Schwarz; eigene PGN-Dateien mit Varianten im Ordner `Training/Repertoire`) oder mit dem
> Eröffnungsbuch üben (eingestelltes PolyGlot-Buch oder das eingebaute). Der Gegner wählt seine
> Züge zufällig nach Gewicht aus dem Repertoire bzw. Buch, Züge außerhalb werden abgewiesen;
> Tipp, Lösung, gezählt werden fehlerfrei gespielte Linien.
> „Training → Partien von Meistern“ (eigenes Fenster): die Züge eines Meisters raten, Seite und
> Startzug wählbar. Eingebaut sind fünf berühmte Partien (Unsterbliche, Immergrüne, Opernpartie,
> Réti–Tartakower 1910, Ed. Lasker–Thomas 1912), jede eigene PGN-Datei geht auch. Der Meisterzug
> bringt 10 Punkte, ein anderer Zug bis zu 8, je nachdem, wie die Analyse-Engine ihn gegen den
> Meisterzug bewertet; ein Tipp zeigt die Figur und halbiert die Punkte. Bestergebnis je Partie.
> „Training → Durchhalten“: eine Partie gegen die stärkste vorhandene Engine (Stockfish zuerst) in
> voller Stärke, 1–10 s je Zug. Sie dauert, solange die Bewertung der Engine für den Spieler über
> −1/−2/−3/−5 Bauern bleibt; Rekord (durchgehaltene Züge) je Farbe und Grenze, nicht nach
> Zugrücknahme.
> „Spielen → Wertungspartie“: Jeder Spieler hat in mbChess eine eigene Elo-Wertung (Start 1200).
> Gegner ist eine Engine mit genau dieser Spielstärke (Texel zuerst, bis hinunter zu Anfängern
> kalibriert); Farbe und Bedenkzeit wählbar. Das Ergebnis ändert die Wertung nach der Elo-Formel
> (K = 40 in den ersten 20 Partien, dann 20). Zugrücknahme und Tutor sind aus; eine nicht beendete
> Partie zählt als verloren. Verlauf der letzten 50 Partien im Fenster.
> Menü „Training → Mattsuche“ (Strg+M, Werkzeugleiste): für jede Stellung auf dem Brett; Matt in
> höchstens N Zügen, Engine wählbar (Vorgabe Stockfish, der `go mate N` bekommt), Zeitlimit,
> wahlweise Nebenlösungen (MultiPV). Die Lösung lässt sich als Variante einfügen. Läuft eine
> Partie, fragen Brett-Editor, Mattsuche und „Stellung aus FEN“ vorher nach.
> DGT-Brett (Menü „Brett“, Strg+D, Werkzeugleiste mit eigenem Symbol für an und aus): USB-Bretter und
> gekoppelte Bluetooth-Classic-Bretter über den seriellen Anschluss (9600 8N1). Der Dialog
> „DGT-Brett einstellen“ sucht beim Öffnen selbst (Trademark/Version/Stellung abfragen), zeigt die
> Anschlüsse zur Auswahl und hat „Neu suchen (Re-Scan)“; Ausrichtung automatisch an der Grundstellung.
> Züge auf dem Brett werden gespielt, sobald das Brett 300 ms ruhig ist und genau ein legaler Zug
> passt; der Zug der Engine steht in der Statusleiste („bitte Sf6 auf dem Brett ziehen“). „Stellung
> vom DGT-Brett übernehmen“ öffnet den Brett-Editor mit den Figuren des Bretts. DGT Pegasus
> (nur Bluetooth LE) wird nicht unterstützt. Beim Programmstart prüft mbChess erst den gespeicherten
> Anschluss, dann „blind“ alle anderen; danach erkennt es Ein- und Ausstecken (neue Anschlüsse) und
> Ein- und Ausschalten (Abfrage alle 4 s, gespeicherter Anschluss alle 6 s) und verbindet sich
> selbst wieder (abschaltbar im DGT-Dialog).
> Startbildschirm mit Foto, Ladeschritten und Fortschrittsbalken (Menü „Ansicht → Startbildschirm
> anzeigen“, Einstellung `ui/splash`).
> Menü „Engines → Endspiel-Datenbanken“: Syzygy-Tabellen mit 3, 4 und 5 Steinen
> (WDL etwa 378 MB, mit DTZ etwa 939 MB) herunterladen, mit Fortschritt, Abbruch und Fortsetzen;
> Ordner `Syzygy` neben dem Programm (änderbar). Stockfish, Arasan, Viridithas, Texel, Patricia und
> Crafty nutzen sie automatisch, im Benchmark nur auf Wunsch (Vorgabe aus, wegen der Fairness).
> Gaviota-Tabellen (`*.gtb.cp4`, Ordner `Gaviota`) nutzt Texel; mbChess zeigt damit in der Analyse
> den Matt-Abstand bei bis zu 5 Steinen (`src/libs/gaviota`).
> Ponder: im Dialog „Neue Partie“ wählbar, die Engine rechnet in der Bedenkzeit des Menschen weiter.
>
> Sprachaufnahme (`tools/voicerecorder`, Qt 6): wird mitgebaut, wenn sie noch nicht existiert,
> und ist im Windows-Installer optional wählbar.
>
> Themen (Menü „Brett“): Standard ist ein graues Brett mit Figuren auf Holzscheiben; dazu das
> gezeichnete Holzbrett „mbChess (klassisch)“, 12 Bretter und 9 Figurensätze aus AmiChess
> sowie 173 Brettthemen und 49 Figurensätze aus Lucas Chess, in Untermenüs. Zuggeräusche und
> Zugansagen (Stimme Deutsch oder Englisch, automatisch nach Programmsprache), beides abschaltbar.
> Eigene Stimmen nimmt das Programm `tools/voicerecorder` (Qt 6) Wort für Wort auf, mit
> Abhören und Neuaufnahme, samt einer Begrüßung beim Programmstart (`welcome.wav`); sie erscheinen
> unter „Brett → Stimme“, siehe [tools/voicerecorder/README.md](tools/voicerecorder/README.md).
> Fenster-Design (Menü „Ansicht“): System oder „Dunkles Design“ (aus AmigaED 4). Option
> „Immer in Dame umwandeln“ im Dialog „Neue Partie“. Dort auch das Eröffnungsbuch (PolyGlot `.bin`,
> eingebaut ist ein eigenes Buch aus den benannten Eröffnungen von lichess) mit einstellbarer Tiefe
> sowie Chessbooks: Partiedatenbanken (PGN), aus denen mbChess wie Crafty ein Buch mit den
> Ergebnissen der Partien baut und daraus gut abschneidende Züge spielt. Eröffnungsbücher liegen
> im Ordner `Openings`, Datenbanken im Ordner `Chessbooks` neben dem Programm. Dazu das engine-eigene Buch (Fruit, Toga, GNU Chess; Arasan mit eigener Datei). Die erkannte
> Eröffnung (ECO-Code und Name, bei deutscher Oberfläche mit deutschem Namen) steht rechts in der
> Statusleiste. Werkzeugleiste; Fenstergröße, Position, Fensteranordnung und Optionen werden laufend gespeichert.
> Eigene Themen im Ordner `themes` neben dem Programm, Aufbau siehe `src/app/themes.h`
> (Werkzeuge in `tools/`).
>
> Start mit einer bestimmten Stellung: `mbchess --fen "<FEN>"`, mit einer PGN-Datei: `mbchess partie.pgn`

</details>

## Voraussetzungen

| System | Qt | Compiler |
| --- | --- | --- |
| Windows 10/11 | Qt 6.4 oder neuer (entwickelt mit 6.12), Kit *MinGW 64-bit* | MinGW-w64 (über den Qt-Installer oder MSYS2) |
| Linux (Debian 12 und neuer) | Qt 6.4+ (`qt6-base-dev qt6-svg-dev qt6-multimedia-dev qt6-serialport-dev qt6-tools-dev-tools qt6-l10n-tools`) oder Qt 5.15 (`qtbase5-dev libqt5svg5-dev qtmultimedia5-dev libqt5serialport5-dev qttools5-dev-tools`) | gcc ≥ 9 oder clang |
| macOS ab 10.15 Catalina | Qt 5.15 (Catalina) oder Qt 6 (neuere macOS) | Xcode / clang |
| Raspberry Pi 4/400/5 mit Raspberry Pi OS 64 Bit (Bookworm und neuer) | Qt 6.4+ (dieselben Pakete wie unter Debian) | gcc |

C++17 ist erforderlich. Gebaut wird mit **qmake**.

**Raspberry Pi:** gebaut wird direkt auf dem Pi, genau wie unter Debian (`sh tools/install-build-deps.sh`,
dann qmake und `make -j4`). Die Engines werden automatisch mit NEON übersetzt (`MBCHESS_ENGINE_CPU=neon`).
Der erste Build dauert auf einem Pi 400 deutlich länger als auf einem PC; `qmake CONFIG+=installer`
erzeugt danach `mbchess_<Version>~<System>_arm64.deb` und `mbChess-<Version>-<System>-aarch64.tar.gz`.
Das DGT-Brett erscheint dort wie unter Linux als `/dev/ttyACM0`.

**Debian/Ubuntu:** `sh tools/install-build-deps.sh` zeigt, welche Pakete zum Bauen fehlen
(Compiler, Qt 6, curl, git, dpkg-dev usw.), und installiert sie nach Rückfrage mit `sudo apt`
(`-y`: ohne Rückfrage, `--check`: nur anzeigen). Viridithas braucht Rust 1.93 oder neuer; das
haben die Distributionen noch nicht, deshalb bietet das Skript an, Rust mit rustup für den
eigenen Benutzer zu installieren (`--no-rust`: ohne, dann fehlt nur Viridithas).

**Qt Multimedia** ist optional und wird für Zuggeräusche und Zugansagen gebraucht. Unter Windows nachinstallieren
über das Qt-Wartungsprogramm (*Qt 6.x → Zusätzliche Bibliotheken → Qt Multimedia*). Fehlt es, baut
qmake mbChess ohne Klänge und meldet das.

**Qt Serial Port** ist optional und wird für DGT-Bretter gebraucht (Qt-Wartungsprogramm: *Qt 6.x →
Zusätzliche Bibliotheken → Qt Serial Port*). Fehlt es, baut qmake mbChess ohne DGT-Unterstützung und
meldet das; der Menüpunkt erklärt es dann.

## Bauen

Am besten in einem eigenen Build-Ordner:

```sh
mkdir build && cd build
qmake ../mbChess.pro
make -j8            # Windows/MinGW: mingw32-make -j8
make check          # Unit-Tests ausführen
```

Beim ersten Bauen werden auch die Engines kompiliert (einige Minuten) und ihre neuronalen
Netze heruntergeladen (etwa 125 MB, dafür wird `curl` benutzt). Ohne Engines: `qmake CONFIG+=no_engines ../mbChess.pro`.

Das Programm liegt danach in `build/bin/` (`mbchess`, `mbchess.exe` bzw. `mbChess.app`).
In Qt Creator einfach `mbChess.pro` öffnen und das passende Kit wählen.

Aus einem Git-Checkout baut das Projekt genauso. `.gitignore` schließt nur die Build-Ordner
im Wurzelverzeichnis aus (`/build*/`, `/bin/`, `/lib/`), Quellordner gleichen Namens weiter
unten (z.B. `engines/texel/lib/`) gehören ins Repository. `git status --ignored` zeigt, ob
etwas fehlt. `.gitattributes` hält Shell-Skripte und Makefiles auch unter Windows auf LF.

### Testversionen für Beta-Tester

Seit 0.1.20 läuft jeder Build 42 Tage (6 Wochen) ab seinem ersten Start; jede neue Version
startet ihre eigenen 6 Wochen. Beim ersten Start weist mbChess darauf hin, in der letzten Woche
erinnert es, danach nennt es nur noch die Download-Adresse und beendet sich. Einstellbar in
`common.pri` oder beim Aufruf von qmake. Seit 1.0.0-rc1 steht `MBCHESS_BETA_DAYS` in
`common.pri` auf 0: Release Candidates und die fertige Version laufen ohne Ablaufdatum. Für
weitere Beta-Builds:

```sh
qmake MBCHESS_BETA_URL=https://example.org/mbchess/ ../mbChess.pro   # Download-Adresse in den Hinweisen
qmake MBCHESS_BETA_DAYS=42 ../mbChess.pro                             # Testversion mit 6 Wochen Ablauf
```

Versionsreihenfolge (Update-Suche, Android-Versionscode, Debian-Paket):
1.0.0-beta1 < … < 1.0.0-beta29 < 1.0.0-rc1 < 1.0.0-rc2 < 1.0.0 < 1.0.1 < 1.0.2. Die Release-Version ist 1.0.2.

### Windows-Installer

Nach einem Release-Build baut `install\make-installer.bat <Build-Ordner>` zwei Installer
(Deutsch und Englisch) mit dem Qt Installer Framework nach `install/output/`. Alternativ
als letzter Build-Schritt: `qmake CONFIG+=installer`. Einzelheiten in
[install/README.md](install/README.md).

### Debian-Paket (Linux)

Unter Linux baut `qmake6 CONFIG+=installer` (bzw. `make` danach) neben dem `.tar.gz` auch ein
Debian-Paket `install/output/mbchess_<Version>~<System>_amd64.deb` im **Quellordner** (nicht im Build-Ordner), z. B. `mbchess_0.1.34~debian13_amd64.deb` oder `mbchess_0.1.34~ubuntu24.04_amd64.deb`; das System liest das Skript aus `/etc/os-release`, `--no-distro` lässt es weg (Skript `tools/make-deb.py`, braucht
`dpkg-deb`; mit `dpkg-dev` werden die Abhängigkeiten aus den Programmen ermittelt, fehlt es,
bietet das Skript `tools/install-build-deps.sh` an). Wer das Paket installiert, braucht nichts
davon: `apt` installiert alle Bibliotheken, die mbChess braucht, selbst mit. Von Hand:

```
python3 tools/make-deb.py --build-dir <Build-Ordner>       # --install-deps: vorher Pakete prüfen
sudo apt install ./install/output/mbchess_<Version>~<System>_amd64.deb
```

Das Paket installiert nach `/opt/mbChess` (Programm, Engines ohne Crafty, Sprachaufnahme,
Handbücher, Datenordner für alle beschreibbar), legt `mbchess` und `mbchess-voicerecorder` in
`/usr/bin` an und trägt mbChess ins Anwendungsmenü ein. Ohne `.deb`: `CONFIG+=no_deb`.

### macOS-Disk-Image (Catalina und neuer)

Auf dem Mac baut `qmake CONFIG+=installer` (bzw. `make` danach) das Disk-Image
`install/output/mbChess-<Version>-macos10.15-<Architektur>.dmg` (Skript `tools/make-macos-dmg.py`):
Es kopiert `bin/mbChess.app`, lässt Crafty weg, legt die Handbücher (PDF) in die App, holt mit
`macdeployqt` die Qt-Frameworks hinein, signiert ad hoc (kein Apple-Entwicklerkonto nötig) und
packt alles mit `hdiutil` zusammen mit einem Verweis auf „Programme“ und einer Kurzanleitung.
Von Hand:

```sh
python3 tools/make-macos-dmg.py --build-dir <Build-Ordner> --qt-bin-dir ~/Qt/5.15.2/clang_64/bin
```

Für **Catalina (10.15)** das Kit **Qt 5.15** (*macOS*, `clang_64`) mit Xcode 12.4 nehmen; Qt 6.5
und neuer laufen erst ab macOS 11. Die Engines baut clang mit SSE4.1 (`MBCHESS_ENGINE_CPU=sse41`),
weil viele Catalina-Macs von 2012/2013 kein AVX2 haben; auf neueren Macs schneller:
`qmake MBCHESS_ENGINE_CPU=avx2`. Viridithas braucht Rust (`rustup`), sonst wird es übersprungen.
Die Sprachaufnahme braucht Qt 6 und fehlt mit Qt 5.15. Unter macOS liegen die Datenordner
(`Openings`, `Chessbooks`, `Syzygy`, `Gaviota`, `Training`, `themes`) in
`~/Library/Application Support/mbChess/`, weil die App selbst nicht beschreibbar sein soll.

### Downloadseite

`website/` enthält die Downloadseite (PHP, mit Download-Zähler). Sie wird
einmal hochgeladen, danach kommen neue Builds von Hand in `builds/windows/`,
`builds/linux/` bzw. `builds/macos/`. Unter Linux packt `qmake CONFIG+=installer` den Build als
`install/output/mbChess-<Version>-<System>-<Architektur>.tar.gz` (`x86_64`, auf dem Raspberry Pi `aarch64`). Einzelheiten in
[website/README.md](website/README.md).

## Aufbau

```
mbChess.pro          Hauptprojekt (TEMPLATE = subdirs)
common.pri           gemeinsame Einstellungen: C++17, Qt-Versionsprüfung, Ausgabeordner
src/libs/chesscore/  Regeln, Zuggenerator, FEN, SAN/UCI, Partie (ohne GUI)
src/libs/pgn/        PGN lesen und schreiben
src/libs/engine/     UCI-Engines über QProcess, Engine-Suche im Ordner engines
engines/             freie Engines im Quelltext mit Build-Schritten (engine.pri, <name>.pro)
src/libs/compat/     Hilfsfunktionen für Unterschiede zwischen Qt 5.15 und Qt 6
src/app/             Programm (Qt Widgets)
translations/        Deutsch/Englisch (Qt Linguist)
tests/               Unit-Tests (Qt Test)
docs/                Architektur-Notizen, Handbuch (docs/manual: PDF und CHM, Quelle in docs/manual/src)
install/             Installer und Pakete (Windows: Qt Installer Framework, Linux: .deb/.tar.gz, macOS: .dmg)
docs/screenshots/    Bilder für diese README
website/             Downloadseite
```

Weitere Bibliotheken: `src/libs/book` (Eröffnungsbücher), `src/libs/dgt` (DGT-Brett), `src/libs/net` (FICS, Lichess),
`src/libs/gaviota` (Gaviota-Tabellen); die Planung steht in [docs/ARCHITEKTUR.md](docs/ARCHITEKTUR.md).

## Übersetzungen

Quelltexte im Code sind englisch, die deutsche Übersetzung steht in `translations/mbchess_de.ts`.
Nach Änderungen an Texten im Code:

```sh
lupdate -no-obsolete src/app/app.pro     # .ts-Dateien aktualisieren
linguist translations/mbchess_de.ts      # übersetzen
```

Die `.qm`-Dateien werden beim Bauen automatisch erzeugt und ins Programm eingebettet.

## Lizenz

GNU General Public License, Version 3 oder neuer, siehe [LICENSE](LICENSE).
