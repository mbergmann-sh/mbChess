---
title: mbChess – Handbuch
subtitle: Version @VERSION@ „@CODENAME@“
author: Michael Bergmann
lang: de
---

# Willkommen bei mbChess

mbChess ist ein freies Schachprogramm für Windows 10/11, Linux, macOS, Raspberry Pi und Android. Sie
können damit gegen starke Schach-Engines und gegen Gegner jeder Spielstärke spielen, mit einem
Tutor an Ihrer Seite üben, Matt-, Taktik- und Endspielaufgaben lösen, Eröffnungen und das
Brettsehen trainieren, Partien nachspielen und analysieren, Engines gegeneinander antreten
lassen und mit einem elektronischen DGT-Brett spielen.

![Das Hauptfenster von mbChess mit einer geladenen Partie](images/main.png)

Das Wichtigste in Kürze:

- **Spielen** gegen eine Engine, gegen einen Menschen am selben Brett oder Engine gegen Engine
  zuschauen, mit Schachuhr, einstellbarer Spielstärke, Eröffnungsbuch und Chessbooks.
- **Fertige Gegner** im Menü Spielen: vom „Zufallszieher“ für die ersten Schritte über
  Vereinsspieler und Meister bis zu Gegnern mit eigenem Charakter.
- **Partie mit Tutor**: Ein Tutor schaut sich jeden Ihrer Züge an und meldet sich, bevor ein
  schlechter Zug gespielt wird.
- **Wertungspartien** mit einer eigenen Elo-Zahl, die mit Ihnen wächst.
- **Schachschule**: ein animierter Grundkurs in 47 Kapiteln für Einsteiger, von der Gangart des
  Königs bis zu Gabel, Fesselung, Opposition und ersten Übungspartien.
- **Training**: Matt in 1 bis 3, über 2.300 Taktikaufgaben nach 22 Themen, Eröffnungs-Repertoire,
  Partien von Meistern nachraten, Durchhalten gegen die stärkste Engine, Endspiele und
  Übungen für Brett und Gedächtnis.
- **Mitgelieferte Engines**: Stockfish 19, Stockfish (dev), Arasan, Fruit, Toga II, Glaurung, GNU Chess,
  Viridithas, Texel, Patricia, Rodent IV (mit Persönlichkeiten), Phalanx, Sjeng und die Tarrasch Toy Engine. Weitere UCI-Engines lassen sich
  hinzufügen.
- **Analyse** mit einer Engine, Bewertungsgraph, Varianten und Kommentaren.
- **Partiedatenbanken** im PGN-Format, auch mit zehntausenden Partien.
- **Brett-Editor** und **Mattsuche**.
- **Engine-Benchmark**: ein Rundenturnier der Engines unter gleichen Bedingungen.
- **Endspiel-Datenbanken**: Syzygy zum Herunterladen, Gaviota mit Matt-Abstand in der Analyse.
- **DGT-Bretter** über USB oder Bluetooth.
- Hunderte **Bretter und Figurensätze**, Zuggeräusche und **Zugansagen** auf Deutsch oder Englisch.

mbChess ist freie Software unter der GNU General Public License, Version 3 oder später.
Es wird ohne jede Gewährleistung geliefert.

# Installation und Programmstart

## Windows

Starten Sie den Installer `mbChess-<Version>-de-setup.exe` (Deutsch) oder
`mbChess-<Version>-en-setup.exe` (Englisch). Der Assistent schlägt den Ordner `C:\mbChess`
vor und bietet diese Komponenten an:

| Komponente | Inhalt | Vorgabe |
| --- | --- | --- |
| mbChess | das Programm mit Hilfe (CHM), Brettern, Figuren, Klängen und Trainingsaufgaben | immer |
| UCI-Schach-Engines | die mitgelieferten Engines, jede einzeln abwählbar | an |
| Sprachaufnahme | Programm zum Aufnehmen eigener Zugansagen | aus |
| Handbuch (PDF) | dieses Handbuch als PDF-Datei | aus |

Eine vorhandene Installation wird dabei ersetzt; Ihre Einstellungen, Wertungen und
Trainingsfortschritte bleiben erhalten. Deinstallieren können Sie mbChess über
„Einstellungen → Apps“ oder über „mbChess deinstallieren“ im Startmenü. Dort finden Sie auch
die „mbChess-Hilfe“.

## Linux und macOS

Für Debian, Ubuntu und davon abgeleitete Systeme gibt es auf der Download-Seite ein
Debian-Paket für Ihr System, z. B. `mbchess_<Version>~debian13_amd64.deb` für Debian 13 oder
`mbchess_<Version>~ubuntu24.04_amd64.deb` für Ubuntu 24.04. Installieren Sie es im Terminal mit

    sudo apt install ./mbchess_<Version>~debian13_amd64.deb

`apt` holt dabei die nötigen Qt-6-Bibliotheken gleich mit (Debian 12 und neuer, Ubuntu 24.04
und neuer). Das Programm liegt danach mit den Engines, der Sprachaufnahme, den Handbüchern
und den Ordnern `Openings`, `Chessbooks`, `Syzygy`, `Gaviota` und `Training` in `/opt/mbChess`;
diese Ordner dürfen alle Benutzer beschreiben, Sie können dort also ohne Administratorrechte
Bücher und Partiesammlungen ablegen. mbChess erscheint im Anwendungsmenü unter „Spiele“ und
lässt sich im Terminal mit `mbchess` starten (die Sprachaufnahme mit
`mbchess-voicerecorder`). Eine neue Version installieren Sie auf dieselbe Weise über die alte;
entfernen können Sie mbChess mit `sudo apt remove mbchess`. Einstellungen und Partien bleiben
dabei erhalten.

Für andere Linux-Systeme gibt es ein Archiv (`.tar.gz`) mit dem fertigen Programm und den
Engines; es braucht ebenfalls die Qt-6-Bibliotheken des Systems. Entpacken Sie es an einen
beliebigen Ort und starten Sie `mbchess` im entpackten Ordner `mbChess-<Version>`.

Für den Mac gibt es ein Disk-Image `mbChess-<Version>-macos10.15-x86_64.dmg` (macOS 10.15
Catalina oder neuer; auf Macs mit Apple-Chip läuft es über Rosetta 2). Öffnen Sie es per
Doppelklick und ziehen Sie `mbChess.app` auf den Ordner „Programme“. Weil die App nicht von
Apple beglaubigt ist, öffnen Sie sie beim ersten Mal mit gedrückter ctrl-Taste per Klick und
„Öffnen“; danach startet sie normal. Meldet macOS, die App sei „beschädigt“, hilft einmal im
Terminal `xattr -dr com.apple.quarantine /Applications/mbChess.app`. Die Engines stecken in der
App. Ihre eigenen Ordner `Openings`, `Chessbooks`, `Syzygy`, `Gaviota`, `Training` und `themes`
liegen unter macOS in `~/Library/Application Support/mbChess/` (im Finder: „Gehe zu → Gehe zum
Ordner…“). Eine neue Version ziehen Sie einfach über die alte; Einstellungen bleiben erhalten.

Alternativ bauen Sie mbChess aus dem Quelltext (Qt 6.4 oder neuer, unter macOS Catalina
Qt 5.15). Die Anleitung steht in der Datei `README.md` des Quelltexts. Unter Debian und Ubuntu
installiert `sh tools/install-build-deps.sh` vorher alle Pakete, die zum Bauen fehlen. Das Ergebnis liegt im
Ordner `bin` des Build-Ordners.

## Android (Tablet und Smartphone)

mbChess läuft auf Android 13 und neuer (getestet werden soll es auf dem Lenovo Tab M10 TB125FU
und dem Motorola moto g67). Installiert wird die Datei `mbChess-<Version>.apk`; Android fragt
dabei einmal, ob Apps aus dieser Quelle installiert werden dürfen. Die Engines sind in der App
enthalten (Crafty nicht).

Die Bedienung ist auf Fingerbedienung eingestellt: Ziehen Sie eine Figur oder tippen Sie erst
die Figur und dann das Zielfeld an. Im Hochformat steht das Brett oben über der ganzen Breite,
darüber die Uhr, darunter Notation, Engine, Bewertung und die anderen Fenster als Reiter. Drehen
Sie das Gerät quer, rücken Uhr und Fenster neben das Brett. Auf dem Smartphone stecken alle
Menüs hinter der Menü-Schaltfläche (drei Striche) ganz links in der Werkzeugleiste; auf dem
Tablet gibt es die normale Menüleiste.

Ihre Ordner `Openings`, `Chessbooks`, `Syzygy`, `Gaviota`, `Training` und `themes` liegen unter
Android in `Android/data/io.github.mbergmann_sh.mbchess/files/`. Am bequemsten füllen Sie sie,
indem Sie das Gerät per USB-Kabel an den PC anschließen (Dateiübertragung).

Ein DGT SmartBoard (USB) schließen Sie über einen USB-OTG-Adapter an. Android fragt beim
Einstecken, ob mbChess das Gerät verwenden darf; mit „OK“ verbindet sich mbChess von selbst.
DGT-Bretter per Bluetooth werden unter Android noch nicht unterstützt.

## Testversionen für Beta-Tester

Solange mbChess noch entwickelt wird, sind die verteilten Versionen Testversionen. Beim ersten
Start erscheint ein Hinweis, dass es sich um eine Entwicklerversion handelt, und bis wann sie
läuft: Jede Version läuft **sechs Wochen** ab dem ersten Start. In der letzten Woche erinnert
mbChess bei jedem Start daran, bald die aktuelle Version zu installieren; danach zeigt es nur
noch, wo es die neue Version gibt, und beendet sich.

Eine neue Version läuft wieder volle sechs Wochen. Einstellungen, Partien, Wertungen und
Engines bleiben beim Wechsel erhalten. **Hilfe → Über mbChess** zeigt, bis wann Ihre Version
läuft.

Release Candidates (zum Beispiel 1.0.0-rc1) und die fertige Version laufen ohne Ablaufdatum.
Sie zeigen beim Start keinen Hinweis; **Hilfe → Nach Updates suchen** findet trotzdem neuere
Versionen.

### Nach Updates suchen

Kennt Ihre Version die Adresse der Download-Seite, schaut mbChess einige Sekunden nach dem Start
einmal am Tag nach, ob es eine neuere Version für Ihr System gibt, und meldet jede neue Version
einmal, mit einem Knopf zur Download-Seite. **Hilfe → Nach Updates suchen…** fragt sofort nach,
**Hilfe → Beim Start nach Updates suchen** schaltet die tägliche Suche ab. Übertragen wird dabei
nur die Anfrage nach der neuesten Versionsnummer.

## Der Startbildschirm

Beim Start zeigt mbChess einen Startbildschirm mit Versionsnummer, dem gerade geladenen
Teil (Einstellungen, Bretter und Figuren, Engines und Bücher, Suche nach einem DGT-Brett)
und einem Fortschrittsbalken. Sie schalten ihn mit **Ansicht → Startbildschirm anzeigen**
ab und wieder ein.

## Kommandozeile

| Aufruf | Wirkung |
| --- | --- |
| `mbchess partie.pgn` | öffnet die PGN-Datei |
| `mbchess --fen "<FEN>"` | stellt die Stellung aus der FEN auf das Brett |

# Das Hauptfenster

Das Hauptfenster besteht aus dem Brett in der Mitte und mehreren Fenstern rundherum. Jedes
dieser Fenster lässt sich verschieben, an einen anderen Rand andocken, frei schweben lassen
oder schließen. Im Menü **Ansicht** schalten Sie sie wieder ein; **Ansicht →
Fensteranordnung zurücksetzen** stellt die ursprüngliche Anordnung her. Größe, Position und
Anordnung speichert mbChess selbst.

**Ansicht → Gerät während einer Partie wach halten** (an, wenn Sie es nicht ausschalten): Solange
mbChess spielt, gegen den Computer, über das Netz oder in einem Benchmark, bleibt der
Bildschirm an und das Gerät schläft nicht ein. So bricht etwa auf dem Tablet keine Partie ab,
weil es eingeschlafen ist. Nach der Partie gilt wieder die normale Energiesparregel.

| Fenster | Inhalt |
| --- | --- |
| **Brett** | die Stellung; darunter der Zustand der Partie und die FEN der Stellung |
| **Uhr** | Namen der Spieler und die Bedenkzeit; die Seite am Zug ist hervorgehoben |
| **Engine** | was die Engine gerade rechnet: Tiefe, Bewertung, Hauptvariante, Geschwindigkeit |
| **Training** | Aufgabe, Hinweise und Knöpfe einer Trainingsaufgabe (als Karteireiter neben „Engine“) |
| **Online** | Verbindung, Gesuche, Meldungen und Knöpfe einer Fernpartie (als Karteireiter neben „Engine“) |
| **Kamera** | in einer Partie gegen ein anderes mbChess das Bild des Gegners und Ihr eigenes (schwebend; **Online → Kamera-Fenster zeigen**) |
| **Notation** | die Züge der Partie mit Varianten und Kommentaren, darunter die Zugeingabe |
| **Bewertung** | der Bewertungsgraph der Partie |
| **Partien** | die Partienliste einer geöffneten Datenbank |

## Die Menüs

| Menü | Inhalt |
| --- | --- |
| **Datei** | Spieler und Visitenkarte, Rangliste der Spieler, Partien öffnen und speichern, Datenbank blättern, FEN, Benchmarks, Beenden |
| **Spielen** | Neue Partie, fertige Gegner, Blitzschach, Engine gegen Engine, Partie mit Tutor, Wertungspartie, Spieler herausfordern, Matches und Turniere, Rangliste der Spieler |
| **Training** | Schachschule, Matt finden, Taktik, Eröffnungen, Partien von Meistern, Durchhalten, Endspiele, Brett und Gedächtnis, Notation lesen, Mattsuche |
| **Online** | Fernpartien auf FICS, Lichess und gegen ein anderes mbChess (eigener Server, WLAN oder Internet), Einladung per E-Mail, Online-Fenster, Kamera-Fenster, Verbindung trennen |
| **Partie** | Zug zurücknehmen, Sofort ziehen, Aufgeben, durch die Partie blättern, Stellung aufbauen |
| **Engines** | Engine-Analyse, Analyse-Engine und -Zeilen, Engines verwalten, Endspiel-Datenbanken |
| **Brett** | Brett drehen, Koordinaten, Brettoptik, Figuren, Klänge, Stimme, DGT-Brett |
| **Ansicht** | Fenster ein- und ausblenden, Fensteranordnung, Fenster-Design, Startbildschirm |
| **Sprache** | Deutsch oder English |
| **Hilfe** | dieses Handbuch (F1), Über mbChess, Über Qt |

## Die Statusleiste

Die Statusleiste am unteren Rand ist in Abschnitte geteilt:

- **Status:** allgemeine Meldungen, etwa „Partie gespeichert“, „Buchzug“ oder „Der Tutor
  schaut sich deinen Zug an …“. Ohne Meldung steht hier „Bereit“.
- **Chessbook:** der Fortschritt beim Einlesen eines Chessbooks (nur während des Lesens).
- **Eröffnung:** der ECO-Code und der Name der Eröffnung, bei deutscher Oberfläche mit
  deutschem Namen. Der Tooltip zeigt den internationalen Namen.
- **Benchmark:** Fortschritt eines laufenden Engine-Benchmarks mit Knopf zum Abbrechen.
- **Spieler:** der Name des aktiven Spielers. Ein Klick darauf öffnet „Spieler und
  Visitenkarte“.
- **DGT:** der Zustand des DGT-Bretts, etwa „✓ stimmt mit der Partie überein“ oder „bitte Sf6
  auf dem Brett ziehen“.

Ist ein Text zu lang, wird er mit „…“ gekürzt; der Tooltip zeigt ihn vollständig.

## Die Werkzeugleiste

Die Werkzeugleiste enthält von links nach rechts: Neue Partie, Partie öffnen, Partie
speichern, Zug zurücknehmen, Sofort ziehen, Aufgeben, zum Anfang, einen Zug zurück, einen Zug
vor, zum Ende, Brett drehen, Engine-Analyse, Stellung aufbauen, Matt suchen, Zuggeräusche,
Zugansage und DGT-Brett. Die Symbole für Zuggeräusche, Zugansage und DGT-Brett zeigen, ob die
Funktion an oder aus ist.

# Eine Partie spielen

## Neue Partie

**Spielen → Neue Partie** (Strg+N) öffnet den Dialog für eine neue Partie. Schneller geht es
mit den fertigen Gegnern im selben Menü (Kapitel „Das Menü Spielen“).

![Der Dialog „Neue Partie“](images/newgame.png)

| Einstellung | Bedeutung |
| --- | --- |
| **Gegner** | Engine (Computer), Mensch (beide Seiten an diesem Brett) oder Engine gegen Engine |
| **Ihre Farbe** | Weiß, Schwarz oder Zufall |
| **Spieler** | wer spielt: einer der Spieler aus „Spieler und Visitenkarte“. Sein Name erscheint an der Uhr und in der gespeicherten PGN; der gewählte Spieler wird zum aktiven Spieler |
| **Engine** | der Gegner. „Andere Engine…“ wählt eine Programmdatei, „Verwalten…“ öffnet die Engine-Verwaltung |
| **Spielstärke** | von „Anfänger (etwa 1350 Elo)“ bis „Volle Spielstärke“ |
| **CPU-Kerne**, **Hash-Tabelle** | Rechenleistung und Speicher der Engine |
| **Engine denkt in Ihrer Bedenkzeit mit (Ponder)** | die Engine rechnet schon, während Sie überlegen, und zwar auf den Zug, den sie von Ihnen erwartet. Spielen Sie ihn, antwortet sie schneller und besser. Nur mit voller Spielstärke und bei Engines, die es können (Stockfish, Arasan, Texel, Fruit, Toga II, Glaurung, GNU Chess) |
| **Bedenkzeit** | „Ohne Uhr“ oder eine Bedenkzeit mit Inkrement, zum Beispiel 5 min + 3 s |
| **Immer in Dame umwandeln** | ein Bauer auf der letzten Reihe wird ohne Rückfrage zur Dame |
| **Von der Stellung auf dem Brett aus spielen** | die Partie beginnt mit der aufgebauten Stellung statt mit der Grundstellung |
| **Eröffnungsbuch und Chessbooks** | siehe Kapitel „Eröffnungsbücher und Chessbooks“ |

