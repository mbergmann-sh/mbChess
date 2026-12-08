# Engines

mbChess bringt freie UCI-Engines im Quelltext mit und baut sie zusammen mit dem Programm.
Jede Engine landet in einem eigenen Unterordner von `engines` neben dem Programm:

```
bin/mbchess(.exe)
bin/engines/stockfish/stockfish(.exe)
bin/engines/stockfish-dev/stockfish-dev(.exe)
bin/engines/arasan/arasan(.exe)  + arasanv8-20261005.nnue
bin/engines/fruit/fruit(.exe)
bin/engines/toga/toga(.exe)
bin/engines/glaurung/glaurung(.exe)
bin/engines/gnuchess/gnuchess    + smallbook.bin, gnuchess.ini
bin/engines/viridithas/viridithas(.exe)
bin/engines/texel/texel(.exe)
bin/engines/patricia/patricia(.exe)
bin/engines/tarrasch/tarrasch(.exe)
bin/engines/rodent/rodent(.exe)      + personalities/
bin/engines/phalanx/phalanx(.exe)    + pbook.phalanx, sbook.phalanx, eco.phalanx
bin/engines/sjeng/sjeng(.exe)        + sjeng.rc, *.opn (Varianten-Bücher)
bin/engines/crafty/crafty(.exe)  + book.bin   (Quelltext wird beim Bauen geladen, s. u.)
```

Unter macOS liegt der Ordner im Programmpaket: `mbChess.app/Contents/MacOS/engines/`.
mbChess sucht Engines **nur dort** (im Ordner `engines` und eine Ebene tiefer). Eine Engine an
einem anderen Ort lässt sich im Dialog „Neue Partie“ über „Andere Engine…“ wählen.

## Enthaltene Engines

