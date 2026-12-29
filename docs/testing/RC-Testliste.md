# mbChess – Testliste bis zum Release Candidate

Stand: 1.0.2 (29. Dezember 2026). Angelegt mit 1.0.0-beta11; ab jetzt keine neuen Funktionen mehr, nur noch Fehler beheben. Die Turnier-Zeilen in Abschnitt 9 kamen mit beta29 dazu.

## So benutzt du die Liste

Jede Zeile ist ein Prüfpunkt. Hake ihn je Gerät ab, sobald er dort klappt (`[x]`). Was nicht klappt, bekommt eine Fehlernummer (F1, F2, …) und kommt unten in die Fehlertabelle.

**Wer testet:**

| Zeichen | Bedeutung |
|---|---|
| **A** | automatisch: `tools/rc-smoke.py` (siehe Abschnitt 1) erledigt das auf jedem Desktop-System |
| **C** | kann ich in der Cloud unter Linux prüfen (Build, Qt 5.15, Unit-Tests, Xvfb) |
| **M** | musst du selbst auf deinen Geräten testen (Hardware, Installer, Netz, Bedienung) |

**Geräte-Spalten:** Win = Windows 10/11 mit Installer · Mac = macOS Catalina mit .dmg · Deb = Debian/Ubuntu mit .deb · Pi = Raspberry Pi 400 mit .deb · Tab = Lenovo TB125FU (Android) · Moto = moto g67 (Android). „–“ heißt: gibt es auf dem Gerät nicht.

Ein Punkt gilt als bestanden, wenn er sich **zweimal hintereinander** gleich verhält. Bei Abstürzen bitte Log mitschicken (Windows: Ausgabe von `mbChess.exe` aus der Konsole, Linux/macOS: Terminal, Android: `adb logcat -s mbChess`).

---

## 1. Automatische Smoke-Tests (A)

Nach jedem Build auf **jedem Desktop-System** einmal laufen lassen:

```
python3 tools/rc-smoke.py --build <Build-Ordner>
```

Windows (Qt-Creator-Build, MinGW): `python tools\rc-smoke.py --build build\Desktop_Qt_6_12_0_MinGW_64_bit_Release` (Programmstart-Test zusätzlich mit `--app`, er benutzt dann deine echten Einstellungen).

Der Lauf dauert ein paar Minuten und legt im Build-Ordner `rc-smoke/` an: `rc-smoke-report.md` (Übersicht), je Test ein Log und `engine-matches.pgn` mit allen Partien (lässt sich in mbChess öffnen).

| Was wird geprüft | Test |
|---|---|
| Alle Unit-Tests (Schachregeln, PGN, Bücher, UCI/XBoard, DGT-Protokoll, Netz/Vereinsserver, Rangliste, Notation) | `tests/tst_*` |
| Jede mitgebaute Engine startet, antwortet, spielt legale Züge, findet Matt in 1, en passant | `tst_match engineBasics` |
| Engines spielen gegeneinander (jede gegen ihre Nachbarin, beide Farben), kein Hänger, kein illegaler Zug, kein Absturz | `tst_match roundRobin` |
| Stärke-Begrenzung: volle Stärke schlägt dieselbe Engine auf Minimal-Elo (mind. 3 aus 4) – der Fehler aus beta10 | `tst_match strengthLimit` |
| Programm startet (`--version`, Hauptfenster ohne Bildschirm auf Deutsch und Englisch, 12 s ohne Absturz) | `rc-smoke.py` |

Optionen: `--full` = jede Engine gegen jede (dauert lange, gut über Nacht) · `--only Stockfish` · `--movetime 200` · `--games 4`.

| Smoke-Test bestanden | Win | Mac | Deb | Pi |
|---|---|---|---|---|
| `rc-smoke.py` ohne Fehler | [ ] | [ ] | [ ] | [ ] |
| `rc-smoke.py --full` einmal über Nacht | [ ] | [ ] | [ ] | [ ] |
| Stockfish 19 **mit Netz** dabei und in `engineBasics` grün (siehe 4.1) | [ ] | [ ] | [ ] | [ ] |