Bei „Engine gegen Engine“ wählen Sie eine Engine für Weiß und eine für Schwarz; Sie schauen
dann zu.

## Züge eingeben

Sie haben mehrere Möglichkeiten:

- **Klicken**: die Figur anklicken, dann das Zielfeld.
- **Ziehen**: die Figur mit gedrückter Maustaste auf das Zielfeld ziehen.
- **Tippen**: den Zug in das Feld unter der Notation schreiben und Enter drücken, in
  algebraischer Notation (`e4`, `Sf3`, `O-O`, `exd5`, `e8=D`) oder in UCI-Notation (`g1f3`).
  Die englischen Figurenbuchstaben (N, B, R, Q) gehen ebenfalls.
- **DGT-Brett**: den Zug auf dem elektronischen Brett ausführen (Kapitel „DGT-Brett“).

Bei einer Umwandlung fragt mbChess nach der Figur, außer „Immer in Dame umwandeln“ ist an.

## Während der Partie

| Befehl | Taste | Wirkung |
| --- | --- | --- |
| Partie → Zug zurücknehmen | Strg+Z | nimmt Ihren letzten Zug (und den Antwortzug der Engine) zurück |
| Partie → Sofort ziehen! | Leertaste | die Engine soll sofort ziehen |
| Partie → Aufgeben | – | gibt die Partie verloren |
| Brett → Brett drehen | Strg+R | dreht das Brett |

Sie können während der Partie mit den Pfeiltasten zurückblättern. Gezogen wird aber nur am
Ende der Partie; die Ende-Taste bringt Sie zurück.

Die Partie endet mit Matt, Patt, dreifacher Stellungswiederholung, der 50-Züge-Regel,
ungenügendem Material, Zeitüberschreitung oder Aufgabe. Danach wird das Brett zum
Analysebrett: Sie können Züge ausprobieren und die Engine-Analyse einschalten.

Befehle, die eine laufende Partie beenden würden (eine neue Stellung, der Brett-Editor, die
Mattsuche, eine Trainingsaufgabe, ein Benchmark auf dem Brett, das Beenden des Programms),
fragen vorher nach.

# Das Menü Spielen

Das Menü **Spielen** bietet neben „Neue Partie“ fertige Gegner, mit denen eine Partie mit einem
Klick beginnt. Farbe, Bedenkzeit, Kerne, Hash und Bücher übernimmt mbChess aus den
letzten Einstellungen von „Neue Partie“. Der Tooltip jedes Gegners beschreibt seine Spielweise
und nennt die Engine, die ihn spielt. Fehlt diese Engine, nimmt mbChess eine passende andere;
gibt es gar keine, ist der Gegner ausgegraut.

![Das Menü Spielen mit den Einsteiger-Gegnern](images/play.png)

## Einsteiger-Gegner

Für alle, die Schach gerade lernen oder wieder anfangen. Einsteiger-Gegner spielen ohne Uhr
und ohne Eröffnungsbuch; Sie haben also alle Zeit der Welt.

| Gegner | Stärke | Spielweise |
| --- | --- | --- |
| Zufallszieher | – | spielt irgendeinen regelgerechten Zug; zum Lernen, wie die Figuren ziehen und schlagen |
| Figurenjäger | etwa 200 Elo | schlägt, wann immer es geht, die wertvollste Figur zuerst, auch wenn sie gedeckt ist; zum Lernen, wie man Fallen stellt |
| Neuling | etwa 400 Elo | übersieht oft Drohungen, die nur einen Zug tief sind |
| Anfänger | etwa 600 Elo | schützt meist seine Figuren, übersieht aber Gabeln und Spieße |
| Freizeitspieler | etwa 850 Elo | greift gern an und macht menschliche Fehler |
| Fortgeschrittener Anfänger | etwa 950 Elo | spielt aktiv, verliert ab und zu eine Figur |
| Hobbyspieler | etwa 1200 Elo | solide; Fehler nur in längeren Varianten |

Zufallszieher und Figurenjäger spielt mbChess selbst, ohne Engine. Die übrigen spielen Texel
oder Patricia mit verminderter Stärke. Die Elo-Angaben wurden in Testturnieren gegen Texel
gemessen und sind Richtwerte.

## Gegen den Computer

| Gegner | Stärke |
| --- | --- |
| Gelegenheitsspieler | etwa 1600 Elo: kennt die Grundregeln der Strategie, übersieht aber noch Taktik |
| Vereinsspieler | etwa 1900 Elo: ein solider Vereinsspieler |
| Experte | etwa 2200 Elo: ein starker Vereinsspieler |
| Meister | etwa 2500 Elo: spielt wie ein Meister |
| Volle Spielstärke | die Engine mit voller Stärke: weit stärker als jeder Mensch |

Diese Gegner spielt Stockfish (ersatzweise Arasan oder Texel) mit begrenzter Spielstärke, mit
der Bedenkzeit und den Büchern aus „Neue Partie“.

## Gegner mit Charakter

| Gegner | Stärke | Spielweise |
| --- | --- | --- |
| Angriffsspieler | etwa 1800 Elo | spielt auf Königsangriff und opfert dafür Material (Patricia) |
| Positionsspieler | etwa 1800 Elo | spielt ruhig, verbessert seine Figuren und wartet auf Ihre Fehler (Arasan) |
| Materialist | etwa 1800 Elo | schnappt sich jeden Bauern, den er bekommen kann, und verteidigt ihn (Texel) |
| Klassiker | etwa 2600 Elo | eine klassische Engine der 2000er-Jahre ohne neuronales Netz, mit voller Stärke: klares, prinzipientreues Schach (Fruit, Toga II oder Glaurung) |
| Wie Tal | etwa 2000 Elo | opfert für den Angriff und liebt wilde Verwicklungen (Rodent IV) |
| Wie Morphy | etwa 2000 Elo | schnelle Entwicklung, offene Linien, Angriff (Rodent IV) |
| Wie Kasparow | etwa 2000 Elo | dynamisch, immer auf der Suche nach der Initiative (Rodent IV) |
| Wie Fischer | etwa 2000 Elo | klares, aktives, klassisches Schach (Rodent IV) |
| Wie Karpow | etwa 2000 Elo | kleine Vorteile, langsam ausgepresst (Rodent IV) |
| Wie Petrosjan | etwa 2000 Elo | verhindert jedes Gegenspiel und verteidigt zäh (Rodent IV) |

Die sechs „Wie …“-Gegner spielt die Engine Rodent IV mit einer ihrer Persönlichkeiten. Rodent
bringt 38 davon mit (Dateien im Ordner `engines/rodent/personalities`); in „Engines verwalten“
lässt sich jede über die Option „Personality“ einstellen.

## Blitzschach

**Spielen → Blitzschach** startet sofort eine Blitzpartie mit 3+0, 3+2, 5+0 oder 5+3 (Minuten
pro Spieler + Sekunden Zuschlag pro Zug), entweder **gegen den Computer** oder für **zwei
Spieler an einem Brett**. Gegen den Computer übernimmt mbChess Engine, Spielstärke, Farbe und
Bücher aus den letzten Einstellungen von „Neue Partie“. **Andere Bedenkzeit…** öffnet den
Dialog „Neue Partie“ für eine eigene Zeitvorgabe.

## Engine gegen Engine

**Spielen → Engine gegen Engine …** öffnet „Neue Partie“ mit dem Gegner „Engine gegen Engine“.
Wählen Sie die beiden Engines und die Bedenkzeit und schauen Sie zu. Für viele Partien unter
gleichen Bedingungen gibt es den Engine-Benchmark (Kapitel „Engine-Benchmark“).

Die **Stärke** gilt für beide Engines, aber nur, wenn sich beide schwächer einstellen lassen
(Stockfish, Texel, Patricia, Arasan, Rodent IV und andere). Glaurung, Fruit, Toga, Phalanx und Sjeng haben keine solche
Einstellung; ist eine davon dabei, spielen beide Engines mit voller Stärke, und die Statuszeile
sagt das. So spielt nie eine gebremste Engine gegen eine ungebremste. Wollen Sie die echte
Spielstärke vergleichen, wählen Sie „Volle Stärke“.

## Engine-Turnier

**Spielen → Engine-Turnier …** lässt mehrere Engines ein Rundenturnier spielen: jede gegen
jede, mit denselben Eröffnungen für beide Farben. Geben Sie dem Turnier einen **Namen**, wählen
Sie die Teilnehmer und die Bedenkzeit wie beim Engine-Benchmark (Kapitel „Engine-Benchmark“).
Mit **Schach960** spielen die Engines zufällige Chess960-Startstellungen, jede mit beiden
Farben; dafür taugen nur Engines, die Chess960 beherrschen (Stockfish, Viridithas, Patricia).

Jede fertige Partie speichert mbChess sofort in der Datei `Tournaments/<Name>.pgn` neben dem
Programm; der Dialog zeigt den genauen Pfad. Die **Turniertabelle** zeigt die Rangliste mit
Punkten, Sonneborn-Berger-Wertung und einer groben Elo-Schätzung (**Elo +/-**, der Abstand zum
Durchschnitt der Teilnehmer), darunter die **Kreuztabelle** (Zeile gegen Spalte: 1 gewonnen,
½ remis, 0 verloren) und alle Partien.

## Chess960

**Spielen → Schach960 (Fischer-Random) …** öffnet „Neue Partie“ mit eingeschaltetem
**Schach960**. Die Figuren der Grundreihe stehen dann in einer von 960 gemischten Anordnungen,
für beide Seiten gleich; der König steht immer zwischen den Türmen und die Läufer auf
verschiedenfarbigen Feldern. Wählen Sie eine **Startstellung Nr.** von 0 bis 959 oder lassen
Sie „zufällig“ stehen (Nr. 518 ist die normale Grundstellung). Die Nummer steht während der
Partie in der Statusleiste unter „Eröffnung“.

Rochiert wird wie im normalen Schach: Der König landet auf g1 oder c1 (g8/c8), der Turm direkt
daneben auf f1 oder d1. Ziehen Sie den König dazu auf das Zielfeld oder auf den eigenen Turm.
Alle Felder zwischen König, Turm und ihren Zielfeldern müssen frei sein, und der König darf
nicht durch ein angegriffenes Feld ziehen.

Als Gegner eignen sich Stockfish, Viridithas und Patricia; Fruit, Texel, Toga, Arasan und
Glaurung können kein Chess960 (mbChess meldet das beim Start). Eröffnungsbücher sind in
Chess960 aus. Gespeichert wird die Partie mit `[Variant "Chess960"]` und der Startstellung als
FEN, so dass andere Programme sie richtig lesen.

## Partie mit Tutor

Der Tutor ist ein freundlicher, aber ehrlicher Schachlehrer. In Partien gegen den Computer
schaut er sich jeden Ihrer Züge an, **bevor** er gespielt wird. Ist der Zug schlecht, meldet er
sich mit einem Bild, einer Erklärung und einem besseren Vorschlag. Der Tutor spricht Sie mit
„du“ an.

![Der Tutor meldet sich nach einem Fehler](images/tutor.png)

- **Spielen → Partie mit Tutor …** schaltet den Tutor ein und öffnet „Neue Partie“.
- **Spielen → Tutor hilft** schaltet ihn für alle Partien gegen den Computer ein und aus, auch
  für die fertigen Gegner.
- **Spielen → Tutor meldet sich bei** legt fest, wie streng er ist: bei **Ungenauigkeiten**,
  bei **Fehlern** (Vorgabe) oder **nur bei groben Fehlern**.

Der Tutor rechnet mit der Analyse-Engine (**Engines → Analyse-Engine**). Während er
nachdenkt, steht Ihr Zug schon auf dem Brett, und die Statusleiste meldet „Der Tutor schaut
sich deinen Zug an …“. Er beurteilt einen Zug danach, wie stark Ihre Gewinnchancen sinken:

| Einstufung | Gewinnchance sinkt um |
| --- | --- |
| Ungenauigkeit | mindestens 5 Prozentpunkte |
| Fehler | mindestens 10 Prozentpunkte |
| Grober Fehler | mindestens 15 Prozentpunkte |
| Ganz grober Fehler | mindestens 35 Prozentpunkte |

Als ganz grober Fehler gilt außerdem jeder Fehler, der 6 Bauerneinheiten oder mehr kostet (etwa die
Dame) oder dem Gegner ein Matt erlaubt, auch wenn die Stellung schon vorher verloren oder
noch klar gewonnen war.

Das Fenster des Tutors nennt den Zug und seine Einstufung, was danach droht (etwa „Danach setzt
dich der Gegner matt“ oder welche Figur verloren geht), wie die Bewertung fällt, und einen
besseren Zug mit einer Beispielvariante. Steckt ein taktisches Motiv dahinter, nennt er es mit
dem Fachbegriff aus der Schachschule: **Gabel**, **Doppelangriff**, **Fesselung**, **Spieß**,
**Abzugsschach**, **Doppelschach**, **Abzugsangriff**, **ersticktes Matt** oder
**Grundreihenmatt**, etwa „Das ist eine Gabel: der Springer greift König und Turm gleichzeitig
an.“ Bei einem ganz groben Fehler zeigt er ein anderes Bild
und fragt: „Hast du gekifft?!“ Sie haben drei Möglichkeiten:

- **Zurücknehmen und neu überlegen**: Ihr Zug wird nicht gespielt; Sie ziehen noch einmal.
- **Tutor-Zug spielen**: der Vorschlag des Tutors wird gespielt.
- **Meinen Zug trotzdem spielen**: Ihr Zug bleibt, die Partie geht weiter.

Ein Zug, den der Tutor nicht beanstandet, wird ohne Rückfrage gespielt. In Trainingsaufgaben
und Wertungspartien ist der Tutor aus.

## Wertungspartie

In Wertungspartien erspielen Sie sich eine eigene **mbChess-Elo-Zahl**. **Spielen →
Wertungspartie …** zeigt Ihre Wertung, die Bilanz (gewonnen, remis, verloren) und die letzten
Wertungspartien. Wählen Sie Farbe und Bedenkzeit und klicken Sie **Partie starten**.

![Der Dialog „Wertungspartie“](images/rated.png)

- Jeder Spieler hat seine eigene Wertung (Kapitel „Spieler und Visitenkarte“). Sie beginnen
  je nach Spielstärke der Visitenkarte mit **800** (Einsteiger), **1200** (Freizeitspieler)
  oder **1600 Elo** (Vereinsspieler). Ihr Gegner ist eine Engine (bevorzugt Texel), die genau auf
  Ihre aktuelle Wertung eingestellt ist.
- Nach der Partie ändert sich die Wertung nach der Elo-Formel: in den ersten 20 Partien um bis
  zu 40 Punkte, danach um bis zu 20.
- Unter 1600 Elo spielt die Engine ohne Eröffnungsbuch.
- Zugrücknahme und Tutor sind abgeschaltet.
- Eine nicht beendete Partie (etwa durch eine neue Partie oder das Beenden des Programms)
  zählt als verloren.

**Wertung zurücksetzen …** beginnt wieder mit der Startwertung und vergisst alle
Wertungspartien des aktiven Spielers.

Wertungspartien zwischen zwei Spielern an einem Brett stehen im Abschnitt „Spieler
herausfordern“.

## Spieler herausfordern

**Spielen → Spieler herausfordern …** startet eine Partie zwischen zwei Spielern dieses
Computers. Beide spielen am Bildschirmbrett oder an einem DGT-Brett; ohne Engine.

![Spieler herausfordern](images/challenge.png)

- **Herausforderer** und **Gegner**: zwei Spieler aus „Spieler und Visitenkarte“ (Datei-Menü).
  Gibt es nur einen, bietet mbChess an, weitere anzulegen.
- **Farbe des Herausforderers**: Weiß, Schwarz oder Zufall (im Match für die erste Partie,
  danach wechseln die Farben).
- **Bedenkzeit**: von 5 min + 3 s bis 60 min + 30 s oder ohne Uhr.
- **Eine Partie (ungewertet)**: zählt nur in der Statistik der Spieler.
- **Eine Wertungspartie**: die mbChess-Wertungszahlen **beider** Spieler ändern sich nach der
  Elo-Formel (wie bei der Wertungspartie gegen den Computer). Der Dialog zeigt vorher die
  erwartete Punktausbeute.
- **Ein Match über** 2 bis 40 Partien, wahlweise gewertet.

Nach jeder Partie zeigt mbChess das Ergebnis, bei Wertungspartien die neuen Wertungszahlen
und im Match den Stand; **Nächste Partie** setzt das Match fort, **Tabelle …** öffnet „Matches
und Turniere“. In der PGN stehen die Spieler als „Nachname, Vorname“, dazu Turniername
(Event), Runde und der Ort des Weißspielers (Site). Eine abgebrochene Partie (etwa durch eine
neue Partie) zählt nicht; sie kann später gespielt werden.

## Matches und Turniere

**Spielen → Matches und Turniere …** zeigt alle Herausforderungen, Matches und Turniere: links
die Liste, rechts der gewählte Eintrag mit den Seiten **Tabelle**, **Kreuztabelle** (beim
Schweizer System **Fortschrittstabelle**), **Grafik** und **Partien**. Damit lässt sich auch
ein Vereinsturnier mit Gästen aus anderen Vereinen ausrichten.

![Ein Turnier nach Schweizer System](images/swiss.png)

- **Herausfordern …** legt eine Partie, Wertungspartie oder ein Match an (wie oben).
- **Neues Turnier …** legt ein Turnier an (siehe unten).
- **Spielen** startet die nächste offene Partie (oder die auf der Seite „Partien“ gewählte)
  an diesem Computer, am Bildschirmbrett oder an einem DGT-Brett.
- **Ergebnis eintragen …** trägt das Ergebnis einer Partie ein, die am Holzbrett gespielt
  wurde, auch kampflos (+:-, -:+, -:-).