| Engine | Version | Lizenz | Quelle (Stand) | Gebaut mit |
| --- | --- | --- | --- | --- |
| Stockfish | 19 | GPL-3.0-or-later | [official-stockfish/stockfish](https://github.com/official-stockfish/stockfish), Tag `sf_19` (edb0d9d) | `stockfish.pro` |
| Stockfish (dev) | Entwicklungsversion | GPL-3.0-or-later | [official-stockfish/Stockfish](https://github.com/official-stockfish/Stockfish), Zweig `master` (96b1f64, 30.11.2026), meldet sich als „Stockfish dev-20261130-96b1f64“; aktualisieren mit `tools/update-stockfish-dev.py` (s. u.) | `stockfish_dev.pro` |
| Arasan | 26.1 | MIT | [jdart1/arasan-chess](https://github.com/jdart1/arasan-chess), Tag `v26.1` (0c0bebd), mit [Fathom](https://github.com/jdart1/Fathom) (c9c6fef, MIT) | `arasan.pro` |
| Fruit | 2.1 | GPL-2.0-or-later | [Warpten/Fruit-2.1](https://github.com/Warpten/Fruit-2.1) (09627df) | `fruit.pro` |
| Toga II | 1.2.1a (Mehrkern) | GPL-2.0-or-later | [zwegner/toga-mp](https://github.com/zwegner/toga-mp) (e329b97) | `toga.pro` |
| Glaurung | 2.2 | GPL-3.0-or-later | [phenri/glaurung](https://github.com/phenri/glaurung) (1ac8827), von Tord Romstad, Vorläufer von Stockfish | `glaurung.pro` |
| GNU Chess | 6.3.0 | GPL-3.0-or-later | `gnuchess-6.3.0.tar.gz` von [gnu.org](https://www.gnu.org/software/chess/) (August 2025) | `gnuchess.pro` |
| Viridithas | 21.0.0 | AGPL-3.0 | [cosmobobak/viridithas](https://github.com/cosmobobak/viridithas) (4609ff2) | `viridithas.pro` (Rust) |
| Texel | 1.13a7 | GPL-3.0-or-later | [peterosterlund2/texel](https://github.com/peterosterlund2/texel) (b1883f8), von Peter Österlund; Netz `nndata.tbin.compr` (6 MB) im Quelltext, eingebettet | `texel.pro` |
| Patricia | 5.1 | MIT | [Adam-Kulju/Patricia](https://github.com/Adam-Kulju/Patricia) (8a19bab), sehr angriffslustig; drei kleine Netze (`engine/nets`, je 1,5 MB) eingebettet, Fathom für Syzygy | `patricia.pro` (C++20) |
| Rodent IV | 0.33 | GPL-3.0-or-later | [nescitus/rodent-iv](https://github.com/nescitus/rodent-iv) (e8d84c8), von Pawel Koziol; mit 38 Persönlichkeiten (`rodent/personalities`), ohne die großen Eröffnungsbücher | `rodent.pro` |
| Phalanx | XXV | GPL-2.0-or-later | `phalanx-XXV-source.tgz` von [SourceForge](https://sourceforge.net/projects/phalanx/) (2016), von Dusan Dobes; XBoard-Engine | `phalanx.pro` |
| Sjeng | 11.2 (Sjeng-Free) | GPL-2.0-or-later | [gcp/sjeng](https://github.com/gcp/sjeng) (4c7ddc3), von Gian-Carlo Pascutto; XBoard-Engine | `sjeng.pro` |
| Tarrasch Toy Engine | 0.908 | MIT | [billforsternz/tarrasch-toy-engine](https://github.com/billforsternz/tarrasch-toy-engine) (96319e7), die kleine Demo-Engine der Tarrasch-GUI, schwach – gut für Anfänger | `tarrasch.pro` |

### Endspiel-Datenbanken (Syzygy und Gaviota)

Stockfish, Arasan, Viridithas, Texel, Patricia (Option `SyzygyPath`) und Crafty
(`tbpath`/`egtb`) lesen Syzygy-Tabellen. mbChess übergibt ihnen den Ordner aus
„Engines → Endspiel-Datenbanken“ (Vorgabe: `Syzygy` neben dem Programm), sobald dort Tabellen
liegen; der Dialog lädt die Tabellen mit 3–5 Steinen von tablebase.lichess.ovh oder
tablebase.sesse.net herunter. Fruit, Toga II, Glaurung, GNU Chess, Rodent, Phalanx, Sjeng und Tarrasch spielen ohne Tabellen.

**Gaviota-Tabellen** (`*.gtb.cp4`, Abstand bis zum Matt) liest Texel (Option `GaviotaTbPath`).
mbChess selbst liest sie ebenfalls, mit dem Probecode aus
[michiguel/Gaviota-Tablebases](https://github.com/michiguel/Gaviota-Tablebases) (981472c, MIT) in
`src/libs/gaviota/gtb/` (unverändert, gebaut von `src/libs/gaviota/gaviota.pro` mit `-DZ_PREFIX`),
und zeigt in der Analyse bei Stellungen mit bis zu 5 Steinen das Ergebnis unter dem Brett
(„Weiß setzt in 9 Zügen matt“). Ordner: `Gaviota` neben dem Programm oder ein eigener; einen
Download bietet mbChess nicht an.

### Ponder

Gegen einen Menschen und mit voller Stärke kann eine UCI-Engine mit der Option `Ponder`
(Stockfish, Arasan, Texel, Fruit, Toga, Glaurung …) in der Bedenkzeit des Gegners weiterrechnen
(„Neue Partie“ → „Engine denkt in Ihrer Bedenkzeit mit (Ponder)“). mbChess schickt dann `go ponder` mit dem
erwarteten Zug und bei einem Treffer `ponderhit`, sonst `stop` und eine neue Suche.

### Crafty (nur zum eigenen Gebrauch)

**Crafty 25.2** von Robert Hyatt ([MartinMSPedersen/Crafty-Chess](https://github.com/MartinMSPedersen/Crafty-Chess))
darf laut Lizenz nur privat genutzt und **nicht weitergegeben** werden. Deshalb liegt sein
Quelltext *nicht* in mbChess: `crafty.pro` lädt ihn beim ersten `make` in den Build-Ordner
(`engines-src/crafty`, per `git clone`, sonst das GitHub-Archiv mit `curl` und `tar`) und
kompiliert `crafty.c` (ein einziges Übersetzungsmodul) mit `-DSYZYGY -DSKILL -DCPUS=64` nach
`bin/engines/crafty/`, zusammen mit dem Eröffnungsbuch `book.bin`. Der Windows-Installer lässt
den Ordner aus. Ohne Crafty bauen: `qmake "MBCHESS_ENGINES=stockfish arasan fruit toga gnuchess viridithas"`.

Crafty spricht das **XBoard-Protokoll** (CECP); mbChess unterstützt es in
`src/libs/engine/xboard.cpp`. Hash, Kerne und Spielstärke setzt mbChess wie bei UCI-Engines
(`memory`, `cores`, `skill` 1–100), „OwnBook“ schaltet `book on/off`.

Die Quellen sind unverändert übernommen (ohne `.git`, Testdaten, Grafiken und fertige
Programmdateien), mit wenigen kleinen Ausnahmen, jeweils mit `mbChess:` markiert:

- `arasan/src/types.h`: `_aligned_malloc` auch für MinGW (statt `std::aligned_alloc`).
- `arasan/src/globals.cpp`: POSIX-Header nur außerhalb von Windows.
- `glaurung/src/evaluate.cpp`: `init_safety()` las ein Element hinter `SafetyTable` (Absturz bei
  der ersten Suche mit heutigen Compilern).
- `glaurung/src/movepick.cpp`: `PhaseTable` beginnt mit `PH_STOP`, damit der Index der
  Hauptsuche nicht −1 ist.
- `tarrasch/src/mbchess_port.h` (neu): die wenigen Windows-Aufrufe der Tarrasch Toy Engine
  (`GetTickCount`, Semaphoren, `CreateThread`, `strcpy_s`, `fopen_s` …) für Linux und macOS;
  `toyengine.cpp`, `ChessEngine.cpp` und `thc.h` binden ihn statt `windows.h` ein.

Texel: übernommen sind `lib/texellib` und `app/texel` (ohne die Werkzeuge, Tests und das Netz-
Training), gebaut wie upstreams CMake-Projekt, das Netz wird mit `incbin` eingebettet
(`qmake/texel.pro` schreibt dazu `texel_nndata.cpp` in den Build-Ordner). Die `CMakeLists.txt`
von upstream liegen noch dabei, werden aber nicht benutzt. Patricia: `engine/src` und
`engine/nets`; `-Wa,-I<engine>` lässt den Assembler die Netze finden. Patricias Spielstärke
setzt mbChess über `Skill_Level` (1–20 für etwa 500–3000 Elo, 21 = volle Stärke).

Glaurung: `timeoday.cpp` (nur für MSVC) wird nicht mitgebaut, die fertigen Programme, das
Makefile und `polyglot.ini` aus dem Original sind nicht übernommen. Glaurung liest
PolyGlot-Bücher über die Option „Book File“; mbChess setzt dort sein eigenes Buch.

GNU Chess 6.3.0: `gnuchess/src/components.cc` (mit `mbChess:` markiert) beendet die Threads unter
Android ohne `pthread_cancel()`, das es dort nicht gibt. `gnuchess.ini` ist aus `doc/gnuchess.ini.in`
erzeugt (Bücher im Engine-Ordner); 6.3.0 sucht die Datei selbst nur noch in `~/.config/gnuchess`.

Rodent IV: übernommen sind `sources/src` (als `rodent/src`) und `personalities`. Die
Eröffnungsbücher (70 MB) fehlen, mbChess spielt die Eröffnung aus seinem eigenen Buch.
`rodent/src/rodenthome.cpp` (mit `mbChess:` markiert) sucht `personalities/basic.ini` zuerst im
Arbeitsordner, den mbChess auf den Engine-Ordner setzt (sonst fände Rodent sie unter macOS und
Android nicht). Die Persönlichkeit wählt die UCI-Option `Personality` (Tal, Petrosian, Morphy …);
im Menü „Spielen → Gegner mit Charakter“ stehen sechs davon, auf etwa 2000 Elo gebremst.

Phalanx XXV und Sjeng 11.2 sprechen das XBoard-Protokoll wie Crafty. Phalanx liest seine Bücher
aus dem Arbeitsordner, Lernen ist aus. Sjeng: `sjeng-config/config.h` ersetzt `configure`;
`sjeng-config/android/sys/timeb.h` ersetzt unter Android die fehlende `sys/timeb.h`;
`sjeng/mbchess_nobook.c` ersetzt `newbook.c` (das Binärbuch braucht die GDBM-Bibliothek, die es
unter Windows und Android nicht gibt); `sjeng.c` legt keine Lerndateien (`*.lrn`) im
Programmordner an. Sjeng kennt weder `memory` noch `cores`: mbChess schickt beides nur an
XBoard-Engines, die es mit `feature memory=1`/`smp=1` anbieten (und an Crafty).

Für GNU Chess ersetzen `gnuchess-config/` (`config.h`, `configmake.h`, `GCint.h`) das sonst
nötige `configure`. `qmake/arasan_tbprobe.cpp` bindet Fathoms C-Code als C++ ein, wie es Arasans
Makefile tut.

## Bauen

Die Engines werden beim normalen Bauen von `mbChess.pro` mitgebaut. Aufbau:

- `engines/engines.pro`: wählt die Engines aus.
- `engines/<name>.pro`: kleine Hüllen-Projekte (`wrapper.pri`), die qmake und make für die
  eigentliche Engine aufrufen. So bietet Qt Creator die Engines nicht als startbare Programme an.
- `engines/qmake/<name>.pro`: die eigentlichen Projekte der Engines, gemeinsame Einstellungen
  in `engine.pri`.
- `stockfish_net.pro`, `stockfish_dev_net.pro` und `viridithas.pro`: Download der Netze bzw. Bau mit `cargo`.

```sh
qmake ../mbChess.pro
make -j8                  # Windows: mingw32-make -j8
```

- Gebaut wird mit demselben Compiler wie mbChess (MinGW, gcc oder clang), optimiert mit `-O3`.
  Unter Windows werden die Engines statisch gelinkt, sie brauchen keine MinGW-DLLs.
- `make` baut nur, was fehlt oder sich geändert hat. Fertige Engines bleiben unangetastet.
- Neuronale Netze, die für das Repository zu groß sind, lädt der Build **einmalig** mit `curl`
  herunter (in Windows 10/11, Linux und macOS enthalten):
  - Stockfish: `nn-1a298aa575a0.nnue` (etwa 100 MB) in den Build-Ordner, wird ins Programm eingebettet.
  - Stockfish (dev): das Netz aus `EvalFileDefaultName` in `stockfish-dev/src/evaluate.h`
    (zurzeit `nn-cffaa7088d7d.nnue`, etwa 100 MB) ebenfalls in den Build-Ordner, eingebettet.
  - Arasan: `arasanv8-20261005.nnue` (etwa 25 MB) neben das Programm.
  - Viridithas: das neueste Netz aus [viridithas-networks](https://github.com/cosmobobak/viridithas-networks)
    (CC0) nach `engines/viridithas/viridithas.nnue.zst`, wird eingebettet.
  Schlägt ein Download fehl, gibt es nur eine Warnung: diese eine Engine fehlt dann, mbChess, die
  anderen Engines und der Installer werden trotzdem gebaut; der nächste `make` versucht es erneut. Man kann die Datei auch von Hand an die genannte Stelle legen.

### Auswahl und Optionen

| Aufruf | Wirkung |
| --- | --- |
| `qmake CONFIG+=no_engines ../mbChess.pro` | Engines gar nicht bauen |
| `qmake "MBCHESS_ENGINES=stockfish fruit" ../mbChess.pro` | nur diese Engines bauen |
| `qmake MBCHESS_ENGINE_CPU=sse41 ../mbChess.pro` | für ältere x86-CPUs ohne AVX2 (vor etwa 2015) |
| `qmake MBCHESS_ENGINE_CPU=generic ../mbChess.pro` | ohne besondere CPU-Befehle |

Standard ist AVX2 auf x86-64 und NEON auf ARM64 (Apple Silicon).

Auf x86-64 unter Windows und Linux werden Stockfish, Stockfish (dev), Arasan, Texel, Patricia
und Crafty zusätzlich ohne AVX2 gebaut (SSE4.1) und als `<engine>-compat`
neben die normale Fassung gelegt (z. B. `bin/engines/stockfish/stockfish-compat.exe`). mbChess
startet diese Fassung automatisch auf Prozessoren ohne AVX2/BMI2 (z. B. Ivy Bridge); die
Engine-Liste zeigt sie nicht extra. `qmake CONFIG+=no_engine_compat` lässt sie weg. Zum Testen
auf einem neueren PC: Umgebungsvariable `MBCHESS_NO_AVX2=1` setzen, dann nimmt mbChess die
`-compat`-Fassungen.

Viridithas hat für x86 nur AVX2-/AVX-512-Code, eine Fassung ohne AVX2 gibt es nicht; mbChess
blendet Viridithas auf Prozessoren ohne AVX2 aus (`needsAvx2()` in `uciengine.cpp`).

### Besonderheiten je Plattform

- **GNU Chess** braucht POSIX-Pipes und `select()` und wird deshalb unter Windows übersprungen.
  Linux und macOS: wird gebaut. mbChess startet es mit `--uci`.
- **Viridithas** ist in Rust geschrieben und wird nur gebaut, wenn `cargo` gefunden wird
  (Rust 1.93 oder neuer, <https://rustup.rs>). Unter Windows mit MinGW passt die Toolchain
  `x86_64-pc-windows-gnu` (`rustup default stable-x86_64-pc-windows-gnu` oder MSYS2:
  `pacman -S mingw-w64-x86_64-rust`).
- **Spielstärke-Stufen** (Elo) wirken bei Engines mit `UCI_LimitStrength` (Stockfish, Arasan,
  Texel, Rodent IV), `Skill Level` oder `Skill_Level` (Patricia). Fruit, Toga, GNU Chess, Phalanx,
  Sjeng und Tarrasch spielen immer mit voller Stärke.

## Engines aktualisieren

Neue Quellen in den jeweiligen Ordner kopieren und in `qmake/<engine>.pro` die Dateiliste und, bei
Stockfish und Arasan, den Namen des Netzes anpassen (Stockfish: `EvalFileDefaultName` in
`stockfish/src/evaluate.h`, Arasan: `NETWORK` in `arasan/src/Makefile`).

### Stockfish (dev) aktualisieren

Stockfish (dev) ist der Entwicklungsstand (Zweig `master`) und wird neben Stockfish 19 als eigene
Engine gebaut (`engines/stockfish-dev/`, Programm `stockfish-dev`, in mbChess „Stockfish (dev)“).
Auf den neuesten Stand bringen (braucht git):

```sh
python3 tools/update-stockfish-dev.py            # neuester master
python3 tools/update-stockfish-dev.py <commit>   # ein bestimmter Stand
```

Das Skript ersetzt `engines/stockfish-dev/src` und schreibt `engines/stockfish-dev/VERSION`
(Commit und Datum für „Stockfish dev-<Datum>-<Commit>“). qmake liest Netznamen und Dateiliste
selbst aus den Quellen; danach nur neu bauen (Qt Creator: „Neu erstellen“), ein neues Netz wird
einmal geladen. Ohne Stockfish (dev) bauen: `qmake "MBCHESS_ENGINES=stockfish arasan …"` ohne
`stockfish_dev`.

mbChess baut Stockfish mit `-O3`, aber ohne PGO (`make profile-build` des Stockfish-Makefiles).
Ein von Hand mit `make -j profile-build` gebautes Programm ist einige Prozent schneller; es kann
einfach als `engines/stockfish-dev/stockfish-dev` (Windows: `.exe`) an die Stelle des
gebauten treten.