In der Cloud (C) prüfe ich vor jeder Zip: Build mit Qt 6.4 **und** Qt 5.15, alle Unit-Tests, `tst_match` mit Stockfish 16/Fruit/Glaurung aus Ubuntu. Stockfish 19 kann ich dort nicht bauen (Netz-Download gesperrt).

---

## 2. Installation, Start und Deinstallation (M)

| Prüfpunkt | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|
| Paket entsteht beim Bauen (Win: deutscher + englischer Installer in `install/output`; Mac: .dmg; Linux: .deb + tar.gz mit Distro-/Pi-Namen; Android: APK in `install/output`) | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Installation auf einem Rechner **ohne Qt** (frisches Benutzerkonto oder VM) | [ ] | [ ] | [ ] | [ ] | – | – |
| Installer: Willkommensseite mit Foto rechts, Schrittliste links, Lizenz, Ziel `C:\mbChess` | [ ] | – | – | – | – | – |
| Installer-Komponenten einzeln ab-/anwählbar: UCI-Engines, PDF-Handbuch, Sprachaufnahme, Lehrbuch | [ ] | – | – | – | – | – |
| Überinstallieren einer älteren Beta klappt, Einstellungen/Spieler bleiben erhalten | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| .deb zieht fehlende Abhängigkeiten nach (`sudo apt install ./mbchess_….deb`) | – | – | [ ] | [ ] | – | – |
| .dmg: Gatekeeper-Hinweis (unsigniert) lässt sich wie in der Anleitung umgehen | – | [ ] | – | – | – | – |
| Startmenü/Programm-Icon/.desktop-Eintrag vorhanden und mit richtigem Symbol | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Erststart: Beta-Hinweis, Startbildschirm, Visitenkarte, kein Absturz | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Ordner „Openings“, „Chessbooks“, „themes“ werden angelegt und gelesen | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Deinstallation entfernt das Programm (Win: Uninstaller; Deb: `apt purge` entfernt /opt/mbChess) | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Plattformtext „Windows 10/11, Linux, macOS, Raspberry Pi und Android“ in Über-Fenster, Splash, Installer | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |

## 3. Oberfläche, Sprache und Darstellung

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Sprache Deutsch ↔ Englisch umschalten: alle Menüs, Dialoge, Statuszeile übersetzt, keine englischen Reste im deutschen Programm | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Design „System“ und „Dunkles Design“: alles lesbar, Menüüberschriften sichtbar (kein `addSection`-Effekt) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Figuren- und Brett-Themes wechseln, Brett drehen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Fensteraufteilung: Docks verschieben, „Fensteraufteilung zurücksetzen“ | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Hochformat/Querformat, Hamburger-Menü, Trenner mit dem Finger ziehbar, Dialoge passen auf den Bildschirm (OK erreichbar) | M | – | – | – | – | [ ] | [ ] |
| Schriftgrößen auf Android passend (keine winzigen/riesigen Texte) | M | – | – | – | – | [ ] | [ ] |
| Hauptfenster startet ohne Absturz in DE und EN | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 4. Engines

### 4.1 Mitgelieferte Engines

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Alle gebauten Engines erscheinen in „Engines verwalten“ (Stockfish, Stockfish (dev), Arasan, Fruit, Toga, GNU Chess, Glaurung, Texel, Patricia, Tarrasch, Viridithas, Rodent IV, Phalanx, Sjeng …) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Stockfish (dev) meldet sich als „Stockfish dev-20261130-…“ und spielt eine Partie (Mensch gegen Engine und Engine gegen Stockfish 19) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Jede Engine: Start, legale Züge, Matt in 1 | A | [ ] | [ ] | [ ] | [ ] | – | – |
| Jede Engine: eine kurze Partie im Programm gegen dich (Android: alle Engines aus der APK starten) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| **Stockfish 19 mit Netz** (`nn-1a298aa575a0.nnue`, ebenso Viridithas `viridithas.nnue.zst`): Netzdatei wird beim Bauen geladen und liegt neben der Engine; Engine-Fenster zeigt keine „NNUE not found“-Meldung; Bewertung plausibel | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Stockfish 19: Netz fehlt (Datei umbenennen) → verständliche Meldung statt Absturz | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Crafty: wird nur benutzt, wenn installiert (nicht mitgeliefert) | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Eigene UCI-Engine hinzufügen und wieder entfernen | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Anzahl Kerne (Threads) und Hash einstellen wirkt (Engine-Fenster zeigt es) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |

### 4.2 Spielstärke, Pondern, Engine gegen Engine

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Stärke-Begrenzung (UCI_Elo) macht die Engine messbar schwächer | A | [ ] | [ ] | [ ] | [ ] | – | – |
| Neue Partie mit 1600 Elo gegen Stockfish: spielt sichtbar schwächer als volle Stärke | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| EvE Stockfish gegen Glaurung: Statusmeldung „beide volle Stärke“, Stockfish gewinnt meistens (beta10-Fix) | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| EvE Stockfish gegen Glaurung, danach neue EvE-Partie Stockfish gegen Crafty: Crafty zieht (beta12-Fix F1) | M | [ ] | [ ] | [ ] | [ ] | – | – |
| EvE zweier begrenzbarer Engines (Stockfish/Arasan) mit Elo-Limit: beide begrenzt | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Rechner **ohne AVX2** (z. B. EliteBook 8570w, i7-3740QM): alle Engines spielen, mbChess nimmt die `-compat`-Fassungen (beta15-Fix F2); auf neuem PC mit `MBCHESS_NO_AVX2=1` ebenso | M | [ ] | – | [ ] | – | – | – |
| Absturzmeldung einer Engine nennt Code und Grund (z. B. 0xC000001D) und die letzten Engine-Zeilen | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Gegner aus „Spielen“ (Anfänger mit Erwachsenen-Namen, Wertungspartie, Blitz 3+0/3+2/5+0/5+3) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Pondern an: Engine denkt in deiner Zeit, kein Zeitverlust, „Zug jetzt!“ funktioniert | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Pondern (Grundfunktion `go ponder` / `ponderhit`) | A | [ ] | [ ] | [ ] | [ ] | – | – |
| Zurücknehmen, Aufgeben, Remis, Zeitüberschreitung, Matt/Patt/3-fach/50 Züge werden richtig gewertet | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Engine-Benchmark (Datei > Benchmarks) läuft durch, Abbrechen klappt, Rangliste stimmt | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Engine-Turnier (Spielen-Menü) läuft durch, PGN speichern | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Chess960: Start, Rochade, Engine spielt mit | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Engine-Matches im Kreuz (`rc-smoke.py --full`) | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 5. Eröffnungsbücher, Chessbooks, Datenbanken

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Eingebautes Buch (beta8): Engine spielt die ersten Züge aus dem Buch, Eröffnungsname wird angezeigt | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Eigene PolyGlot-.bin im Ordner „Openings“ (z. B. deine privaten Fritz-Bücher) wird gefunden und benutzt | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Chessbook (PGN im Ordner „Chessbooks“) wird wie ein Buch benutzt | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| ChessBase-CTG-Buch (Book2017/Fritz 14/RybkaII) öffnen | M | [ ] | [ ] | [ ] | [ ] | – | – |
| PGN laden/speichern (Umlaute in Namen, Kommentare, Varianten, Pfeile `[%cal]`) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| ChessBase-Datenbank (.cbh) öffnen, Partien blättern | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Datenbank bearbeiten (Partie ändern, löschen, speichern) | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Eröffnungsbaum-Dock zeigt Zugstatistik | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| PGN, PolyGlot, CTG/CBH-Lesen, Notation (Unit-Tests) | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 6. Analyse, Endspieldatenbanken

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Partieanalyse (Fritz-Stil): farbige Erklärungen, ?!/?/??, „!“ für einzige Züge, Bericht | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Alternativen auf eigenem Brett nachspielen (Strg+Umschalt+R) | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Analyse einer langen Partie (80+ Züge) läuft durch, Abbrechen klappt | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Syzygy herunterladen/einbinden, Ergebnis unter dem Brett | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Gaviota-Ergebnis bei ≤5 Steinen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Stellung aufbauen, FEN kopieren/einfügen, Mattsuche | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Diagramm als PNG/PDF, Diagramm in die Zwischenablage | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Rechte Maustaste: Pfeile und Markierungen | M | [ ] | [ ] | [ ] | [ ] | – | – |