- **Rundenblatt …** zeigt alle Partien einer Runde zum Eintragen der Ergebnisse.
- **Teilnehmer …** und **Einstellungen …** ändern ein laufendes Turnier.
- **Exportieren** speichert Bericht, Paarungsliste, Tabelle, Partien oder Grafik (siehe unten).
- **Partien öffnen** öffnet die gespielten Partien als Partiedatenbank.
- **Löschen** entfernt den Eintrag mit seinen Partien; Wertungszahlen und Statistik bleiben.
- **Spielerverwaltung …** öffnet „Spieler und Visitenkarte“.

### Ein Turnier anlegen

**Neues Turnier …** hat drei Seiten:

- **Turnier:** Name, Ort, Schiedsrichter, System (Rundenturnier einfach oder doppelt,
  Schweizer System mit Rundenzahl), Bedenkzeit, die **Wertungszahl** für Startliste und
  Auswertung (Elo, DWZ oder mbChess-Wertung; fehlt sie bei einem Teilnehmer, nimmt mbChess eine
  der anderen), beim Schweizer System die Punkte für ein **Freilos** (1 oder ½) und ob das
  Turnier **gewertet** ist (dann ändern Partien zwischen Spielern der Spielerverwaltung deren
  mbChess-Wertung; Gäste haben keine).
- **Teilnehmer:** alle Spieler mit Titel, Name, Verein, Elo, DWZ und Land.
- **Feinwertungen:** welche Feinwertungen bei Punktgleichheit entscheiden und in welcher
  Reihenfolge.

![Teilnehmer eines neuen Turniers](images/tournament-new.png)

Teilnehmer kommen auf drei Wegen ins Turnier:

- **Gast …** – jemand, der nicht in der Spielerverwaltung steht, etwa aus einem anderen
  Verein: Name, Titel (GM, IM, FM, CM, WGM …), Verein, Elo, DWZ, Land (FIDE-Kürzel wie GER),
  FIDE-ID und Geburtsjahr. Gäste gibt es nur in diesem Turnier.
- **Aus der Spielerverwaltung …** – Spieler mit Visitenkarte auf diesem Computer (oder über den
  Vereinsserver). Verein und Elo kommen von der Visitenkarte und lassen sich für das Turnier
  ändern.
- **Liste importieren …** – eine CSV-Datei, z. B. aus einer Tabellenkalkulation gespeichert:
  ein Teilnehmer pro Zeile, Spalten getrennt durch Semikolon, Komma oder Tabulator. Eine
  Kopfzeile darf die Spalten benennen (Name oder Vorname/Nachname, Verein, Elo, DWZ, Titel,
  FIDE-ID, Land, Geburtsjahr); ohne Kopfzeile gilt die Reihenfolge Name, Verein, Elo, DWZ, Titel.
  Namen, die schon in der Liste stehen, werden übersprungen.

### Turniersysteme

**Rundenturnier:** jeder spielt gegen jeden, einfach oder doppelt (Hin- und Rückrunde mit
getauschten Farben). Die Paarungen stehen von Anfang an fest (Berger-Tabellen); bei ungerader
Teilnehmerzahl ist in jeder Runde einer spielfrei. Die **Kreuztabelle** zeigt jedes Ergebnis
(1, ½, 0, + und - für kampflos, · für noch offen) und die Punkte.

![Ein Rundenturnier mit Kreuztabelle](images/roundrobin.png)

**Schweizer System:** eine feste Zahl von Runden (höchstens so viele, dass niemand zweimal
gegen denselben spielen muss). Die Startliste ist nach der gewählten Wertungszahl sortiert. Die
erste Runde lost die obere Hälfte gegen die untere aus (1–6, 2–7, … bei zehn Spielern), jede
weitere, sobald die vorige komplett ist: nach Punkten, in jeder Punktgruppe die obere Hälfte
gegen die untere, ohne Wiederholung. Bei den Farben bekommt niemand dreimal hintereinander
dieselbe Farbe oder zwei Partien mehr mit einer Farbe als mit der anderen, wenn es sich
vermeiden lässt. Bei ungerader Teilnehmerzahl bekommt der Letzte ohne Freilos ein **Freilos**.
Die **Fortschrittstabelle** zeigt für jede Runde Gegner (Startnummer), Farbe (w/s), Ergebnis
und in Klammern die Punkte danach; F steht für Freilos, P für Pause.

![Fortschrittstabelle](images/tournament-progress.png)

### Ergebnisse und das Rundenblatt

Eine Partie, die mit **Spielen** am Brett (auch am DGT-Brett) gespielt wird, trägt ihr
Ergebnis selbst ein und landet mit Turniername, Runde, Brett, Elo, Titel und Verein der Spieler
in der Partiedatenbank des Turniers. Für Partien an Holzbrettern gibt es das **Rundenblatt**:
alle Bretter einer Runde mit den Punkten vor der Runde und einer Ergebnis-Auswahl je Brett
(1-0, ½-½, 0-1, +:-, -:+, -:-). **Speichern** übernimmt alle Ergebnisse auf einmal; ist die
Runde damit komplett, lost mbChess beim Schweizer System die nächste aus und zeigt sie gleich an.

![Das Rundenblatt](images/roundsheet.png)

- Ein falsch eingetragenes Ergebnis lässt sich im Rundenblatt ändern, solange die nächste
  Runde noch nicht ausgelost ist (Rundenturnier: jederzeit). Wertungszahlen und Statistik
  bleiben dabei, wie sie sind.
- **Farben tauschen** und **Gegner tauschen** (zwei Bretter markieren) ändern die Paarungen,
  solange die Runde noch kein Ergebnis hat; **Neu auslosen** lost sie beim Schweizer System neu
  aus.
- **Paarungsliste …** speichert die Paarungen der Runde als PDF oder HTML zum Aushängen, mit
  Feldern für die Ergebnisse.
- **Hier spielen** spielt die markierte Partie an diesem Computer.

### Teilnehmer im laufenden Turnier

**Teilnehmer …** zeigt die Liste des gewählten Turniers.

![Teilnehmer im laufenden Turnier](images/tournament-participants.png)

- **Bearbeiten …** ändert Titel, Verein, Elo, DWZ und die anderen Angaben.
- **Nachmelden:** Beim Schweizer System kann jederzeit jemand dazukommen und spielt ab der
  nächsten Runde (ab der aktuellen, wenn sie noch kein Ergebnis hat). Beim Rundenturnier geht
  das nur vor dem ersten Ergebnis; dann werden alle Paarungen neu erstellt. Ebenso **Entfernen**.
- **Zurückziehen …** – ein Spieler verlässt das Turnier: Offene Partien gehen kampflos
  verloren (Rundenturnier: alle restlichen, Schweizer System: die der laufenden Runde), beim
  Schweizer System wird er nicht mehr ausgelost. Die bisherigen Ergebnisse bleiben.
- **Pause …** (Schweizer System) – ein Spieler setzt eine Runde aus, die noch nicht begonnen
  hat. Er bekommt die Punkte für eine angemeldete Pause (Einstellungen: 0, ½ oder 1).

### Tabelle und Feinwertungen

Die **Tabelle** ordnet nach Punkten, dann nach den Feinwertungen des Turniers. Die Reihenfolge
legst du beim Anlegen oder unter **Einstellungen …** fest; ein Mausverweis auf den
Spaltenkopf erklärt die Wertung.

| Kürzel | Feinwertung | Bedeutung |
|---|---|---|
| BH | Buchholz | Summe der Punkte aller Gegner; eine Runde ohne Partie (Freilos, kampflos, Pause) zählt mit den eigenen Punkten |
| BH-1 | Buchholz mit Streichwertung | Buchholz ohne den schwächsten Gegner |
| BH-M | Mittlere Buchholz | ohne den stärksten und den schwächsten Gegner |
| SB | Sonneborn-Berger | Punkte der besiegten Gegner plus die halben Punkte der Remis-Gegner |
| DV | Direkter Vergleich | Punkte der Punktgleichen untereinander (nur wenn alle gegeneinander gespielt haben) |
| Siege | Anzahl Siege | am Brett gewonnene Partien |
| Schwarz | Schwarzpartien | mit Schwarz gespielte Partien |
| Fort. | Fortschrittswertung | Summe der Punkte nach jeder Runde |
| Ø Geg. | Wertungsschnitt der Gegner | Durchschnitt der Wertungszahlen der Gegner |
| Leist. | Turnierleistung | Wertungsschnitt der Gegner plus FIDE-Differenz für das Ergebnis in Prozent |

Vorgabe beim Schweizer System: BH-1, BH, SB, DV; beim Rundenturnier: DV, SB, Siege. Die
**Grafik** zeigt die Tabelle als Balken wie die Rangliste der Spieler: Medaillen für die
ersten drei, grün die gewonnenen, grau die Remis-Punkte.

![Turniertabelle als Grafik](images/tournament-chart.png)

### Exportieren

- **Bericht als PDF** – Tabelle mit Feinwertungen, Kreuz- oder Fortschrittstabelle und alle
  Runden mit Ergebnissen, zum Drucken oder Verschicken.
- **Paarungsliste der aktuellen Runde als PDF** – zum Aushängen.
- **Bericht als HTML** – derselbe Bericht für die Vereins-Webseite.
- **Tabelle als CSV** – für Excel oder LibreOffice (Semikolon, deutsches Komma).
- **FIDE-Turnierbericht (TRF)** – das Format der FIDE (TRF-16) mit Startliste und allen
  Ergebnissen, z. B. für eine Elo- oder DWZ-Auswertung.
- **Partien als PGN** und **Grafik als PNG**.

### Mehrere Bretter im Verein

Mit dem **Vereinsserver** (siehe unten) kennen alle Vereinscomputer dasselbe Turnier. So kann an
jedem Brett ein Computer stehen, auch mit DGT-Brett: Dort wählt man die eigene Partie und
**Spielen**. Die anderen Computer sehen in „Partien“ und im Rundenblatt, wo eine Partie gerade
läuft („läuft an …“). Ergebnisse, die an verschiedenen Computern eingetragen werden,
führt mbChess zusammen; ist die Runde komplett, losen alle Computer dieselbe nächste Runde aus.
Partien an Holzbrettern trägt der Turnierleiter im Rundenblatt ein.

Matches und Turniere werden laufend gespeichert und können über mehrere Abende gespielt
werden.

# Spieler und Visitenkarte

Auf einem Computer können mehrere Personen mit mbChess spielen. Jede bekommt eine
**Visitenkarte** mit eigener Wertung, Statistik und eigenen Einstellungen. **Datei → Spieler und
Visitenkarte …** (Strg+Umschalt+P) oder ein Klick auf „Spieler“ in der Statusleiste öffnet
sie; beim Programmstart erscheint sie ebenfalls und begrüßt den aktiven Spieler.

![Spieler und Visitenkarte](images/players.png)

- **Spieler**: die Liste aller Spieler. **Neuer Spieler** legt einen an, **Löschen** entfernt
  den gezeigten mit Wertung und Statistik (der letzte bleibt). Mit **OK** wird der gezeigte
  Spieler zum aktiven Spieler.
- **Visitenkarte**: Anrede, Vorname, Nachname, Ort, Verein, E-Mail (für Einladungen zu
  Fernpartien), Computer und eine Wertungszahl des Verbands (Elo/DWZ). Der Name erscheint an
  der Uhr und als „Nachname, Vorname“ in der PGN, der Ort als „Site“, die Verbandswertung als
  WhiteElo/BlackElo.
- **Foto …** (oder ein Klick auf das Bild) wählt ein eigenes Foto; mbChess schneidet es
  quadratisch zu und speichert eine Kopie. **mbChess-Bild** nimmt wieder das Bild von mbChess
  mit den Initialen.
- **Spielstärke**: Einsteiger, Freizeitspieler oder Vereinsspieler. Mit **Diese
  Voreinstellungen übernehmen** stellt mbChess für den Spieler ein:

| Spielstärke | Tutor | Gegner bei „Neue Partie“ | Start-Wertung |
| --- | --- | --- | --- |
| Einsteiger | an, schon bei Ungenauigkeiten | etwa 1000 Elo | 800 |
| Freizeitspieler | an, bei Fehlern | etwa 1500 Elo | 1200 |
| Vereinsspieler | aus (eingeschaltet nur bei groben Fehlern) | etwa 2000 Elo | 1600 |

- **Statistik**: die mbChess-Wertung mit der Zahl der Wertungspartien und die Bilanz gegen
  den Computer und gegen andere Spieler.
- **Beim Start nicht zeigen**: die Visitenkarte erscheint nicht mehr beim Programmstart.
- **Impressum** zeigt „Über mbChess“, **Hilfe** dieses Handbuch.

Tutor, Tutor-Stufe, Spielstärke und Bedenkzeit von „Neue Partie“ merkt sich mbChess für jeden
Spieler; beim Wechsel des Spielers gelten seine Einstellungen. Während einer laufenden
Wertungspartie lässt sich der Spieler nicht wechseln.

## Rangliste der Spieler

**Datei → Rangliste der Spieler …** (Strg+Umschalt+L, auch im Menü **Spielen**) zeigt alle
Spieler dieses Computers als Balkengrafik, zum Beispiel als Vereinsrangliste. Die ersten drei
Plätze sind gold, silber und bronze markiert, der angemeldete Spieler steht fett.

![Rangliste der Spieler](images/ranking.png)

- **Rangliste nach**: wonach die Spieler geordnet werden.

| Rangliste nach | Bedeutung |
| --- | --- |
| mbChess-Wertung | die Wertung aus den Wertungspartien (gegen den Computer und zwischen Spielern) |
| Fortschritt der Wertung | wie viele Punkte die Wertung seit der ersten Wertungspartie gewonnen oder verloren hat |
| Elo/DWZ | die Verbandswertung von der Visitenkarte |
| Punkte gegen Spieler | Punkte aus Herausforderungen, Matches und Turnieren (Sieg 1, Remis ½); der Balken zeigt Siege grün und Remis grau |
| Prozent gegen Spieler | Punkte je Partie gegen andere Spieler |
| Partien gegen Spieler | Zahl der Partien, aufgeteilt in gewonnen (grün), remis (grau) und verloren (rot) |
| Prozent gegen den Computer | Punkte je Partie gegen den Computer |

- **Verein**: nur die Spieler eines Vereins (wie auf der Visitenkarte eingetragen) oder
  „Ohne Verein“. Die Auswahl erscheint, sobald ein Verein eingetragen ist.
- **Mindestens … Partien**: bei den Ranglisten nach Partien stehen Spieler mit weniger Partien
  ohne Platz am Ende. So landet niemand mit einer einzigen gewonnenen Partie bei 100 % ganz
  oben.
- Ein Klick auf einen Balken (oder die Pfeiltasten) zeigt unten den **Spieler** mit Bild, Platz,
  Wertung, Bilanz gegen Spieler und Computer und dem **Verlauf der mbChess-Wertung** als
  Liniengrafik. Steht die Maus auf einem Balken, zeigt ein Tooltip die Zahlen.
- **Als Bild oder PDF speichern …** speichert die Rangliste mit Überschrift, Verein und Datum
  als PNG-Bild oder als PDF-Seite (A4), etwa für den Aushang im Vereinsheim.
- **Spieler …** öffnet „Spieler und Visitenkarte“, um Spieler anzulegen oder Verein und
  Elo/DWZ einzutragen.

Spielen in einem Verein mehrere Computer mit mbChess, gleicht der Vereinsserver (nächster
Abschnitt) die Spieler ab: Dann zeigt jede Rangliste alle Mitglieder des Vereins.

## Vereinsserver und Abgleich

Läuft mbChess im Verein auf mehreren Computern, jeder mit seinem angemeldeten Spieler, sollen
alle Mitglieder mit ihren Wertungen, Statistiken, Matches und Turnieren (also auch den
Punktspielen) auf allen Computern gleich sein. Das erledigt der **Vereinsserver**: Ein
Computer im Vereinsnetz (WLAN oder Kabel) ist der Server, alle anderen gleichen sich von selbst
mit ihm ab. **Datei → Vereinsserver und Abgleich …** oder ein Klick auf „Verein“ in der
Statusleiste öffnet die Einstellungen.

![Vereinsserver und Abgleich](images/club.png)

- **Vereinsname** und **Passwort** müssen auf allen Computern des Vereins gleich sein. Computer
  mit anderem Namen oder Passwort sehen sich nicht (zum Beispiel ein zweiter Verein im selben
  Netz). Das Passwort ist freiwillig.
- **Dieser Rechner**:
  - **Kein Abgleich**: mbChess arbeitet nur mit den eigenen Spielern (Voreinstellung).
  - **Mit dem Vereinsserver abgleichen (Client)**: mbChess sucht den Server im Netzwerk und
    gleicht sich automatisch ab: beim Start, nach jeder Änderung und sobald ein anderer
    Computer etwas geändert hat. Findet mbChess den Server nicht von selbst (manche Netze
    sperren die Suche), tragen Sie seine **Server-Adresse** ein, etwa `192.168.178.20`.
  - **Dieser Rechner ist der Vereinsserver**: der Server des Vereins. Er muss nur laufen,
    während abgeglichen werden soll; eigene Hardware braucht es nicht.
- **Zustand**: mit wem der Computer verbunden ist, wann zuletzt abgeglichen wurde und wie viele
  Mitglieder und Turniere die Vereinsdaten enthalten. **Jetzt abgleichen** gleicht sofort ab.
  Die Statusleiste zeigt „Verein: abgeglichen“, „offline“ oder beim Server die Zahl der
  verbundenen Computer.

**Nur ein Server.** Ein Verein hat genau einen Vereinsserver. Wer den Server auf einem Computer
einschaltet, während er schon auf einem anderen läuft, bekommt eine Sicherheitsabfrage:
**Client werden** (empfohlen) oder **Übernehmen**. Beim Übernehmen wird der bisherige Server
von selbst zum Client und gibt dabei alle seine Daten weiter. Startet ein Computer, der früher
Server war, und ein anderer ist inzwischen Server geworden, wird er ebenfalls von selbst
Client und meldet das.

**Ausfallsicherheit.** Jeder Computer hat die vollständigen Vereinsdaten und hebt außerdem für
jeden der letzten 14 Tage eine Sicherung auf. Geht der Server kaputt, schalten Sie auf
irgendeinem anderen Computer **Dieser Rechner ist der Vereinsserver** ein: Die übrigen Computer
finden ihn von selbst und schicken ihm alles, was sie haben. Ohne Netz arbeitet jeder Computer
normal weiter und holt den Abgleich nach, sobald der Server wieder erreichbar ist.

**Wie abgeglichen wird.** Jede Änderung (ein neues Mitglied, eine geänderte Visitenkarte, eine
Wertungspartie, ein Turnierergebnis) trägt die Zeit, zu der sie gemacht wurde. Wurde dasselbe
Mitglied auf zwei Computern geändert, gilt die spätere Änderung. Ein Mitglied, das auf einem
Computer gelöscht wird, verschwindet auf allen. Spieler, die ein Computer schon vor dem ersten
Abgleich hatte, werden mit gleichnamigen Mitgliedern des Vereins zusammengelegt (es bleiben die
Daten mit mehr Wertungspartien). Die eigenen Einstellungen jedes Spielers auf einem Computer
(Tutor, Spielstärke des Gegners, Bedenkzeit) werden nicht abgeglichen.

**Abgleich-Datei und Sicherungen.** Ohne Netzwerk geht es auch von Hand: **Exportieren …**
schreibt die Vereinsdaten in eine Abgleich-Datei (`.mbclub`), die Sie per USB-Stick oder
E-Mail auf einen anderen Computer bringen und dort mit **Importieren …** einlesen. Der Import
übernimmt nur, was neu oder neuer ist, und legt vorher eine Sicherung an. **Sicherung
wiederherstellen …** liest eine der täglichen Sicherungen auf die gleiche Weise ein.

Der Vereinsserver nutzt die Ports 16018 (TCP, Abgleich) und 16019 (UDP, Suche im Netzwerk).
Fragt die Firewall beim ersten Einschalten, erlauben Sie mbChess den Zugriff im privaten
Netzwerk.

# Das Menü Training

Im Menü **Training** finden Sie Aufgaben, mit denen Sie gezielt besser werden. Die meisten
laufen auf dem Hauptbrett: Eine Trainingsaufgabe beendet daher eine laufende Partie (mbChess
fragt vorher). „Partien von Meistern“, „Brett und Gedächtnis“ und „Notation lesen“ öffnen ein eigenes Fenster und
lassen die Partie auf dem Hauptbrett in Ruhe.

Während einer Aufgabe hilft keine Engine: Die Engine-Analyse wird abgeschaltet. Falsche Züge
nimmt mbChess gar nicht erst an, sondern sagt, warum der Zug nicht passt; Sie versuchen es
einfach noch einmal.

## Die Schachschule

**Training → Schachschule …** (Strg+Umschalt+S) öffnet einen Grundkurs für alle, die Schach
lernen oder auffrischen wollen. Er spricht Sie mit „du“ an und hat 47 Kapitel in vier Teilen:

| Teil | Kapitel |
| --- | --- |
| 1. Die Figuren und die Regeln | König, Turm, Läufer, Dame, Springer, Bauer, Brett und Grundstellung, Notation, Figurenwert, Schlagen, Schach, Rochade, Matt, Patt, Remisregeln, Eröffnung, Schäfer- und Narrenmatt, Regeln am Brett, Notation lesen |
| 2. Angriff, Verteidigung und Mattbilder | Angreifen und verteidigen (mit Übungen), Mattbilder mit Dame, Turm, Läufer, Springer und Bauer, Matt mit König und Dame, Matt mit zwei Türmen |
| 3. Taktik und Endspiele | Doppelangriff, Fesselung, Spieß, Abzugsschach und Doppelschach, Abzugsangriff, Überlastung, Ablenkung, ersticktes Matt, Opposition, Matt mit dem Turm, Bauernendspiele gewinnen und remis halten, Quadratregel, Zwischenzug |
| 4. Übungspartien | Vorgabepartien gegen den Computer, Bauernschach, Gladiatorenkampf (Dame gegen Bauern) |

![Die Schachschule: eine Lektion mit Animation](images/schachschule.png)

Links steht das Inhaltsverzeichnis mit Ihrem Fortschritt („3/8“ gelöste Übungen, ein Haken
hinter jeder gelösten Übung). Ein Klick springt zu jedem Kapitel und jeder Seite. Jedes Kapitel
beginnt mit einer Startseite und endet mit einer Zusammenfassung („Merke“). Dazwischen:

- **Lektionen** erklären etwas mit einer kleinen Animation auf dem Brett: Züge, Pfeile,
  umrandete Felder und Sprechblasen. Mit den Knöpfen unter dem Brett spielen Sie sie ab, halten
  sie an oder gehen Schritt für Schritt vor und zurück. Rechts neben dem Brett steht eine
  Infokarte mit dem Wichtigsten.
- **Übungen** lassen Sie selbst ziehen: Ziele erreichen, Figuren schlagen, Schach geben,
  mattsetzen, eine Lösung finden, remis halten, Felder anklicken oder eine Frage beantworten.
  Wo es passt, verteidigt der Computer. **Hilfe** gibt zuerst einen Tipp, dann zeigt sie die
  Figur und schließlich den Zug; **Lösung zeigen** spielt die Lösung vor, **Zurücknehmen** und
  **Neu starten** helfen beim zweiten Versuch.

**Weiter** und **Zurück** blättern durch den ganzen Kurs, auch über die Kapitelgrenzen.
mbChess merkt sich, wo Sie aufgehört haben, und öffnet die Schachschule beim nächsten Mal genau
dort. **Kapitel von vorn** springt an den Anfang des Kapitels, **Kurs zurücksetzen …** vergisst
alle gelösten Übungen. Auf schmalen Bildschirmen (Telefon, Tablet hochkant) steht die Infokarte
unter dem Brett, das Inhaltsverzeichnis öffnet der Knopf **Kapitel**.

Viele Übungen in Teil 2 und 3 stammen aus der freien Aufgabendatenbank von lichess.org (CC0);
sie tragen „(lichess)“ im Titel.

### Das Lehrbuch als PDF

Den ganzen Kurs gibt es auch als Buch zum Lesen und Ausdrucken: **Hilfe → Lehrbuch „Lerne Schach
mit mbChess“ (PDF)** öffnet es im PDF-Betrachter (englisch: „Learn chess with mbChess“). Es enthält
alle Lektionen als Diagramme, alle Aufgaben mit Lösungen und am Ende ein **Glossar** mit
Kurzerklärungen von über 110 Begriffen aus der Schachwelt: Fachbegriffe wie Zugzwang oder
Fesselung, Dateiformate und Programmbegriffe wie FEN, PGN, UCI oder Elo und die bekanntesten
Eröffnungen von der Spanischen Partie bis zum Damengambit. Inhaltsverzeichnis, Lösungen und
Verweise im Glossar sind anklickbar. Das Skript `tools/school-book/run.sh` baut beide Bücher neu;
die Begriffe stehen in `tools/school-book/glossary.txt`.

### Eigene Kapitel

Jedes Kapitel ist eine Textdatei. Eigene Kapitel legen Sie in den Ordner `Training/School` neben
dem Programm; ein Kapitel mit derselben `id` wie ein eingebautes ersetzt dieses. Das Format ist
in `src/app/schoollesson.h` beschrieben, Beispiele sind die Dateien in
`src/app/resources/school`. Das Skript `tools/check-school.py` prüft eigene Kapitel (Stellungen,
Züge, Lösungen, Matt in n, beide Sprachen): `python3 tools/check-school.py mein-kapitel.txt`.

## Das Trainingsfenster

Zu jeder Aufgabe auf dem Hauptbrett erscheint das Fenster **Training** (als Karteireiter neben
„Engine“). Es zeigt den Titel der Aufgabe (etwa „Matt in 2 – Aufgabe 15 von 719“), die
Aufgabe selbst, die Herkunft (etwa eine Lichess-Aufgabe mit Link), Meldungen zu Ihren Zügen
in Grün (gelöst) oder Rot (gescheitert) und Ihren Fortschritt.

![Das Trainingsfenster bei einer Taktikaufgabe](images/training.png)

| Knopf | Wirkung |
| --- | --- |
| **Tipp** | ein Hinweis, etwa „Ziehen Sie mit dem Springer. Der erste Zug gibt Schach.“ |
| **Lösung zeigen** | zeigt die Lösung (nur bei Matt- und Taktikaufgaben) |
| **Nochmal** | beginnt dieselbe Aufgabe von vorn |
| **Nächste Aufgabe** / **Neue Stellung** / **Neue Partie** | die nächste Aufgabe derselben Art |
| **Training beenden** | beendet die Aufgabe; das Brett wird zum Analysebrett |

Wer einen Tipp braucht oder einen Fehler macht, löst die Aufgabe trotzdem, aber sie zählt nicht
als gelöst und kommt später noch einmal. Den Fortschritt (gelöste Aufgaben, Bestzeiten,
Rekorde) merkt sich mbChess; die Menüs zeigen ihn hinter jedem Eintrag, etwa „Gabel (3 von
378 gelöst)“. Jede Trainingsart hat einen Eintrag **Fortschritt zurücksetzen …** (oder
„Ergebnisse“, „Rekorde zurücksetzen …“).

## Matt finden

**Training → Matt finden** bietet **Matt in 1**, **Matt in 2** und **Matt in 3** mit je rund
700 Aufgaben aus der freien Aufgabendatenbank von lichess.org (CC0) und eigenen Aufgaben von
mbChess. Die Aufgaben kommen von leicht nach schwer.

Bei den Lichess-Aufgaben macht zuerst der Gegner einen Zug; achten Sie darauf, dann finden Sie
das Matt. Der Gegner verteidigt sich danach immer mit dem Zug, der das Matt am längsten
hinauszögert. mbChess rechnet jede Stellung selbst exakt nach: Jeder Zug, der in der
verbleibenden Zugzahl matt setzt, zählt, auch wenn er nicht in der Lösung steht. Ein Zug, der
nicht rechtzeitig matt setzt, wird abgelehnt („Sf7 setzt nicht rechtzeitig matt“). Ihre
Aufgaben-Wertung steht im Abschnitt „Aufgaben-Wertung und Fehler wiederholen“.

## Taktik

**Training → Taktik** enthält über 2.300 Aufgaben von lichess.org (CC0), nach Themen sortiert:

| Gruppe | Themen |
| --- | --- |
| Grundmotive | Ungedeckte Figur, Gabel, Fesselung, Spieß, Abzugsangriff, Doppelschach, Gefangene Figur |
| Kombinationen | Ablenkung, Hinlenkung, Opfer, Verteidiger beseitigen, Räumung, Verstellung, Zwischenzug, Röntgenangriff |
| Besondere Züge | Stiller Zug, Verteidigungszug, Zugzwang, Umwandlung |
| Angriff und Endspiel | Königsangriff, Bauernendspiel, Turmendspiel |

**Gemischt** nimmt Aufgaben aller Themen. Wie bei „Matt finden“ zieht zuerst der Gegner. Dann
finden Sie den besten Zug und spielen die ganze Kombination; der Gegner antwortet mit den Zügen
der Lösung. Es zählt nur der Zug der Lösung (oder ein Zug, der sofort matt setzt). Eine nicht
gelöste Aufgabe kommt nach drei anderen noch einmal. Der Tipp nennt die Figur und weitere Themen
der Aufgabe.

## Aufgaben-Wertung und Fehler wiederholen

Bei **Matt finden** und **Taktik** hat jede Lichess-Aufgabe eine Wertung, und Sie bekommen
eine eigene **Aufgaben-Wertung**. Sie beginnt bei 1500 und ändert sich nach der Elo-Formel:
Eine gelöste Aufgabe bringt Punkte, umso mehr, je schwerer sie war; ein falscher Zug, ein Tipp
oder die gezeigte Lösung kostet Punkte. Es zählt nur der erste Versuch an einer Aufgabe. In
den ersten 30 Aufgaben ändert sich die Wertung schneller (bis zu 40 Punkte), danach um bis zu
20. Das Trainingsfenster zeigt die Wertung mit der letzten Änderung, etwa „Ihre
Aufgaben-Wertung: 1479 (−21)“.

- **Aufgaben passend zu meiner Wertung** (in den Menüs Matt finden und Taktik, standardmäßig
  an): Die nächste Aufgabe ist etwa so schwer wie Ihre Wertung. Aus: Die Aufgaben kommen von
  leicht nach schwer.
- **Aufgaben-Wertung zurücksetzen …** beginnt wieder bei 1500; gelöste Aufgaben bleiben gelöst.
- **Taktik → Fehler wiederholen** sammelt alle Aufgaben, bei denen Sie einen Fehler gemacht
  oder die Lösung angesehen haben, auch wenn Sie danach gleich zur nächsten Aufgabe gegangen
  sind. Eine fehlerfrei gelöste Aufgabe verschwindet aus der Liste. Bei Matt finden kommen
  solche Aufgaben nach drei anderen von selbst wieder.

## Eröffnungen

**Training → Eröffnungen** übt Eröffnungen Zug für Zug. Der Gegner wählt jedes Mal eine
andere Fortsetzung, die häufigeren öfter.

- **Repertoire**: Eingebaut sind für Weiß Italienisch, Londoner System, Damengambit, Spanisch
  und Wiener Partie, für Schwarz Caro-Kann, Fort-Knox-Variante, Französisch,
  Nimzowitsch-Sizilianer, Sizilianisch (Najdorf) und Slawisch. Jedes Repertoire hat ein
  eigenes Untermenü:
  - **Erklären und durchspielen** stellt die Eröffnung auf das Brett. Im Fenster **Erklärung**
    stehen die Idee der Eröffnung und zu den wichtigen Zügen, warum sie gespielt werden. Mit
    **Vor** und **Zurück** (oder den Pfeiltasten) blättern Sie durch die Hauptvariante; wo das
    Repertoire weitere Antworten des Gegners behandelt, nennt die Erklärung sie, und ein Klick
    auf den Zug in der Notation folgt dieser Variante. **Diese Eröffnung jetzt üben** startet
    das Training.
  - **Als Weiß üben** bzw. **Als Schwarz üben** startet das Training sofort. Auch während des
    Trainings zeigt der Knopf **Eröffnung erklären** im Fenster Training die Erklärungen.

  Beim Üben spielen Sie die Züge Ihres Repertoires, bis die Linie endet. Ein Zug, der nicht im Repertoire steht, wird
  abgelehnt. Das Menü zeigt, wie viele Linien Sie schon ohne Fehler gespielt haben.
  - **Fehler wiederholen (… fällig, … insgesamt)** erscheint, sobald Sie in diesem Repertoire
    einen Fehler gemacht haben (siehe unten).
- **Repertoire aus eigenen Fehlern**: Jede Stellung, in der Sie beim Üben einen falschen Zug
  gespielt haben, merkt sich mbChess. Ebenso nach einer Partie gegen den Computer: Haben Sie
  dort ab dem dritten Zug eines Ihrer Repertoires verlassen, wird die Stellung vorgemerkt, und
  die Statusleiste sagt es. **Fehler wiederholen** beginnt das Training genau in der fälligen
  Stellung. Die Stellungen kommen nach dem Prinzip der Lernkartei (Leitner-System) wieder:
  richtig beantwortet nach 3, dann 7, dann 21 Tagen; nach der vierten richtigen Antwort gilt
  die Stellung als gelernt. Ein Fehler legt sie zurück ins erste Fach (morgen wieder). Ist nichts
  fällig, nennt der Menüpunkt den nächsten Termin. **Fehler vergessen** löscht die Liste des
  Repertoires.
- **Eigene Repertoires (Ordner) …** öffnet den Ordner `Training/Repertoire` neben dem Programm.
  Legen Sie dort PGN-Dateien mit Ihrem Repertoire ab, gern mit Varianten. Die Angabe
  `[Repertoire "White"]` oder `[Repertoire "Black"]` in der PGN sagt, für welche Seite es ist;
  ohne sie bietet das Menü beide Farben an. Auch die PGN-Dateien von Eröffnungskursen
  (etwa von ChessBase oder Chessable) eignen sich: alle Partien und Varianten einer Datei
  werden zu einem Repertoire zusammengefügt. Schreiben Sie bei Bedarf `[Repertoire "White"]`
  bzw. `"Black"` in die erste Partie, damit nur die richtige Farbe angeboten wird.
- **Eröffnungsbuch**: **Buchzüge als Weiß** und **Buchzüge als Schwarz** üben die Züge des
  Eröffnungsbuchs aus „Neue Partie“, bis zu der dort eingestellten Zugnummer.

## Partien von Meistern

**Training → Partien von Meistern …** öffnet ein eigenes Fenster, in dem Sie die Züge eines
Meisters erraten. Eingebaut sind fünf berühmte Partien: Anderssen – Kieseritzky („Die
Unsterbliche“, 1851), Anderssen – Dufresne („Die Immergrüne“, 1852), Morphy – Herzog Karl und
Graf Isouard (Paris 1858), Réti – Tartakower (Wien 1910) und Ed. Lasker – Thomas (London 1912).
Über **Datei …** laden Sie jede andere PGN-Datei.

![Partien von Meistern](images/masters.png)

Wählen Sie die Partie, die Farbe, ab welchem Zug Sie raten, und wie lange die Engine jeden Zug
prüfen darf, und klicken Sie **Start**. Dann gilt:

- Der Zug des Meisters bringt **10 Punkte**.
- Ein anderer Zug bringt bis zu 8 Punkte, je nachdem, wie die Analyse-Engine ihn im Vergleich
  zum Meisterzug bewertet.
- **Tipp** zeigt die Figur, die der Meister zieht; der Zug bringt dann nur die halben Punkte.
- **Zug zeigen** zeigt den Meisterzug, ohne Punkte.

Am Ende sehen Sie Ihre Punkte, den Prozentsatz und wie viele Meisterzüge Sie gefunden haben;
mbChess merkt sich Ihr bestes Ergebnis für jede Partie.

## Durchhalten

Bei **Training → Durchhalten** spielen Sie gegen die stärkste vorhandene Engine (Stockfish,
sonst Arasan oder Texel) mit voller Stärke. Ziel ist nicht der Sieg, sondern so lange wie
möglich durchzuhalten: Die Partie endet, sobald die Bewertung der Engine für Sie unter eine
Grenze fällt.