## 7. DGT SmartBoard

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| USB: Brett wird beim Start gefunden, Stellung „stimmt mit der Partie überein“ | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| COM-Port von Hand wählen (Windows) | M | [ ] | – | – | – | – | – |
| Bluetooth Classic | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Partie gegen Engine nur am Brett: eigene Züge erkannt, Engine-Zug angezeigt und nachgezogen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Sonderfälle am Brett: Rochade, en passant, Umwandlung, Schlagen, falscher Zug → Hinweis | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Brett abziehen und wieder anstecken während einer Partie | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| DGT in einer Online-Partie (FICS/Lichess/eigener Server) | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| DGT-Protokoll (Unit-Test mit aufgezeichneten Nachrichten) | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 8. Online: FICS, Lichess, eigener Server

Diese Funktionen sind bisher **nur gegen nachgebaute Testserver** geprüft.

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| FICS: als Gast und mit Konto anmelden, Partie suchen, spielen, Uhr läuft synchron | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Lichess: Token anlegen (Board API), Herausforderung spielen, Arena-Turnier beitreten, gefolgte Spieler sehen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Lichess: Blitz-Seek klappt (war offen) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Eigener Server im **gleichen WLAN**: Partie anbieten, auf zweitem Gerät per Suche beitreten | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Eigener Server über das **Internet** (Portweiterleitung 16016 im Router), Beitritt per Adresse + Code | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Einladung per E-Mail öffnet das Mailprogramm mit Adresse, Port, Code, Download-Link | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Webcam-Bild zwischen zwei mbChess (echte Kamera) | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Verbindung bricht ab (WLAN aus) → verständliche Meldung, kein Hänger | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Netzprotokolle gegen Testserver (Unit-Tests) | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 9. Vereinsserver, Spieler und Rangliste

Bisher nur mit drei Programmen **auf einem Rechner** geprüft. Jetzt zwischen echten Rechnern:

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Firewall-Abfrage beim ersten Server-Start (Windows: privates Netz zulassen), TCP 16018 und UDP 16019 offen | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Rechner A = Server, Rechner B/C = Client: Server wird automatisch gefunden (UDP-Broadcast) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Server-Adresse von Hand eintragen, wenn die Suche nichts findet | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Neuer Spieler auf A erscheint auf B (mit Foto); Änderung auf B kommt auf A an | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Gleichnamige Spieler werden beim ersten Abgleich verknüpft | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Ergebnisse/Turniere (Events) werden abgeglichen, Rangliste auf allen Rechnern gleich | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Zweiter Server einschalten → Sicherheitsabfrage („Client werden“/„Übernehmen“) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Server ausschalten/abstürzen lassen → anderer Rechner übernimmt, alter Server wird beim Neustart Client | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Löschen eines Spielers kommt überall an | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Tägliche Sicherung `club/backups` auf allen Rechnern, Export/Import-Datei als Ausweg | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Falsches Vereinspasswort → abgelehnt, keine Daten | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Android: Server wird gefunden (Broadcast kann dort blockiert sein – dann Adresse von Hand) | M | – | – | – | – | [ ] | [ ] |
| Rangliste als Balkendiagramm (Strg+Umschalt+L), Export | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Spielerverwaltung und Visitenkarte (Foto, neu, löschen) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Turnier (beta29): neues Schweizer-System-Turnier mit Gästen (Gast…, CSV-Import), Startliste nach Elo/DWZ | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Turnier: Rundenblatt – Ergebnisse inkl. +:-/-:+/-:- eintragen, nächste Runde wird ausgelost; Farben/Gegner tauschen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Turnier: Nachmeldung, Zurückziehen, Pause; Feinwertungen umstellen; Tabelle/Fortschrittstabelle/Grafik | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Turnier: Export PDF-Bericht, Paarungsliste, HTML, CSV (Excel/LibreOffice), TRF, PGN, PNG | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Turnier: Partie mit „Spielen“ auf dem DGT-Brett, Ergebnis und PGN (Runde, Brett, Elo, Verein) kommen an | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Turnier über Vereinsserver: zwei Bretter an zwei Rechnern gleichzeitig, „läuft an …“, Ergebnisse auf beiden, gleiche nächste Runde | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Abgleich, Übernahme, Konflikte (Unit-Tests) | A | [ ] | [ ] | [ ] | [ ] | – | – |