- **Als Weiß spielen** / **Als Schwarz spielen** beginnt die Partie; dahinter steht Ihr Rekord.
- **Die Partie endet unter** −1, −2 (Vorgabe), −3 oder −5 Bauern.
- **Engine-Zeit je Zug**: 1, 2, 5 oder 10 Sekunden.

Gezählt werden die durchgehaltenen Züge. Für jede Farbe und Grenze gibt es einen eigenen
Rekord. Wer Züge zurücknimmt, stellt keinen Rekord auf. Tipps gibt es hier nicht.

## Endspiele

**Training → Endspiele** übt die wichtigsten Grundendspiele gegen eine Engine, die sich so
gut wie möglich verteidigt (bevorzugt Texel, 1 Sekunde je Zug). Die Stellungen sind jedes Mal
andere.

| Endspiel | Aufgabe | Zuglimit |
| --- | --- | --- |
| König und Dame gegen König (KDK) | matt setzen | 15 Züge |
| König und Turm gegen König (KTK) | matt setzen | 25 Züge |
| Zwei Läufer (KLLK) | matt setzen | 30 Züge |
| Läufer und Springer (KLSK) | matt setzen | 40 Züge |
| König und Bauer: gewinnen | den Bauern umwandeln, ohne den Gewinn zu verschenken | 20 Züge |
| König gegen König und Bauer: Remis halten | das Remis halten oder den Bauern schlagen | 20 Züge |

Die Bauernendspiele kennt mbChess vollständig und prüft jeden Ihrer Züge: Ein Zug, der den
Gewinn verschenkt oder verliert, beendet die Aufgabe mit einer Erklärung. Für die
Mattendspiele braucht es dazu die Gaviota-Endspieltabellen (Kapitel „Endspiel-Datenbanken“);
ohne sie prüft mbChess nur Zugzahl und Ergebnis. Der Tipp nennt mit Tabellen die guten Züge,
das Trainingsfenster gibt außerdem einen Hinweis zur Methode (etwa die Läufermauer bei KLLK).

## Brett und Gedächtnis

**Training → Brett und Gedächtnis** öffnet ein eigenes Fenster mit Übungen für das Brettsehen.
Unten im Fenster wählen Sie, ob das Brett aus Sicht von Schwarz gezeigt wird und ob die
Koordinaten zu sehen sind.

![Brett und Gedächtnis: Felder finden](images/boardtraining.png)

| Übung | Aufgabe |
| --- | --- |
| **Felder finden** | ein Feld wird genannt: klicken Sie es auf dem Brett an |
| **Feldnamen nennen** | ein Feld ist markiert: tippen Sie seinen Namen ein (zum Beispiel e4) |
| **Hell oder dunkel?** | ohne aufs Brett zu schauen: ist das genannte Feld hell oder dunkel? |
| **Stellung merken** | prägen Sie sich eine Stellung ein und bauen Sie sie aus dem Gedächtnis nach |
| **Alle Schachs und Schläge** | finden Sie jedes Schachgebot und jeden Schlagzug der Seite am Zug |
| **Alle Züge** | finden Sie jeden legalen Zug der Seite am Zug |

Die drei Feld-Übungen laufen gegen die Uhr: 20 Felder, jeder Fehler kostet 5 Sekunden.
mbChess merkt sich Ihre Bestzeit.

Bei **Stellung merken** wählen Sie eine von sechs Stufen (von wenigen Figuren bis zur vollen
Stellung mit 32 Figuren) und die Zeit zum Einprägen. Danach verschwindet die Stellung, und Sie
bauen sie nach: Figur unter oder über dem Brett wählen und Felder anklicken, oder Figuren
ziehen; ein Rechtsklick entfernt eine Figur. **Prüfen** zeigt falsch stehende Figuren rot und
fehlende mit rotem Rahmen; Sie können zwischen Ihrer Stellung und dem Original umschalten.

Bei den beiden Zug-Übungen führen Sie die Züge auf dem Brett aus; sie werden nicht gespielt,
nur gezählt. **Aufgeben und Rest zeigen** zeigt die fehlenden Züge in Rot.

## Notation lesen

**Training → Notation lesen** zeigt, wie man die Kurzschrift der Schachbücher und der Analyse
liest, etwa **16.Ld3?! (16.dxc5 Sxc5 17.Sf1 Lg6 =)**. Alle Übungen öffnen ein eigenes Fenster;
die Partie auf dem Hauptbrett bleibt, wie sie ist. Was die Zeichen bedeuten, steht im Kapitel
„Schachnotation lesen“.

![Notation lesen: Erklärte Beispiele](images/notation.png)

| Eintrag | Was geschieht |
| --- | --- |
| **Erklärte Beispiele …** | kurze kommentierte Partien (Italienisch, Legals Matt, Schäfermatt mit Variante, die Elefantenfalle, Sonderzüge im Endspiel) |
| **Das Kapitel in der Schachschule …** | öffnet die Schachschule beim Kapitel „Notation lesen“ |
| **Zug ausführen …** | ein Zug steht in Notation da, Sie führen ihn auf dem Brett aus |
| **Zug aufschreiben …** | ein Zug wird auf dem Brett gespielt, Sie schreiben ihn auf |
| **Zeichen deuten …** | was bedeutet ?!, ∓, #3 oder 16…? Vier Antworten zur Auswahl |
| **Ergebnisse zurücksetzen …** | vergisst die Bestzeiten |

Bei den **erklärten Beispielen** wählen Sie oben ein Beispiel. Mit den Pfeilknöpfen (oder den
Pfeiltasten) gehen Sie Zug für Zug durch die Notation, und zwar in der Reihenfolge, in der ein
Buch sie druckt: Nach einem Zug kommt die Variante in Klammern, danach geht die Partie weiter.
Jeder Zug wird auf dem Brett vorgeführt, bei einer Variante geht das Brett zuerst zur Stellung
davor zurück. Darunter nimmt mbChess den Zug in seine Teile auseinander: Zugnummer, Figur,
Zusatzangabe (welcher Springer?), Schlagen, Zielfeld, Umwandlung, Schach oder Matt, dazu die
Bewertungszeichen, die Zahl der Engine und den Kommentar. **Abspielen** (Leertaste) geht von
selbst weiter. Mit **Figurinen** sehen Sie ♘f3 statt Sf3.

Die drei Übungen laufen gegen die Uhr: zehn Fragen, jeder Fehler kostet 5 Sekunden, mbChess
merkt sich die Bestzeit. Die Stellungen stammen aus echten Partien. Bei **Zug aufschreiben**
tippen Sie den Zug mit Ihren Figurbuchstaben (Sf3, Txe4+, O-O, e8=D) und drücken Enter; die
Zugnummer brauchen Sie nicht zu schreiben. Fehlt ein x, + oder #, zählt das als Fehler, und
mbChess sagt, was fehlt. Nach jedem Fehler wird der richtige Zug Stück für Stück erklärt.

Eigene Beispiele legen Sie als PGN-Dateien in den Ordner `Training/Notation` neben dem
Programm. Kommentare dürfen zweisprachig sein: `{[%de] deutscher Text [%en] English text}`;
die Kopfzeilen `Name_de`, `Name_en`, `Intro_de` und `Intro_en` geben Titel und Einleitung.

## Mattsuche

**Training → Mattsuche …** (Strg+M) lässt eine Engine in einer beliebigen Stellung ein Matt
suchen, etwa in einer Aufgabe aus einem Buch. Beschrieben ist sie im Kapitel „Mattsuche“.

## Eigene Aufgaben

Weitere Aufgaben legen Sie in den Ordner `Training` neben dem Programm:

- `mate1*.txt`, `mate2*.txt`, `mate3*.txt` für Matt in 1, 2 und 3 und `tactics*.txt` für
  Taktik, eine Aufgabe pro Zeile im Format `Name;FEN;Zug des Gegners;Lösung;Wertung` (Züge in
  UCI-Schreibweise, mehrere Lösungszüge durch Leerzeichen getrennt; „-“, wenn der Gegner nicht
  zuerst zieht; bei Taktik als sechste Spalte die Themen, etwa `fork pin`).
- Oder eine CSV-Datei aus der Aufgabendatenbank von lichess.org (`lichess_db_puzzle.csv` oder
  ein Ausschnitt davon); mbChess sortiert die Aufgaben selbst ein.

# Das Menü Online

Im Menü **Online** spielen Sie Fernpartien gegen Menschen an anderen Rechnern: auf FICS, auf
Lichess oder direkt gegen ein anderes mbChess. Das Brett, das
DGT-Brett, die Notation und die Uhr arbeiten dabei wie in jeder anderen Partie: Sie ziehen auf
dem Brett (mit der Maus, über die Zugeingabe oder auf dem DGT-Brett), mbChess schickt den Zug an
den Server und zeigt den Zug des Gegners, sobald er kommt. Die Uhr stellt mbChess nach jeder
Meldung des Servers; was der Server sagt, gilt.

Damit niemand mit fremder Hilfe spielt, schaltet mbChess in Fernpartien die Engine-Analyse und
den Tutor ab, und Züge lassen sich nicht zurücknehmen. Nach dem Ende der Partie ist die Analyse
wieder möglich, und die Partie lässt sich wie jede andere als PGN speichern (mit den Namen,
Wertungen und dem Server in den Kopfzeilen).

## Das Fenster Online

Beim Verbinden öffnet sich das Fenster **Online** (als Karteireiter neben „Engine“; wieder
zu öffnen mit **Online → Online-Fenster zeigen**). Es zeigt:

- oben den Zustand der Verbindung, etwa „FICS: verbunden als GuestABCD“, und während einer
  Partie die Spieler, die Bedenkzeit und Ihre Farbe,
- die Knöpfe **Remis anbieten**, **Aufgeben**, **Abbrechen** (beendet die Partie ohne Ergebnis,
  nur in den ersten Zügen), **Revanche**, **Per E-Mail einladen…** und **Trennen**.
  Bietet der Gegner Remis an, erscheint darüber eine Zeile mit **Annehmen** und **Ablehnen**,
- **Partie suchen**: Minuten und Sekunden pro Zug, Farbe, gewertet oder nicht und auf Wunsch
  ein bestimmter Gegner. Ohne Gegner geht ein offenes Gesuch an alle, mit Gegner eine
  Herausforderung an diesen Spieler. **Suche beenden** zieht beides zurück,
- die **offenen Gesuche und Herausforderungen** anderer Spieler. Ein Doppelklick (oder
  **Spielen**) nimmt ein Gesuch an; eine Herausforderung an Sie steht fett darin und lässt sich
  auch ablehnen,
- darunter die Meldungen des Servers und die Nachrichten der Gegner. In der Zeile darunter
  schreiben Sie dem Gegner (bei FICS: beliebige FICS-Befehle).

**Partie → Aufgeben** und das Aufgeben-Symbol der Werkzeugleiste schicken die Aufgabe an den
Server. Beginnen Sie während einer Fernpartie eine andere Partie, öffnen eine Datei oder beenden
mbChess, fragt mbChess vorher; die Fernpartie wird dann abgebrochen (vor dem zweiten Zug) oder
aufgegeben.

![Eine Partie auf FICS](images/online.png)

## FICS

**Online → FICS (Free Internet Chess Server)…** verbindet mit FICS (`freechess.org`,
Port 5000), einem freien Schachserver mit Spielern aus aller Welt. Als **Gast** spielen Sie
sofort, aber nur ungewertete Partien; mit einem kostenlosen Konto von www.freechess.org werden
Ihre Partien gewertet. Name, Server und Port merkt sich mbChess, das Passwort nicht.

Nach der Anmeldung zeigt das Fenster Online die offenen Gesuche für normales Schach (Blitz,
Lightning, Standard; Varianten wie Crazyhouse oder Suicide blendet mbChess aus). Nehmen Sie
eines an oder suchen Sie selbst eine Partie. Läuft Ihre Zeit ab, wertet FICS das selbst; läuft
die des Gegners ab, fordert mbChess den Sieg ein („flag“).

In die Eingabezeile können Sie jeden FICS-Befehl schreiben, etwa `say Viel Glück!` (an den
Gegner), `tell Name Text`, `finger Name` (Angaben zu einem Spieler) oder `who` (wer ist da).
`help` zeigt die Hilfe von FICS.

## Lichess

**Online → Lichess (lichess.org)…** verbindet mit Lichess, dem großen freien Schachserver.
mbChess spielt dort über die **Board-API** von Lichess: Sie ziehen selbst, auf dem Brett in
mbChess oder auf dem DGT-Brett. Engines dürfen Ihnen auf Lichess nicht helfen; Partien einer
Engine (Bot-Konten) bietet mbChess deshalb nicht an.

Lichess verlangt ein Konto (kostenlos) und einen **persönlichen Zugangs-Token**. So erhalten Sie
ihn:

1. Im Anmeldefenster **Token auf lichess.org erstellen…** anklicken. Die Seite von Lichess öffnet
   sich mit den Rechten, die mbChess braucht („Play games with the board API“, „Create, accept,
   decline challenges“, „Create, update, and join tournaments“ und „Read followed players“), schon
   angekreuzt. Ein Token aus mbChess 0.1.38 oder älter hat die beiden letzten Rechte noch nicht;
   für Turniere und Freunde erstellen Sie einmal einen neuen.
2. Bei Lichess anmelden, unten **Erstellen** klicken und den Token (beginnt mit `lip_`) kopieren.
3. Den Token in das Feld **Token** einfügen und **Verbinden** klicken.

Mit **Token auf diesem Rechner merken** speichert mbChess den Token in seinen Einstellungen; sonst
fragt es beim nächsten Mal wieder. Einen Token, den Sie nicht mehr brauchen, löschen Sie auf
lichess.org unter Einstellungen → API-Zugriffstoken.

Nach der Anmeldung suchen Sie im Fenster Online eine Partie: ohne Gegner ein offenes Gesuch an
alle (es bleibt bestehen, bis ein Gegner gefunden ist oder Sie **Suche beenden** klicken), mit dem
Namen eines Lichess-Spielers eine Herausforderung an ihn. Herausforderungen an Sie erscheinen
fett in der Liste; ein Doppelklick nimmt sie an. Läuft beim Verbinden schon eine Partie Ihres
Kontos (etwa im Browser begonnen), übernimmt mbChess sie mit allen Zügen. Uhr, Remis, Aufgabe und
Zeitüberschreitung entscheidet Lichess. In die Eingabezeile schreiben Sie dem Gegner (Chat der
Partie). **Revanche** fordert den letzten Gegner mit vertauschten Farben erneut heraus.

Eine Liste der Spieler, die gerade auf eine Partie warten, gibt Lichess an Programme nicht heraus;
den Gegner zu einem Gesuch sucht Lichess selbst aus. Darunter zeigt das Fenster Online deshalb
zwei andere Listen:

- **Turniere**: die laufenden und demnächst beginnenden Arena-Turniere von Lichess (normales
  Schach) mit Bedenkzeit, Teilnehmerzahl und Restzeit oder Beginn. **Mitspielen** (oder ein
  Doppelklick) meldet Sie an; Lichess lost Ihnen dann nach jeder Partie sofort den nächsten Gegner
  zu, und die Partien laufen auf dem Brett wie jede andere, auch auf dem DGT-Brett. **Verlassen**
  meldet Sie ab; beim Trennen der Verbindung tut mbChess das selbst. **Aktualisieren** lädt die
  Liste neu.
- **Freunde**: die Spieler, denen Sie auf Lichess folgen, mit „online“, „spielt gerade“ oder
  „offline“ (jede Minute aktualisiert). **Herausfordern** (oder ein Doppelklick) fordert den
  gewählten Spieler mit der Bedenkzeit, Farbe und Wertung aus „Partie suchen“ heraus. Wem Sie
  folgen, legen Sie auf lichess.org im Profil des Spielers fest.

![Turniere im Fenster Online](images/lichess-tournaments.png)

![Eine Partie auf Lichess](images/lichess.png)

## Gegen ein anderes mbChess (eigener Server)

Zwei mbChess spielen auch direkt miteinander, ohne Schachserver: im selben **WLAN** (oder
Netzwerk) oder über das **Internet**. Ein mbChess bietet die Partie an, das andere tritt bei. Auf
jeder Seite spielt ein Mensch (am Brett oder am DGT-Brett) oder eine Engine; so lassen sich auch
zwei Engines auf zwei Rechnern gegeneinander antreten.

**Partie anbieten.** **Online → Partie anbieten (eigener Server)…** fragt nach Ihrem Namen (aus
dem aktiven Spieler, siehe Spielerverwaltung), wer hier spielt (Sie selbst oder eine Engine mit
Spielstärke und Threads), Ihrer Farbe (Weiß, Schwarz oder Zufall), der Bedenkzeit (Minuten und
Sekunden pro Zug; 0 + 0 spielt ohne Uhr) und dem Port (Vorgabe 16016). Danach wartet mbChess auf
einen Gegner. Das Fenster Online zeigt die Adresse dieses Rechners, den Port und einen
fünfstelligen **Beitrittscode**; nur wer den Code kennt, kann beitreten. Nach einer Partie wartet
mbChess auf den nächsten Gegner, bis Sie **Trennen** klicken.

![Partie anbieten](images/lan-host.png)

**Partie beitreten.** **Online → Partie eines anderen mbChess beitreten…** listet die Partien,
die im WLAN angeboten werden. Klicken Sie eine an (Adresse und Port werden übernommen), geben Sie
den Beitrittscode ein und wählen Sie, wer hier spielt. Über das Internet tragen Sie Adresse und
Port aus der Einladung selbst ein. Sobald die Verbindung steht, beginnt die Partie.

![Partie beitreten](images/lan-join.png)

**Über das Internet.** Der Router des Anbieters muss den Port (TCP, Vorgabe 16016) an dessen
Rechner weiterleiten („Portweiterleitung“ oder „Portfreigabe“ in den Einstellungen des Routers);
der Gegner gibt dann die öffentliche Adresse dieses Routers ein (sie steht in den Einstellungen
des Routers oder auf Seiten wie „Wie ist meine IP“). Eine Firewall auf dem Rechner muss mbChess
eingehende Verbindungen erlauben; Windows fragt beim ersten Anbieten danach. Für die Suche im
WLAN nutzt mbChess zusätzlich UDP-Port 16017.

**mbChess AMIGA in WinUAE.** Läuft der Gegner mbChess AMIGA im Emulator WinUAE, hängt die Verbindung
von dessen Netzwerk ab (in WinUAE unter **Hardware → Expansions**):

- **bsdsocket.library** (WinUAE stellt den TCP/IP-Stack): Der Amiga benutzt Adresse und Netzwerk
  des PCs. Dafür mbChess AMIGA 1.0.5 oder neuer verwenden.
- **uaenet.device mit SLIRP** (ohne Zusatzprogramm): Der Amiga sitzt wie hinter einem Router, meist
  mit der Adresse 10.0.2.15, und ist von außen nicht erreichbar.
    - *Der Amiga bietet an:* In die Konfigurationsdatei von WinUAE (.uae) gehört die Zeile
      `slirp_ports=16016` (WinUAE dabei beenden, danach neu starten). Ohne sie steht die Partie zwar in der Liste,
      die Verbindung wird aber verweigert. Die Adresse ist die des PCs mit WinUAE, auf demselben PC
      127.0.0.1.
    - *Dieses mbChess bietet an:* Der Amiga findet die Partie nicht von selbst. Dort Adresse, Port und
      Beitrittscode eintippen; läuft WinUAE auf demselben PC, ist die Adresse 10.0.2.2. Steht
      `slirp_ports=16016` in der Konfiguration, belegt WinUAE den Port 16016 auf seinem PC. mbChess
      nimmt dann den nächsten freien Port, meist 16018; das Fenster Online zeigt ihn an.
- **uaenet.device mit der Netzwerkkarte des PCs** (braucht das Programm Npcap): Der Amiga bekommt eine
  eigene Adresse im Heimnetz, und die Suche geht in beide Richtungen. Im WLAN lassen manche
  Karten und Router das nicht zu.

Hat der PC mehrere Netzwerkverbindungen (zum Beispiel LAN und VPN), kann seine Partie auf dem Amiga
mehrmals mit verschiedenen Adressen in der Liste stehen. Es ist dieselbe Partie; am besten nehmen
Sie die Adresse aus dem Heimnetz.

Während der Partie gehen Züge, Uhrzeiten, Remisangebote, Aufgabe, Revanche (mit vertauschten
Farben) und Nachrichten direkt zwischen den beiden mbChess hin und her. Spielt bei Ihnen eine
Engine, können Sie ein Remisangebot noch einige Züge lang annehmen; ziehen Sie selbst, ist es abgelehnt. Möchte der Gegner eine
Revanche, fragt mbChess nach; mit **Annehmen** beginnt die neue Partie. Matt, Patt und Remis nach
den Regeln erkennen beide Seiten selbst; bricht die Verbindung ab, endet die Partie ohne Ergebnis.
Spielt auf einer Seite eine Engine, schickt mbChess ihre Bewertung mit jedem Zug mit: Die
**Bewertungsgrafik** zeigt so auf beiden Rechnern die Bewertungen beider Engines (auch gegen
mbChess AMIGA, sobald es die Bewertung ebenfalls mitschickt). Züge eines Menschen und Buchzüge
haben keine Bewertung.

![Eine Partie gegen ein anderes mbChess](images/lan-game.png)

### Kamera: sich beim Spielen sehen

In einer Partie gegen ein anderes mbChess können sich beide Spieler über ihre Webcams sehen.
**Online → Kamera-Fenster zeigen** öffnet das Fenster **Kamera**: oben groß das Bild Ihres
Gegners, unten links klein Ihr eigenes (gespiegelt, wie in einem Spiegel). Wählen Sie die Kamera
aus der Liste und klicken Sie **Kamera einschalten**. Die Kamera ist bei jedem Start von mbChess
aus und geht erst an, wenn Sie sie einschalten; **Kamera ausschalten** beendet die Übertragung
sofort. Ihr Gegner sieht Ihr Bild nur, solange Ihre Kamera an ist; schaltet er seine ein, meldet
mbChess das in der Statuszeile.

Es gibt nur Bilder, keinen Ton. Die Bilder (etwa zehn pro Sekunde, 320 × 240 Punkte) gehen über
dieselbe Verbindung wie die Züge, also über denselben Port; eine zweite Portweiterleitung ist
nicht nötig. Ist die Verbindung langsam, lässt mbChess Bilder aus; die Züge warten nie auf ein
Bild. Das Kamera-Fenster gibt es nur in Partien gegen ein anderes mbChess (ab Version 0.1.40),
nicht auf FICS oder Lichess. macOS fragt beim ersten Einschalten, ob mbChess die Kamera
benutzen darf.

![Das Fenster Kamera während einer Partie](images/lan-camera.png)

## Per E-Mail einladen

**Online → Per E-Mail einladen…** (auch im Fenster Online) lädt eine Person zu einer Partie
gegen Sie ein. mbChess fragt nach ihrer E-Mail-Adresse und öffnet Ihr E-Mail-Programm mit
einer fertigen Einladung, die Sie nur noch abschicken. Bei FICS steht darin, unter welchem Namen
Sie angemeldet sind und mit welchem Befehl (`match Ihr-Name Minuten Sekunden`) der Eingeladene
Sie herausfordert, bei Lichess ein Link, der auf lichess.org „Mit einem Freund spielen“ gegen Sie
öffnet; bei einer selbst angebotenen Partie (eigener Server) Adresse, Port und Beitrittscode.
Die Adresse fragt mbChess vorher ab: im WLAN die dieses Rechners, über das Internet die
öffentliche Ihres Routers. Dazu steht darin, wo es mbChess gibt. Die Bedenkzeit nimmt mbChess
bei FICS und Lichess aus „Partie suchen“. mbChess verschickt selbst nichts; ohne
E-Mail-Programm legt es die Einladung in die Zwischenablage und zeigt sie an.

# Partien öffnen und speichern

## PGN-Dateien

**Datei → Partie öffnen (PGN, ChessBase)** (Strg+O) liest eine PGN-Datei mit Varianten,
Kommentaren, Symbolen ($1, $2 …) und Bewertungen (`[%eval]`). **Datei → Partie als PGN speichern** (Strg+S)
schreibt die Partie samt Varianten, Kommentaren und den Bewertungen der Engine.

Enthält die Partie Züge, Varianten oder Kommentare, die noch nicht gespeichert sind, fragt
mbChess nach, bevor sie verloren gehen (beim Beenden, bei einer neuen Partie, beim Öffnen einer
anderen Partie, einer neuen Stellung), und bietet **Partie speichern…** an.

### Pfeile, Felder und Bewertungen in Kommentaren

PGN-Dateien aus ChessBase, Lichess und vielen Schachkursen enthalten in den Kommentaren Befehle
für farbige Felder (`[%csl Gd4,Re5]`) und Pfeile (`[%cal Gg1f3]`). mbChess zeichnet sie auf
das Brett, sobald Sie zu dem Zug gehen (grün, gelb, rot, blau); in der Notation erscheint nur
der Text.

Sie können solche Markierungen auch selbst zeichnen, wie auf Lichess: Mit der **rechten
Maustaste** auf ein Feld klicken färbt das Feld, mit gedrückter rechter Maustaste zu einem
anderen Feld ziehen zeichnet einen Pfeil. Ohne Taste wird es grün, mit **Umschalt** (oder
Strg) rot, mit **Alt** blau, mit **Alt+Umschalt** gelb. Dieselbe Markierung noch einmal
entfernt sie, eine andere Farbe ersetzt sie. Beim Nachspielen und Analysieren kommen die
Markierungen in den Kommentar des aktuellen Zugs und werden mit der Partie gespeichert; in einer
laufenden Partie und im Training sind sie nur Notizen für die aktuelle Stellung. Ein ChessBase-Bewertungsprofil (`[%evp …]`) wird zu den Bewertungen der Hauptvariante
und damit zum Bewertungsgraphen. Umlaute stimmen auch in älteren Dateien, die nicht in UTF-8,
sondern im Windows-Zeichensatz gespeichert sind.

## Partiedatenbanken

Enthält die Datei mehrere Partien, erscheint das Fenster **Partien** mit einer Liste: Nummer,
Weiß, Elo, Schwarz, Elo, Ergebnis, Züge, ECO, Datum, Turnier, Ort und Runde. Ein Klick auf eine
Spaltenüberschrift sortiert, das Suchfeld filtert nach Spieler, Turnier, Ort, ECO oder Jahr.
Doppelklick oder Enter lädt eine Partie. **Datei → Vorherige Partie** (Strg+Bild↑) und
**Nächste Partie** (Strg+Bild↓) blättern durch die (gefilterte) Liste.

Große Dateien (60.000 Partien und mehr) liest mbChess im Hintergrund ein; Sie können
währenddessen weiterarbeiten.

### Datenbanken bearbeiten

Das Menü **Datei → Datenbank** (und das Kontextmenü der Liste mit der rechten Maustaste):

- **Partie in Datenbank speichern…** hängt die Partie auf dem Brett an eine PGN-Datei an. Sie
  können eine vorhandene Datei wählen oder einen neuen Namen eingeben; vorgeschlagen wird die
  geöffnete Datenbank, sonst die zuletzt benutzte.
- **Änderungen der Partie in die Datenbank zurückschreiben** ersetzt die aus der Liste geladene
  Partie durch die Partie auf dem Brett, etwa nachdem Sie Kommentare, Varianten oder Pfeile
  ergänzt haben. mbChess fragt vorher nach und nennt beide Partien.
- **Markierte Partien löschen** (Taste Entf in der Liste) löscht die ausgewählten Partien. Mit
  Strg- und Umschalt-Klick markieren Sie mehrere.
- **Doppelte Partien suchen** findet Partien mit denselben Spielern, demselben Datum, Ergebnis
  und denselben Zügen. Sie können sie anzeigen lassen oder die überzähligen Kopien gleich löschen;
  die erste Partie jeder Gruppe bleibt.
- **Partien mit der Brettstellung suchen** zeigt alle Partien, deren Hauptvariante die Stellung
  auf dem Brett erreicht, auch über Zugumstellung. Bauen Sie die Stellung dazu vorher auf oder
  spielen Sie die Züge.
- **Alle Partien zeigen** hebt eine solche Auswahl wieder auf (ebenso der Knopf über der Liste).

Vor jeder Änderung bleibt die alte Datei als `<Name>.pgn.bak` erhalten. Die PGN-Kopien von
ChessBase-Datenbanken werden nicht geändert (sie würden neu erstellt); speichern Sie Partien
daraus in eine eigene PGN-Datenbank.

## ChessBase-Datenbanken

mbChess öffnet auch ChessBase-Datenbanken im Format `.cbh` (mit den Begleitdateien `.cbg`,
`.cba`, `.cbp`, `.cbt` … im selben Ordner). Wählen Sie bei **Datei → Partie öffnen** einfach die
`.cbh`-Datei. Beim ersten Öffnen wandelt mbChess die Datenbank einmal in eine PGN-Kopie um
(mit Fortschrittsanzeige); danach öffnet sie sofort. Ändert sich die Datenbank in ChessBase,
wird die Kopie neu gemacht. Übernommen werden Spieler, Elo, Turnier, Ort, Datum, Runde, ECO,
Varianten, Textkommentare (in der Sprache des Programms, sonst englisch oder deutsch), Symbole sowie farbige Felder und
Pfeile.

**Datei → ChessBase → ChessBase-Datenbank (.cbh) in PGN umwandeln…** schreibt die Partien als
PGN-Datei, die Sie behalten und weitergeben können; vorgeschlagen wird der Ordner `Chessbooks`.
Gelöschte Partien, reine Texteinträge und Chess960-Partien werden übersprungen; ist eine Partie
beschädigt oder enthält sie einen Nullzug, wird sie bis zu dieser Stelle übernommen. Das neuere ChessBase-Format
`.cbv` (Archiv) und `.cbone` liest mbChess nicht; speichern Sie solche Datenbanken in ChessBase
als `.cbh`.

## FEN

**Datei → Stellung aus FEN setzen** stellt eine Stellung aus einer FEN-Zeile auf das Brett,
**Datei → FEN kopieren** legt die FEN der aktuellen Stellung in die Zwischenablage. Die FEN
steht außerdem immer unter dem Brett.

## Diagramme und PDF

Unter **Datei → Diagramm und PDF**:

- **Diagramm als Bild kopieren** (Strg+Umschalt+C) legt die Stellung als Bild in die
  Zwischenablage, zum Einfügen in ein Textprogramm, eine E-Mail oder ein Forum.
- **Diagramm als Bild speichern…** schreibt sie als PNG-Datei (800 × 800 Pixel).
- **Partie als PDF exportieren…** schreibt die Partie als PDF-Dokument (A4) mit Spielern,
  Turnier und Ergebnis, den Zügen mit Kommentaren und Varianten und mit Diagrammen. Vorher
  wählen Sie, nach wie vielen Zügen jeweils ein Diagramm kommt, ob nach Kommentaren mit Pfeilen
  oder farbigen Feldern ein Diagramm folgt, ob die Schlussstellung gezeigt wird und ob die
  Varianten mit hinein sollen. Das PDF öffnet sich danach im PDF-Betrachter.

Die Diagramme haben die Brettoptik und die Figuren, die Sie gerade eingestellt haben, und
zeigen Pfeile und farbige Felder aus dem Kommentar des Zugs.

# Notation, Varianten und Kommentare

Die Notation zeigt einen Zug pro Zeile (Nummer, Weiß, Schwarz). Kommentare stehen kursiv in
eigenen Zeilen, Varianten eingerückt in Klammern.

| Aktion | Wirkung |
| --- | --- |
| Klick auf einen Zug | springt zu dieser Stellung |
| ← / → | einen Zug zurück / vor |
| Pos1 / Ende | zum Anfang / zum Ende |
| Klick in den Bewertungsgraphen | springt zu diesem Zug |

Außerhalb einer laufenden Partie wird ein Zug mitten in der Partie zu einer neuen Variante.
Das Kontextmenü (rechte Maustaste) eines Zuges bietet:

- **Variante hochstufen**: die Variante wird zur Hauptvariante.
- **Ab hier löschen**: entfernt den Zug und alles danach.
- **Kommentar bearbeiten…**: Kommentar nach dem Zug schreiben oder ändern.

## Schachnotation lesen

Ein Zug in Kurzschrift besteht aus der **Figur** und dem **Zielfeld**: **Sf3** heißt, ein
Springer zieht nach f3. Bei Bauern fehlt der Buchstabe: **e4**. Woher die Figur kommt, steht
nur dabei, wenn zwei gleiche Figuren auf das Feld ziehen könnten.

| Zeichen | Bedeutung |
| --- | --- |
| **K D T L S** | König, Dame, Turm, Läufer, Springer (englisch **K Q R B N**, als Figurinen **♔ ♕ ♖ ♗ ♘**) |
| **e4** | ein Bauer zieht nach e4 (Bauern haben keinen Buchstaben) |
| **16.** / **16…** | der 16. Zug von Weiß / von Schwarz; **16.Ld3 Lg6** ist der ganze 16. Zug |
| **x** | schlägt: **Lxf7**; ein Bauer nennt seine Linie: **exd5** |
| **Sbd7**, **T1e2** | Zusatzangabe: der Springer von der b-Linie, der Turm von der 1. Reihe |
| **+** / **#** | Schach / Matt |
| **O-O** / **O-O-O** | kurze / lange Rochade (auch 0-0, 0-0-0) |
| **e8=D** | Umwandlung: der Bauer wird auf e8 zur Dame |
| **e.p.** | en passant, Schlagen im Vorbeigehen (oft weggelassen) |

Hinter einem Zug bewerten Zeichen den Zug, am Ende einer Zugfolge die Stellung:

| Zug | Bedeutung | Stellung | Bedeutung |
| --- | --- | --- | --- |
| **!!** | glänzender Zug | **=** | ausgeglichen |
| **!** | guter Zug | **⩲** / **⩱** | Weiß / Schwarz steht etwas besser |
| **!?** | interessanter Zug | **±** / **∓** | Weiß / Schwarz steht deutlich besser |
| **?!** | zweifelhafter Zug, Ungenauigkeit | **+−** / **−+** | Weiß / Schwarz gewinnt |
| **?** | Fehler | **∞** | unklar |
| **??** | grober Fehler, Patzer | **□** | der einzige gute Zug |

Was in **runden Klammern** steht, ist eine **Variante**: ein Zug, der nicht gespielt wurde, und
wie es danach weitergegangen wäre. Ein Beispiel aus der Partieanalyse:

> **16.Ld3?!** Ungenauigkeit: Stellung danach: leichter Vorteil für Schwarz (−0.70). Besser
> war 16.dxc5 (+0.00). **(16.dxc5 Sxc5 17.Sf1 Lg6 18.Le3 a6 19.Sh4 Le4 =)**

Gelesen: Im 16. Zug zog Weiß den Läufer nach d3, ein zweifelhafter Zug. Danach sieht die Engine
Schwarz um etwa 0,7 Bauern vorn. Besser wäre 16.dxc5 gewesen (der d-Bauer schlägt auf c5), danach ist die Stellung ausgeglichen; die Klammer zeigt, wie es
weitergehen könnte, und endet mit **=**. Wie man die Zahlen der Engine liest, steht unter
„Bewertungen lesen“. Zum Üben gibt es **Training → Notation lesen** und in der Schachschule das
Kapitel „Notation lesen“.

# Analyse

## Engine-Analyse

**Engines → Engine-Analyse** (Alt+F2) lässt eine Engine ohne Zeitlimit an der Stellung auf dem
Brett rechnen. Das Engine-Fenster zeigt für jede Zeile die Bewertung, die Tiefe und die
Hauptvariante. Die Analyse folgt jedem Zug und jedem Blättern.

![Engine-Analyse mit drei Zeilen](images/analysis.png)

- **Engines → Analyse-Engine** wählt die Engine.
- **Engines → Analyse-Zeilen** stellt 1 bis 5 Zeilen ein (MultiPV). Manche Engines zeigen nur
  eine Zeile.

Die Bewertung der besten Zeile wird am Zug gespeichert; sie erscheint im Bewertungsgraphen und
in der gespeicherten PGN. Während einer laufenden Partie gegen Engine oder Uhr und während einer
Trainingsaufgabe ist die Analyse gesperrt.