## 10. Training, Notation lesen, Schachschule, Tutor

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Matt finden, Taktik, Endspiele, Brett und Gedächtnis, Durchhalten, Partien von Meistern: je eine Aufgabe lösen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Aufgaben-Wertung und „Fehler wiederholen“ | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Eröffnungen: „Erklären und durchspielen“ (DE- und EN-Kommentare), „Als Weiß/Schwarz üben“ | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Notation lesen: animierte Beispiele + die drei Übungen | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Blindschach (Figuren ausblenden), Züge ansagen (Sprache) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Schachschule: alle 47 Kapitel öffnen sich, Animationen laufen (Springer, en passant), Übungen lösbar | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Fortschritt bleibt nach Neustart erhalten; „Fortschritt zurücksetzen“ | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Tutor: Bild links, „Hast du gekifft?!“ bei groben Fehlern, nennt Taktiken | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Schachschule-Inhalte (Prüfskript `tools/check-school.py`) | C | | | | | | |

## 11. Handbuch, Lehrbuch, Hilfe

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| F1 / Hilfe > Handbuch öffnet das richtige Handbuch (Win: CHM, sonst PDF im Standardbetrachter), in der eingestellten Sprache | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Handbuch beschreibt den aktuellen Stand (Versionsnummer, neue Kapitel Rangliste/Vereinsserver/Wachhalten/Notation) | M | [ ] | [ ] | [ ] | [ ] | – | – |
| Lehrbuch-PDF (DE/EN) installiert und aus dem Programm erreichbar | M | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Über-Fenster: Version, Lizenz, Credits (DGT-Dank), Testversion läuft bis … | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Update-Prüfung findet eine neuere Version auf der Website | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Handbuch und Lehrbuch bauen ohne Fehler (`tools/build-manual.py`, `tools/school-book/run.sh`) | C | | | | | | |

## 12. Gerät wach halten, Uhr, Ton

| Prüfpunkt | Wer | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|---|
| Ansicht > „Gerät während einer Partie wach halten“: Bildschirm bleibt während einer langen Partie an (Energiesparzeit z. B. auf 1 Minute stellen) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Nach Partieende geht der Bildschirm wieder normal aus | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Ausgeschaltet: Bildschirm geht wie gewohnt aus | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Schachuhr: Bedenkzeit + Inkrement, Zeitüberschreitung | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Töne/Sprachausgabe, Sprachaufnahme-Programm (optional installiert) | M | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |

## 13. Belastung und Langzeit (M)

| Prüfpunkt | Win | Mac | Deb | Pi | Tab | Moto |
|---|---|---|---|---|---|---|
| Programm 2 Stunden mit EvE-Partien laufen lassen (Benchmark „Partien verfolgen“), danach Speicherverbrauch im Taskmanager ähnlich wie am Anfang | [ ] | [ ] | [ ] | [ ] | [ ] | – |
| Viele Neustarts hintereinander (Spiel beginnen, beenden) ohne Hänger | [ ] | [ ] | [ ] | [ ] | [ ] | [ ] |
| Android: App in den Hintergrund und zurück während einer Partie, Bildschirm drehen | – | – | – | – | [ ] | [ ] |
| Android: „Beenden“ beendet sauber, Neustart stellt Einstellungen wieder her | – | – | – | – | [ ] | [ ] |