## Partie analysieren

**Engines → Partie analysieren …** (Strg+Umschalt+A) lässt eine Engine jede Stellung der
Hauptvariante für eine feste Zeit prüfen. Im Dialog wählen Sie die Engine, die **Zeit pro
Zug** (1 bis 60 Sekunden), die Zahl der Kerne und ob die Züge beider Seiten oder nur von Weiß
oder Schwarz markiert werden; mbChess nennt die erwartete Dauer. Während der Analyse folgt das
Brett der geprüften Stellung; **Abbrechen** beendet sie.

mbChess vergleicht danach jeden gespielten Zug mit dem besten Zug der Engine und misst, wie
stark die Gewinnchancen sinken (wie bei lichess.org):

| Zeichen | Bedeutung | Verlust an Gewinnchancen |
| --- | --- | --- |
| ?! | Ungenauigkeit | ab 10 % |
| ? | Fehler | ab 20 % |
| ?? | grober Fehler | ab 30 % |

Allein die Gewinnchancen entscheiden nicht immer: Wer ein erzwungenes Matt zulässt, bekommt
mindestens ein „?“, bei einem Matt in bis zu drei Zügen ein „??“, auch wenn die Stellung
vorher schon verloren war.

### Erklärungen wie bei Fritz

Zu jedem markierten Zug schreibt mbChess eine **farbige Erklärung** in die Partie, z. B.:

> **Grober Fehler:** Weiß verliert einen Springer: 4…Dg5 5.Lxf7+ Kd8 6.O-O Dxe5. Besser war
> 4.Sxd4 (+1.15).

Die Erklärung nennt, was der Zug anrichtet:

- **Matt zugelassen** oder **Matt verpasst**, mit der Mattfolge,
- **Materialverlust** (Bauer, Figur, Qualität, Turm, Dame) mit der Widerlegung der Engine,
  oder Material, das der bessere Zug **gewonnen hätte**,
- sonst die **Stellung danach** („klarer Vorteil für Schwarz (−1.45)“),
- und den **besseren Zug** mit Bewertung.

Auf dem Brett zeigen zwei **Pfeile** den besseren Zug (grün) und die Antwort, die der Fehler
erlaubt (rot). Der bessere Zug wird mit der Fortsetzung der Engine als **Variante** eingefügt
(abschaltbar); am Ende der Variante steht die Stellungsbewertung (=, ⩲, ±, +−).
**Starke einzige Züge mit „!“ markieren** kennzeichnet Züge, die als einzige den Vorteil oder
das Gleichgewicht halten („Starker Zug: der einzige Zug, der den Vorteil hält. Zweitbester
Zug war …“). Dafür rechnet die Engine zwei Zeilen; Engines ohne MultiPV (Fruit, Toga …)
vergeben kein „!“. Ohne **Fehler erklären** schreibt mbChess nur „Besser war …“.

In der Zugliste stehen die Zeichen und Erklärungen in Farbe: **??** rot, **?** orange,
**?!** ocker, **!** grün, die Zusammenfassung am Partieanfang blau („Analyse mit Stockfish,
2 Sekunden pro Zug. Weiß: 2 ?!, 1 ?, 0 ??, Genauigkeit 84,3 %. …“). Die Farben passen sich dem
dunklen Design an. Die Erklärungen bleiben beim Speichern als PGN-Kommentar erhalten, auch
in anderen Programmen lesbar; mbChess erkennt sie beim Laden wieder.

Stellungen in den Syzygy-Endspieldatenbanken beurteilt mbChess exakt, etwa „Gewinn
verschenkt (Endspieldatenbank).“ **Frühere Markierungen entfernen** löscht vorher die Zeichen
und Erklärungen einer älteren Analyse, eigene Kommentare bleiben. Eine neue Analyse ersetzt
die Erklärungen der alten immer.

### Analysebericht

Nach der Analyse öffnet sich der **Analysebericht**: oben für jede Seite die Zahl der
Ungenauigkeiten, Fehler und groben Fehler, der durchschnittliche Verlust in Hundertstel-Bauern
und die **Genauigkeit** in Prozent, darunter alle markierten Züge mit ihrer Erklärung in
Farbe. **Zeigen** filtert nach „Nur Fehler und grobe Fehler“, „Nur Weiß“ oder „Nur Schwarz“.
Ein Klick auf einen Zug zeigt ihn auf dem Hauptbrett, **Nachspielen** öffnet die Alternative
auf einem eigenen Brett. Der Bericht kann offen bleiben, während Sie die Partie durchgehen.

### Alternativen auf eigenem Brett nachspielen

**Engines → Alternative auf eigenem Brett nachspielen …** (Strg+Umschalt+R), **Nachspielen** im
Analysebericht oder **Auf eigenem Brett nachspielen …** im Kontextmenü der Zugliste öffnet ein
eigenes Fenster mit einem **virtuellen Brett**. Es beginnt in der Stellung vor dem Zug und
zeigt die Alternative, z. B. „Alternative zu 4.Sxe5??: 4.Sxd4“, daneben den gespielten Zug zum
Vergleich. Mit den Pfeilknöpfen oder den Pfeiltasten (Pos1, Ende) gehen Sie die Alternative
Zug für Zug durch; ein Klick auf einen Zug springt dorthin. Sie können auch **eigene Züge**
auf dem Brett ausprobieren, sie werden als Varianten nur auf diesem Brett eingetragen.
**Engine bewertet die Stellung** lässt die Analyse-Engine jede Stellung bewerten und zeigt
ihre beste Fortsetzung. **Von vorn** nimmt Ihre eigenen Züge zurück. Die Partie im
Hauptfenster bleibt unverändert. Während einer laufenden Partie rechnet auf diesem Brett keine
Engine mit.

Speichern Sie die Partie (Datei → Speichern), um die Analyse zu behalten. Während einer
laufenden Partie ist die Analyse gesperrt.

## Eröffnungsbaum

**Ansicht → Eröffnungsbaum** zeigt neben dem Engine-Fenster, welche Züge in der Stellung auf
dem Brett in Ihren Partiedatenbanken gespielt wurden: wie oft, mit welchem Ergebnis (ein
Balken Weiß / remis / Schwarz), mit welcher durchschnittlichen Elo-Zahl und wann zuletzt. Ein
Klick auf einen Zug spielt ihn auf dem Brett. Als Quelle wählen Sie oben:

- **Offene Partiedatenbank**: die PGN-Datei, die in der Partieliste geöffnet ist,
- **Alle Datenbanken im Ordner Chessbooks**,
- **PGN-Datei wählen …**: eine eigene Datei.

Der Baum wird im Hintergrund aufgebaut (bei großen Dateien mit Fortschrittsanzeige) und enthält
die ersten 40 Züge jeder Partie. In Stellungen der Syzygy-Endspieldatenbanken zeigt er statt der
Statistik das exakte Ergebnis jedes Zuges (gewinnt, remis, verliert, mit DTZ). Während einer
Partie und in Chess960 bleibt der Baum leer.

## Bewertungen lesen

Bewertungen gelten aus der Sicht von Weiß und werden in Bauerneinheiten angegeben: +1.00
heißt, Weiß steht etwa einen Bauern besser; −0.50 heißt, Schwarz steht etwas besser. „#3“
bedeutet Matt in drei Zügen für Weiß, „#−3“ für Schwarz.

| Zahl | Bedeutung |
| --- | --- |
| 0.00 bis ±0.30 | ausgeglichen (=) |
| ±0.30 bis ±0.70 | leichter Vorteil (⩲ / ⩱) |
| ±0.70 bis ±2.00 | deutlicher Vorteil (± / ∓) |
| über ±2.00 | meist gewonnen (+− / −+) |

# Stellung aufbauen

**Partie → Stellung aufbauen** (Strg+E) öffnet den Brett-Editor mit einem leeren Brett.

![Der Brett-Editor](images/editor.png)

- **Figuren setzen**: eine Figur aus der Leiste oben (Schwarz) oder unten (Weiß) aufs Brett
  ziehen, oder die Figur anklicken und dann beliebig viele Felder anklicken.
- **Verschieben**: Figuren auf dem Brett ziehen; mit gedrückter Strg-Taste wird kopiert.
- **Entfernen**: die Figur vom Brett ziehen oder mit der rechten Maustaste anklicken.
- **Brett leeren** und **Grundstellung** setzen das Brett zurück, **Aktuelle Stellung** holt die
  Stellung der laufenden Partie in den Editor.

Rechts stellen Sie ein, wer am Zug ist (Weiß, Schwarz oder „Vom Programm bestimmt“: die Seite im
Schach, sonst Weiß), die erlaubten Rochaden, das En-passant-Feld und die Zugnummer. In der
FEN-Zeile unten können Sie auch eine FEN eintippen oder einfügen und mit Enter übernehmen.
**Stellung laden…** und **Stellung speichern…** lesen und schreiben `.fen`-Dateien.

mbChess prüft die Stellung laufend (Könige, Bauern auf der Grundreihe, Schach der Seite, die
nicht am Zug ist) und zeigt das Ergebnis unter der FEN. **Übernehmen** stellt die Stellung als
Analysebrett ins Hauptfenster; „Neue Partie“ bietet dann **Von der Stellung auf dem Brett aus
spielen** an.

# Mattsuche

**Training → Mattsuche …** (Strg+M, Werkzeugleiste) sucht in der Stellung auf dem Brett ein Matt.
Anders als die Aufgaben unter „Matt finden“ funktioniert sie mit jeder Stellung, etwa einer, die
Sie mit dem Brett-Editor aufgebaut haben.

![Die Mattsuche hat ein Matt in 2 gefunden](images/mate.png)

| Einstellung | Bedeutung |
| --- | --- |
| **Engine** | Vorgabe ist Stockfish, der eine eigene Mattsuche hat |
| **Matt in höchstens** | die Zahl der Züge |
| **Zeitlimit** | wie lange höchstens gesucht wird |
| **Auch Nebenlösungen suchen (Duale)** | prüft, ob auch andere Züge matt setzen (langsamer, nur Engines mit MultiPV) |

**Suche starten** beginnt die Suche. mbChess zeigt die Lösung in Kurzschreibweise, ob es ein
kürzeres Matt gibt und ob Nebenlösungen existieren. **Als Variante übernehmen** fügt die
Lösung in die Partie ein; mit der Pfeiltaste nach rechts gehen Sie sie durch.

# Engines

## Mitgelieferte Engines

| Engine | Stärke | Besonderheit |
| --- | --- | --- |
| Stockfish | eine der stärksten Engines | neuronales Netz, Mattsuche, Syzygy |
| Stockfish (dev) | meist noch etwas stärker als Stockfish 19 | die aktuelle Entwicklungsversion von Stockfish (Stand des Quelltexts siehe „Engines verwalten“, z. B. „Stockfish dev-20261130-96b1f64“), dafür weniger erprobt als die Release-Version |
| Arasan | sehr stark | Syzygy, eigenes Buch |
| Viridithas | sehr stark | neuronales Netz, Syzygy |
| Texel | sehr stark | neuronales Netz, Syzygy und Gaviota, Spielstärke einstellbar |
| Patricia | stark, sehr angriffslustig | neuronales Netz, Syzygy, Spielstärke einstellbar |
| Toga II, Fruit | mittel bis stark | klassisch, PolyGlot-Buch |
| Glaurung | mittel bis stark | klassisch |
| Rodent IV | stark | klassisch, 38 Persönlichkeiten (Tal, Petrosjan, Morphy …), Spielstärke einstellbar |
| GNU Chess | mittel | Version 6.3.0, eigenes Buch |
| Phalanx | mittel | klassisch, XBoard-Protokoll, eigenes Buch |
| Sjeng | mittel | klassisch, XBoard-Protokoll, spielt auch Schachvarianten |
| Tarrasch Toy Engine | schwach | klein und einfach, gut für Anfänger |

Crafty wird nicht mitgeliefert, weil seine Lizenz die Weitergabe verbietet. Wer mbChess selbst
baut, bekommt Crafty im Build-Ordner unter `bin/engines/crafty` (Programm `crafty` bzw.
`crafty.exe`, die Fassung ohne AVX2 `crafty-compat` und das Eröffnungsbuch `book.bin`). Kopiere diesen ganzen Ordner `crafty` in den
Ordner `engines` neben dem Programm (unter Windows z. B. nach `C:\mbChess\engines\crafty`) und
starte mbChess neu. Crafty steht dann in der Engine-Liste. Es spricht nicht UCI, sondern das
ältere XBoard-Protokoll; mbChess erkennt das am Dateinamen, der deshalb mit „crafty“ beginnen muss.
Der Installer lässt diesen Ordner beim Aktualisieren stehen.

**Ältere Prozessoren:** Die mitgelieferten Engines gibt es unter Windows und Linux (x86-64) in
zwei Fassungen: eine schnelle für Prozessoren mit AVX2 (Intel und AMD seit etwa 2015) und eine
für ältere Prozessoren ohne AVX2 (Dateiname mit „-compat“, z. B. `stockfish-compat.exe`).
mbChess erkennt den Prozessor beim Start einer Engine und nimmt automatisch die passende; in der
Engine-Liste steht jede Engine nur einmal. Auf alten Prozessoren rechnet die Fassung ohne AVX2
etwas langsamer, auf neueren ändert sich nichts. Ausnahme ist Viridithas: Es gibt diese Engine nur
mit AVX2, auf älteren Prozessoren blendet mbChess sie deshalb aus.

**Wenn eine Engine abstürzt:** mbChess nennt in der Meldung den Grund (Fehlercode) und die
letzten Zeilen, die die Engine ausgegeben hat. „Der Prozessor kennt einen Befehl der Engine
nicht“ (Windows: Code 0xC000001D) heißt, dass die Engine für einen neueren Prozessor gebaut
wurde, etwa eine selbst hinzugefügte Engine mit AVX2 auf einem älteren Rechner.

## Engines verwalten

**Engines → Engines verwalten** zeigt alle Engines. Engines im Ordner `engines` neben dem
Programm stehen immer in der Liste.

![Die Engine-Verwaltung](images/engines.png)

- **Hinzufügen…** nimmt eine weitere UCI-Engine auf (die Programmdatei auswählen).
- **Entfernen** nimmt sie wieder aus der Liste; die Datei bleibt, wo sie ist.
- **Name** ändert den angezeigten Namen.
- **Engine-Optionen** zeigt alle Optionen, die die Engine meldet. Geänderte Optionen sind fett
  und werden der Engine bei jedem Start übergeben. **Standardwerte** setzt sie zurück.

Spielstärke, Kerne, Hash und Eröffnungsbücher stellen Sie im Dialog „Neue Partie“ ein.

# Eröffnungsbücher und Chessbooks

Im Dialog „Neue Partie“ legen Sie fest, woher die Engine ihre Eröffnungszüge nimmt.

- **Engine spielt aus dem Eröffnungsbuch**: ein Buch im PolyGlot-Format (`.bin`), bis zu einer
  einstellbaren Zugnummer. Eingebaut ist ein eigenes Buch mit rund 79.000 Stellungen: die
  benannten Eröffnungen von Lichess, rund 167.000 Turnierpartien von Spielern ab Elo 2300
  (Lichess-Übertragungen 2022 bis 2026) und die Repertoires „Moderne Wiener Partie“,
  „Nimzowitsch-Sizilianer“ und „Fort-Knox-Variante“ von Michael Bergmann.
  Weitere Bücher legen Sie in den Ordner `Openings` neben dem Programm.
- **Engine spielt auch aus Partiedatenbanken (Chessbooks)**: mbChess liest eine PGN-Datenbank
  (oder alle im Ordner `Chessbooks`) und spielt Züge, die in diesen Partien gut abgeschnitten
  haben, ähnlich wie Crafty mit seinen Büchern.
- **Eigenes Buch der Engine verwenden**: Fruit, Toga, GNU Chess und Arasan haben eigene Bücher.

Spielt die Engine einen Buchzug, steht „Buchzug: …“ im Engine-Fenster.

## ChessBase-Bücher

Eröffnungsbücher von ChessBase und Fritz (`.ctg` mit `.ctb` und `.cto` daneben) liest mbChess
direkt: Legen Sie alle drei Dateien in den Ordner `Openings` oder wählen Sie die `.ctg` im
Dialog „Neue Partie“; in der Liste steht dann „Name (ChessBase)“. Die Engine wählt die Züge nach
den Ergebnissen im Buch und nach den Markierungen: Hauptzüge und mit ! oder !! bewertete Züge
kommen öfter, rot markierte („nicht spielen“) und mit ?, ?? oder ?! bewertete nie. Im
Engine-Fenster steht, wie viele Partien das Buch zu dem Zug kennt und wie viel Prozent er
erzielt hat. Auch **Training → Eröffnungen → Eröffnungsbuch** übt mit einem ChessBase-Buch, dort
nur mit den Hauptzügen.

**Datei → ChessBase → ChessBase-Buch (.ctg) in PolyGlot umwandeln…** schreibt das Buch als
PolyGlot-Buch (`.bin`) bis zum 40. Halbzug, zum Beispiel für Engines, die ein eigenes
PolyGlot-Buch verwenden. Große Bücher brauchen dafür eine Minute und ergeben Dateien um 50 MB.

ChessBase-Datenbanken (`.cbh`) im Ordner `Chessbooks` oder im Dialog „Neue Partie“ dienen wie
PGN-Dateien als Chessbook; sie werden beim ersten Mal in eine PGN-Kopie umgewandelt.

# Endspiel-Datenbanken

Syzygy-Endspiel-Datenbanken enthalten das perfekte Ergebnis jeder Stellung mit wenigen
Steinen. Engines, die sie lesen können (Stockfish, Arasan, Viridithas, Texel, Patricia, Crafty),
spielen solche Endspiele damit fehlerfrei.

![Endspiel-Datenbanken herunterladen](images/tablebases.png)

**Engines → Endspiel-Datenbanken** zeigt, wie viele Tabellen vorhanden sind, und
lädt die Tabellen mit 3, 4 und 5 Steinen herunter: nur die Ergebnisse (WDL, etwa 378 MB) oder
dazu den Abstand zum nächsten Bauernzug oder Schlag (WDL + DTZ, etwa 939 MB, empfohlen). Ein
abgebrochener Download lässt sich später fortsetzen. Der Ordner ist `Syzygy` neben dem
Programm und lässt sich ändern.

**Gaviota-Tabellen** (Dateien `*.gtb.cp4`) enthalten zusätzlich die Zahl der Züge bis zum Matt.
Legen Sie sie in den Ordner `Gaviota` neben dem Programm oder wählen Sie im selben Dialog einen
anderen Ordner; mbChess lädt sie nicht selbst herunter (3–5 Steine, etwa 6,5 GB). Texel nutzt sie
beim Spielen, und mbChess zeigt in der Analyse (ohne Engine-Gegner und ohne Uhr) bei Stellungen
mit bis zu 5 Steinen das Ergebnis in der Statuszeile, zum Beispiel „Endspiel-Datenbank: Weiß setzt in
9 Zügen matt.“ In einer laufenden Partie erscheint dieser Hinweis nicht.

**Syzygy-Tabellen in mbChess selbst:** Liegen die Syzygy-Dateien im eingestellten Ordner, nutzt
mbChess sie auch ohne Engine. In der Analyse zeigt die Statuszeile bei Stellungen mit wenigen
Steinen das genaue Ergebnis, etwa „Weiß gewinnt (DTZ 12)“; der Eröffnungsbaum zeigt jeden Zug
mit seinem Ergebnis, und **Partie analysieren** beurteilt solche Stellungen exakt.

# Engine-Benchmark

**Datei → Benchmarks → Engine-Benchmark** lässt die ausgewählten Engines ein Rundenturnier
gegeneinander spielen: jede gegen jede, mit denselben Eröffnungen für beide Farben und gleichen
Bedingungen.

![Den Benchmark einstellen](images/benchmark.png)

| Einstellung | Bedeutung |
| --- | --- |
| **Teilnehmer** | die Engines (mindestens zwei) |
| **Bedenkzeit pro Partie** | zum Beispiel 5 min + 3 s pro Zug |
| **Partien pro Paarung** | bei einer geraden Zahl wird jede Eröffnung mit beiden Farben gespielt |
| **Threads**, **Hash** | gleich für alle; ein Thread ist der fairste Vergleich |
| **Spielstärke begrenzen** | alle Engines auf dieselbe Elo-Zahl |
| **Endspiel-Datenbanken** | standardmäßig aus, weil sie nur einigen Engines helfen |
| **Partien auf dem Brett verfolgen** | das Brett zeigt die laufende Partie mit Uhren und Bewertung |

Vor dem Start nennt mbChess die erwartete Dauer. Der Fortschritt steht in der Statusleiste;
über den Knopf daneben oder **Datei → Benchmarks → Benchmark abbrechen** brechen Sie ab.
Läuft eine Partie und wollen Sie den Benchmark auf dem Brett verfolgen, fragt mbChess vorher,
denn die Partie wird dann beendet.

Solange der Benchmark läuft, gehören Brett und Engines ihm: Neue Partie, Partien öffnen,
Stellung aufbauen, FEN einfügen, Mattsuche, Stellung vom DGT-Brett übernehmen und Engines
verwalten sind ausgegraut, bis er beendet oder abgebrochen ist.

**Datei → Benchmarks → Ergebnisse anzeigen** zeigt die Tabelle (der Sieger ist hervorgehoben)
und alle Partien mit Dauer; die Partien lassen sich als PGN speichern. Ein Turnier mit Namen,
Kreuztabelle, eigener PGN-Datei und Chess960 bietet **Spielen → Engine-Turnier** (Kapitel
„Das Menü Spielen“).

# DGT-Brett

mbChess spielt mit elektronischen Brettern von DGT, die über USB oder Bluetooth Classic
angeschlossen sind. Die Bretter erscheinen im System als serieller Anschluss (Windows „COMx“,
Linux `ttyACM0` oder `rfcomm0`). Bluetooth-Bretter müssen vorher im System gekoppelt werden.
Das DGT Pegasus (nur Bluetooth LE) wird nicht unterstützt.

## Einrichten

**Brett → DGT-Brett einstellen…** sucht beim Öffnen sofort nach einem Brett und zeigt, an
welchem Anschluss es antwortet, mit Name, Version und der Stellung auf dem Brett.

![DGT-Brett einstellen](images/dgt.png)

- **Anschluss**: „Automatisch (das erste gefundene Brett)“ oder ein bestimmter Anschluss.
  **Neu suchen (Re-Scan)** sucht erneut.
- **An den anderen Anschlüssen suchen**: ist das Brett nicht am gewählten Anschluss, werden die
  übrigen geprüft.
- **Brett selbst finden und verwenden**: beim Programmstart und immer, wenn das Brett
  eingesteckt oder eingeschaltet wird.
- **Ausrichtung**: „An der Grundstellung erkennen“ (Grundstellung aufstellen, mbChess erkennt,
  wie herum das Brett liegt) oder fest eingestellt.

## Spielen

**Brett → DGT-Brett verwenden** (Strg+D, Werkzeugleiste) schaltet das Brett ein und aus. Haken und
Symbol zeigen ein verbundenes Brett; ist keins gefunden, sucht ein Klick erneut, und mbChess
verbindet sich ohnehin, sobald das Brett angeschlossen oder eingeschaltet wird.
Führen Sie Ihre Züge auf dem Brett aus: Sobald das Brett kurz ruhig ist und genau ein gültiger
Zug passt, wird er gespielt. Den Zug der Engine zeigt die Statusleiste („DGT: bitte Sf6 auf dem
Brett ziehen“); führen Sie ihn auf dem Brett aus. „✓ stimmt mit der Partie überein“ bestätigt,
dass Brett und Partie gleich sind; sonst steht dort, auf wie vielen Feldern sie sich
unterscheiden.

**Brett → Stellung vom DGT-Brett übernehmen…** öffnet den Brett-Editor mit den Figuren, die auf
dem Brett stehen.

Wird das Brett aus- oder abgesteckt, meldet mbChess das und verbindet sich wieder, sobald es
antwortet.

Auch in Fernpartien (Menü **Online**) spielen Sie Ihre Züge auf dem DGT-Brett; den Zug des
Gegners zeigt die Statusleiste wie den einer Engine.

Während eines Engine-Benchmarks und einer Partie Engine gegen Engine pausiert das Brett: Züge
darauf werden ignoriert, die Statusleiste zeigt „DGT: pausiert …“. Danach arbeitet es von
selbst wieder.

# Bretter, Figuren, Klänge und Sprache

## Brett und Figuren

Im Menü **Brett** wählen Sie unter **Brettoptik** und **Figuren** aus vielen Themen: das graue
mbChess-Brett mit Figuren auf Holzscheiben, das Holzbrett „mbChess (klassisch)“, die Bretter
und Figuren von AmiChess und über 170 Bretter und rund 50 Figurensätze aus Lucas Chess.
**Koordinaten anzeigen** blendet die Buchstaben und Zahlen am Rand ein. Eigene Themen legen
Sie in den Ordner `themes` neben dem Programm.

## Blindschach

**Brett → Blindschach (Figuren ausblenden)** (Strg+B) zeigt nur noch das leere Brett, auch
ohne Zielpunkte und Schachmarkierung. Die Züge werden angesagt (die Ansage schaltet sich dabei
ein), und Sie geben Ihre Züge im Eingabefeld unter der Notation ein, etwa `Sf3`, `e4` oder
`g1f3`; Felder anklicken geht auch. Die Notation bleibt sichtbar; wer ganz blind spielen
möchte, schließt das Fenster Notation über das Menü **Ansicht**. Spracheingabe gibt es nicht.
Beim nächsten Programmstart sind die Figuren wieder zu sehen.

## Klänge und Zugansagen

**Brett → Zuggeräusche** und **Brett → Züge ansagen** schalten Geräusche und Ansagen ein und
aus, ebenso die beiden Symbole in der Werkzeugleiste. Unter **Brett → Stimme** wählen Sie die
Stimme: automatisch nach Programmsprache, Deutsch (Thorsten), Englisch (LibriTTS), Englisch
(AmiChess-Original) oder eine selbst aufgenommene Stimme. Eigene Stimmen nehmen Sie mit dem
Programm **mbChess-Sprachaufnahme** Wort für Wort auf.

## Fenster-Design und Sprache

**Ansicht → Fenster-Design** wählt zwischen „System“ und „Dunkles Design“. Im dunklen
Design haben Kontrollkästchen und Optionsfelder einen hellen Rahmen, und die Trennleisten
zwischen den Fensterbereichen tragen einen gepunkteten Griff, der unter der Maus blau wird. Das Menü
**Sprache** schaltet zwischen Deutsch und Englisch um, auch die Figurenbuchstaben in der
Notation (K D T L S oder K Q R B N).

# Tastenkürzel

| Taste | Befehl |
| --- | --- |
| Strg+N | Spielen → Neue Partie |
| Strg+Umschalt+P | Datei → Spieler und Visitenkarte |
| Strg+Umschalt+L | Datei → Rangliste der Spieler |
| Strg+Umschalt+S | Training → Schachschule |
| Strg+O | Partie öffnen (PGN, ChessBase) |
| Strg+S | Partie als PGN speichern |
| Strg+Q | Beenden |
| Strg+Bild↑ / Strg+Bild↓ | Vorherige / nächste Partie der Datenbank |
| Strg+Z | Zug zurücknehmen |
| Leertaste | Sofort ziehen! |
| Strg+E | Stellung aufbauen |
| Strg+M | Training → Mattsuche |
| Alt+F2 | Engine-Analyse an/aus |
| Strg+Umschalt+A | Engines → Partie analysieren |
| Strg+Umschalt+R | Alternative auf eigenem Brett nachspielen |
| Strg+R | Brett drehen |
| Strg+B | Blindschach an/aus |
| Strg+Umschalt+C | Diagramm als Bild kopieren |
| Entf (in der Partienliste) | Markierte Partien löschen |
| Strg+D | DGT-Brett verwenden an/aus |
| Pos1 / ← / → / Ende | zum Anfang / zurück / vor / zum Ende |
| F1 | dieses Handbuch |

In den Menüs ist zudem jeweils ein Buchstabe unterstrichen; mit Alt und diesem Buchstaben
öffnen Sie das Menü (etwa Alt+I für „Spielen“, Alt+T für „Training“).

# Dateien und Ordner

Neben dem Programm (unter Windows meist `C:\mbChess`) liegen diese Ordner:

| Ordner | Inhalt |
| --- | --- |
| `engines` | die Engines, je eine pro Unterordner; neue Engines hier ablegen |
| `Openings` | Eröffnungsbücher im PolyGlot-Format (`*.bin`) und von ChessBase (`*.ctg`) |
| `Chessbooks` | Partiedatenbanken (`*.pgn`, ChessBase `*.cbh`) für die Chessbooks |
| `Syzygy` | Endspiel-Datenbanken (Syzygy) |
| `Gaviota` | Endspiel-Datenbanken (Gaviota) |
| `Training` | eigene Matt- und Taktikaufgaben, Lichess-CSV-Dateien |
| `Training/Repertoire` | eigene Eröffnungs-Repertoires (`*.pgn`) |
| `Tournaments` | die Partien der Engine-Turniere (`*.pgn`) |
| `themes` | eigene Bretter und Figurensätze |
| `Handbuch` / `Manual` | dieses Handbuch (CHM unter Windows, PDF) |

Die Einstellungen speichert mbChess unter Windows in der Registry
(`HKEY_CURRENT_USER\Software\mbChess`), unter Linux in `~/.config/mbChess/mbChess.conf`
und unter macOS in `~/Library/Preferences/com.mbchess.mbChess.plist`. Dort stehen auch Ihre
Wertung, die Trainingsfortschritte, Bestzeiten und Rekorde.

Die Fotos der Spieler und die Matches und Turniere (je eine `.json`-Datei mit den Paarungen und
eine `.pgn`-Datei mit den Partien) liegen in den Programmdaten: unter Windows in
`%APPDATA%\mbChess\mbChess`, unter Linux in `~/.local/share/mbChess/mbChess`, unter macOS in
`~/Library/Application Support/mbChess/mbChess` (Unterordner `players` und `events`). Im
Unterordner `club` liegen die Vereinsdaten des Vereinsservers (`store.json`) und die täglichen
Sicherungen (`backups`).

# Hilfe bei Problemen

**Der Vereinsserver wird nicht gefunden.** Alle Computer müssen im selben Netz sein und
denselben Vereinsnamen und dasselbe Passwort haben. Manche Router (Gast-WLAN) und Firewalls
sperren die Suche im Netzwerk: Erlauben Sie mbChess die Ports 16018 und 16019 oder tragen Sie
auf den Clients die Adresse des Servers ein (**Datei → Vereinsserver und Abgleich**).

**Die Engine startet nicht.** Prüfen Sie in **Engines → Engines verwalten**, ob die Engine
antwortet. Eine Engine muss das UCI-Protokoll sprechen; reine XBoard-Engines werden nicht
unterstützt.

**Keine Verbindung zu FICS.** mbChess braucht eine ausgehende Verbindung zu `freechess.org`,
Port 5000. Manche Firmen- und Schulnetze sperren diesen Port; dann hilft nur ein anderes Netz.
Eine Firewall auf dem Rechner muss mbChess ins Internet lassen.

**Lichess nimmt den Token nicht an** (oder meldet „fehlt dafür ein Recht“ bei Turnieren und
Freunden). Der Token muss die Rechte „Play games with the board API“, „Create, accept, decline
challenges“, „Create, update, and join tournaments“ und „Read followed players“ haben. Erstellen Sie im Anmeldefenster mit **Token auf
lichess.org erstellen…** einen neuen.

**Das andere mbChess findet meine Partie nicht.** Im WLAN müssen beide Rechner im selben Netz
sein; manche Gäste-WLANs trennen die Geräte voneinander. Geben Sie dann Adresse und Port von Hand
ein. Über das Internet braucht der Router des Anbieters eine Portweiterleitung (TCP 16016), und
die Firewall muss mbChess eingehende Verbindungen erlauben. „Der Beitrittscode ist falsch“: den
Code aus dem Fenster Online des Anbieters nehmen; er ändert sich bei jedem Anbieten.

**Das Kamera-Fenster bleibt schwarz.** Der Gegner muss seine Kamera selbst einschalten, und er
braucht mbChess 0.1.40 oder neuer. „Keine Kamera gefunden“: Ist die Webcam angeschlossen und
nicht von einem anderen Programm (Videokonferenz) belegt? Unter Windows muss in
**Einstellungen → Datenschutz → Kamera** der Zugriff für Desktop-Apps erlaubt sein, unter macOS
in **Systemeinstellungen → Datenschutz → Kamera** für mbChess. Unter Linux muss Ihr Benutzer die
Webcam benutzen dürfen (meist Gruppe `video`); unter WSL sieht Linux in der Regel gar keine
Webcam.

**Ich kann nicht ziehen.** Während einer Partie wird nur am Ende gezogen (Ende-Taste). Ist die
Engine am Zug, warten Sie oder drücken die Leertaste. Beim Verfolgen eines Benchmarks sind
eigene Züge gesperrt. Während der Tutor Ihren Zug prüft, warten Sie kurz auf sein Urteil.

**Mein Zug wird in einer Trainingsaufgabe nicht angenommen.** Das ist Absicht: Falsche Züge
lehnt mbChess ab und sagt im Trainingsfenster, warum. Versuchen Sie einen anderen Zug oder
klicken Sie **Tipp**.

**Ein Gegner im Menü Spielen ist ausgegraut.** Die Engine, die ihn spielt, fehlt (der Tooltip
nennt sie). Installieren Sie die mitgelieferten Engines mit oder fügen Sie die Engine in der
Engine-Verwaltung hinzu.

**Der Tutor meldet sich nie.** Ist **Spielen → Tutor hilft** angehakt? Er hilft nur in Partien
gegen den Computer, nicht bei Mensch gegen Mensch, in Trainingsaufgaben oder Wertungspartien.
Stellen Sie unter **Tutor meldet sich bei** „Ungenauigkeiten“ ein, wenn er öfter helfen soll.

**mbChess meldet, die Testversion sei abgelaufen.** Testversionen laufen sechs Wochen.
Installieren Sie die aktuelle Version von der Download-Seite; Ihre Einstellungen bleiben
erhalten.

**Das DGT-Brett wird nicht gefunden.** Ist es angeschlossen und eingeschaltet? Ein
Bluetooth-Brett muss gekoppelt sein. Ein Anschluss, den ein anderes Programm (etwa DGT
LiveChess) benutzt, kann mbChess nicht prüfen; schließen Sie das andere Programm.

**Es gibt keine Klänge.** Prüfen Sie **Brett → Zuggeräusche**. Ohne Qt Multimedia gebaute
Versionen sind stumm.

**Das Fenster ist durcheinander.** **Ansicht → Fensteranordnung zurücksetzen**. Ist das
Trainingsfenster verschwunden, holen Sie es über das Menü **Ansicht** zurück.

# Lizenz und Dank

mbChess © Michael Bergmann 2026, freie Software unter der GNU General Public License,
Version 3 oder später. Den Lizenztext enthält die Datei `LICENSE.txt` im Programmordner.

mbChess verwendet Qt (The Qt Company, LGPL) sowie Material vieler freier Projekte: die Figuren
„cburnett“ von Colin M.L. Burnett, Bretter und Figuren aus AmiChess und Lucas Chess, die Stimme
„Thorsten“ von Thorsten Müller, die Stimme „LibriTTS“, die Eröffnungsnamen und die Matt- und
Taktikaufgaben von lichess.org (Aufgabendatenbank unter CC0) und die Engines Stockfish, Arasan,
Fruit, Toga II, Glaurung, GNU Chess, Viridithas, Texel, Patricia, Rodent IV, Phalanx, Sjeng und die
Tarrasch Toy Engine mit ihren Autoren sowie den Gaviota-Probecode von Miguel A. Ballicora. Viele Ideen für die
Menüs Spielen und Training stammen aus Lucas Chess von Lucas Monge. Die vollständige Liste
steht in der Datei `CREDITS.md` des Quelltexts.

Vielen Dank an DGT für die Beschreibung des Brett-Protokolls und an alle Beta-Tester.