---

## Kriterien für den Release Candidate

1. `rc-smoke.py` auf Windows, macOS, Debian und Raspberry Pi ohne Fehler.
2. Alle **M**-Punkte der Abschnitte 2, 4, 7 und 9 auf mindestens Windows, einem Linux und dem Tablet abgehakt.
3. Keine offenen Fehler der Klasse „Absturz“ oder „Datenverlust“.
4. Für das RC-Paket: `MBCHESS_VERSION = 1.0.0-rc1` und `MBCHESS_BETA_DAYS=0` (kein Ablaufdatum) in `common.pri`, Handbuch neu gebaut.

## Cloud-Ergebnis 1.0.0-rc1 (8. Dezember 2026)

Geprüft unter Ubuntu 24.04 (Linux x86-64) ohne Bildschirm:

| Was | Ergebnis |
|---|---|
| Build Qt 6.4.2, alles inkl. Engines | fehlerfrei; Stockfish, Stockfish (dev) und Viridithas fehlen nur, weil die Cloud keine Netz-Dateien laden darf (für den Test: Stockfish 16 aus apt) |
| Build Qt 5.15 (`CONFIG+=no_engines`) | fehlerfrei, alle 10 Testprogramme grün (tst_match: Engine-Grundtests mit den Qt-6-Engines) |
| `rc-smoke.py` (Qt 6) | **grün**: 9 Unit-Testprogramme (217 Tests, inkl. 22 Turnier-Tests tst_events), tst_match mit 13 Engines (Grundtests, Rundenturnier, Stärkebegrenzung Arasan/Rodent IV/Stockfish/Texel je 4 aus 4), Programmstart `--version` = 1.0.0-rc1, Fenster DE/EN |
| Schachschule `tools/check-school.py` | 47 Kapitel, 316 Übungen, 0 Fehler |
| Handbuch `tools/build-manual.py` | PDF + CHM, DE und EN, ohne Fehler |
| Versionsreihenfolge | 1.0.0-beta29 < 1.0.0-rc1 in Update-Suche, Android-Versionscode (100000029 → 100000091), Debian-Paket (`1.0.0~beta29` < `1.0.0~rc1`), Website |

Die **M**-Punkte (Geräte, Installer, DGT, Netz, Android) und die Turnier-Zeilen in Abschnitt 9 bleiben für dich auf den Geräten.

## Cloud-Ergebnis 1.0.0 (28. Dezember 2026)

Geprüft unter Ubuntu 24.04 (Linux x86-64) ohne Bildschirm:

| Was | Ergebnis |
|---|---|
| Build Qt 6.4.2 mit Engines | fehlerfrei; Stockfish, Stockfish (dev) und Viridithas fehlen nur, weil die Cloud keine Netz-Dateien laden darf |
| Build Qt 5.15 (`CONFIG+=no_engines`) | fehlerfrei |
| Unit-Tests | 9 Testprogramme, 221 Tests, mit Qt 6 und Qt 5.15 grün |
| Lange Partien (700, 1.500, 2.400 Halbzüge) | Sjeng, GNU Chess, Phalanx, Rodent IV, Fruit, Toga II, Glaurung, Crafty in Ordnung |
| Netzpartie gegen den Netzhelfer von mbChess AMIGA | bis zum Matt, Züge, Uhren und Ergebnis auf beiden Seiten gleich |

Offen auf den Geräten: Installer und Pakete für Windows, macOS, Raspberry Pi und Android.

## Fehlertabelle

| Nr. | Gerät | Abschnitt | Was passiert | Schritte | Schwere (Absturz/Datenverlust/Fehler/Kosmetik) | Behoben in |
|---|---|---|---|---|---|---|
| F1 | Win | 4.2 | Engine gegen Engine: nach Wechsel der schwarzen Engine (hier auf Crafty) zieht Schwarz nie, Uhr läuft | EvE-Partie, dann neue EvE-Partie mit anderer Engine für Schwarz | Fehler | 1.0.0-beta12 |
| F2 | Win (Laptop i7-3740QM) | 4 | Alle Engines „abgestürzt“ gleich beim Partiestart | Engines sind AVX2-Builds, Prozessor ohne AVX2 | Fehler | 1.0.0-beta15 |
| F3 | alle (Cloud-Test) | 4 | Phalanx denkt bei fester Zugzeit („st 1“) in verlorener Stellung über 15 s und zieht nicht; Rundenturnier-Test brach ab | tst_match Phalanx gegen Patricia | Fehler | 1.0.0-rc1 (XBoard-Engines bekommen nach 2× Zugzeit + 1 s ein „?“ = sofort ziehen) |
| F4 | alle (Cloud-Test) | 1 | tst_match: Rundenturnier mit 13 Engines dauert länger als die 5 Minuten, die QtTest einer Testfunktion erlaubt | rc-smoke.py | Fehler (nur Test) | 1.0.0-rc1 (Grenze 6 Stunden) |
| F5 | alle (Micha, Windows gegen mbChess AMIGA) | 3 | Netzpartie mbChess gegen mbChess: die Bewertungsgrafik zeigt die Bewertungen der Gegner-Engine nicht (nur Züge und Uhren gingen übers Netz) | Online > Partie anbieten, Gegner-Engine spielt | Fehler | 1.0.0-rc2 (Zug-Nachricht trägt optional "cp"/"mate"/"depth"; mbChess AMIGA zieht nach) |
| F6 | alle (Cloud-Test) | 4 | Sjeng stürzt in Partien über 300 Halbzüge ab; GNU Chess und Rodent IV rechnen ab etwa 800 Halbzügen an einer alten Stellung | sehr lange Partie als `position startpos moves ...` übergeben | Absturz | 1.0.0 |
| F7 | alle (Vergleich mit mbChess AMIGA) | 8 | Dreifache Wiederholung nach einem Doppelschritt zu spät erkannt | 1.e4 Sf6 2.Sf3 Sg8 3.Sg1 Sf6 4.Sf3 Sg8 5.Sg1 | Fehler | 1.0.0 |
| F8 | alle (Codeprüfung) | 8 | FICS/Lichess: wiederholte Servermeldung nimmt den eigenen Zug zurück; Partie endet hier ohne Remisanspruch | Remisangebot des Gegners, während der eigene Zug unterwegs ist | Fehler | 1.0.0 |
| F9 | alle (Codeprüfung) | 8 | Stumme Verbindung blockiert eine angebotene Partie 40 s | Verbindung zum Port ohne Anmeldung | Fehler | 1.0.0 (10 s) |
| F10 | alle (Codeprüfung) | 5 | PGN mit „12. ... Sf6“ oder „e.p.“: Rest der Partie fehlt | Datei öffnen | Datenverlust | 1.0.0 |
| F11 | Win (Bau mit Qt 6.12, MinGW 13.1) | 4 | Compiler stürzt bei stockfish-compat ab, das Programm für Prozessoren ohne AVX2 fehlt | mbChess.pro bauen | Fehler (Bau) | 1.0.0, Paket 2 |
| F12 | alle (Micha, gegen mbChess AMIGA) | 8 | Netzpartie mbChess gegen mbChess: Eine Revanche-Anforderung steht nur im Nachrichtenfeld, niemand wird gefragt | Partie beenden, Gegner klickt Revanche | Fehler | 1.0.1 |
| F13 | Win (Micha, gegen mbChess AMIGA) | 8 | Die Annahme eines Remisangebots kommt nicht an, wenn inzwischen eine Engine gezogen hat | Remis anbieten, die Gegenseite nimmt nach ihrem Zug an | Fehler | 1.0.2 |
| F14 | Win (Micha) | 8 | Bei einer neuen Verbindung bleiben Brett und Nachrichtenverlauf der alten Partie stehen | Partie beenden, neu beitreten oder anbieten | Fehler | 1.0.2 |
