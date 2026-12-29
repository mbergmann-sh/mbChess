---
title: mbChess – Manual
subtitle: Version @VERSION@ "@CODENAME@"
author: Michael Bergmann
lang: en
---

# Welcome to mbChess

mbChess is a free chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android. You can
play against strong chess engines and against opponents of any strength, practise with a tutor
at your side, solve mate, tactics and endgame puzzles, train openings and board vision, replay
and analyse games, let engines play each other and play on an electronic DGT board.

![The mbChess main window with a loaded game](images/main.png)

At a glance:

- **Play** against an engine, against a human on the same board, or watch engine against
  engine, with a chess clock, adjustable strength, opening book and chessbooks.
- **Ready-made opponents** in the Play menu: from the "Random mover" for your first steps
  through club players and masters to opponents with a character of their own.
- **Game with tutor**: a tutor looks at each of your moves and speaks up before a bad one is
  played.
- **Rated games** with an Elo rating of your own that grows with you.
- **Chess school**: an animated beginners' course in 47 chapters, from how the king moves to
  fork, pin, opposition and the first practice games.
- **Training**: mate in 1 to 3, more than 2,300 tactics puzzles in 22 themes, opening
  repertoire, guessing the moves of master games, holding out against the strongest engine,
  endgames and exercises for board vision and memory.
- **Engines included**: Stockfish 19, Stockfish (dev), Arasan, Fruit, Toga II, Glaurung, GNU Chess, Viridithas,
  Texel, Patricia, Rodent IV (with personalities), Phalanx, Sjeng and the Tarrasch Toy Engine. More UCI engines can be added.
- **Analysis** with an engine, evaluation graph, variations and comments.
- **Game databases** in PGN format, even with tens of thousands of games.
- **Board editor** and **mate search**.
- **Engine benchmark**: a round-robin tournament of the engines under equal conditions.
- **Endgame tablebases**: Syzygy to download, Gaviota with the distance to mate in the analysis.
- **DGT boards** via USB or Bluetooth.
- Hundreds of **boards and piece sets**, move sounds and **move announcements** in English or
  German.

mbChess is free software under the GNU General Public License, version 3 or later. It comes
without any warranty.

# Installation and start

## Windows

Run the installer `mbChess-<version>-en-setup.exe` (English) or
`mbChess-<version>-de-setup.exe` (German). The wizard suggests the folder `C:\mbChess` and
offers these components:

| Component | Contents | Default |
| --- | --- | --- |
| mbChess | the program with help (CHM), boards, pieces, sounds and training puzzles | always |
| UCI chess engines | the included engines, each one can be deselected | on |
| Voice recorder | program to record your own move announcements | off |
| Manual (PDF) | this manual as a PDF file | off |

An existing installation is replaced; your settings, rating and training progress are kept.
Uninstall mbChess with "Settings → Apps" or with "Uninstall mbChess" in the Start menu, where
you also find "mbChess help".

## Linux and macOS

For Debian, Ubuntu and their derivatives the download page offers a Debian package
for your system, e.g. `mbchess_<version>~debian13_amd64.deb` for Debian 13 or
`mbchess_<version>~ubuntu24.04_amd64.deb` for Ubuntu 24.04. Install it in a terminal with

    sudo apt install ./mbchess_<version>~debian13_amd64.deb

`apt` also installs the Qt 6 libraries it needs (Debian 12 and newer, Ubuntu 24.04 and newer).
The program then lives in `/opt/mbChess`, together with the engines, the voice recorder, the
manuals and the folders `Openings`, `Chessbooks`, `Syzygy`, `Gaviota` and `Training`; all
users may write into these folders, so you can put books and game collections there without
administrator rights. mbChess appears in the applications menu under "Games" and starts in a
terminal with `mbchess` (the voice recorder with `mbchess-voicerecorder`). Install a new
version the same way over the old one; remove mbChess with `sudo apt remove mbchess`. Settings
and games are kept.

For other Linux systems there is an archive (`.tar.gz`) with the ready-built program and the
engines; it also needs the system's Qt 6 libraries. Unpack it anywhere and start `mbchess` in
the unpacked folder `mbChess-<version>`.

For the Mac there is a disk image `mbChess-<version>-macos10.15-x86_64.dmg` (macOS 10.15
Catalina or newer; on Macs with Apple silicon it runs through Rosetta 2). Double-click it and
drag `mbChess.app` onto the Applications folder. The app is not notarised by Apple, so the
first time ctrl-click it and choose "Open"; after that it starts normally. If macOS says the
app is "damaged", run `xattr -dr com.apple.quarantine /Applications/mbChess.app` once in
Terminal. The engines are inside the app. On macOS your own folders `Openings`, `Chessbooks`,
`Syzygy`, `Gaviota`, `Training` and `themes` are in `~/Library/Application Support/mbChess/`
(Finder: "Go → Go to Folder…"). Install a new version by dragging it over the old one; your
settings are kept.

Or build mbChess from the source code (Qt 6.4 or newer, Qt 5.15 on macOS Catalina). The
instructions are in the file `README.md` of the source code. On Debian and Ubuntu,
`sh tools/install-build-deps.sh` first installs all packages that are missing for the build. The result is in the folder `bin`
of the build folder.

## Android (tablet and smartphone)

mbChess runs on Android 13 and newer (it is meant for devices such as the Lenovo Tab M10
TB125FU and the Motorola moto g67). Install the file `mbChess-<version>.apk`; Android asks once
whether apps from this source may be installed. The engines are part of the app (not Crafty).

The program is made for fingers: drag a piece, or tap the piece and then the target square. In
portrait the board fills the width at the top with the clock above it; notation, engine,
evaluation and the other windows are tabs below. Turn the device to landscape and the clock and
windows move next to the board. On a smartphone all menus are behind the menu button (three
bars) at the left of the toolbar; tablets keep the normal menu bar.

On Android your folders `Openings`, `Chessbooks`, `Syzygy`, `Gaviota`, `Training` and `themes`
are in `Android/data/io.github.mbergmann_sh.mbchess/files/`. The easiest way to fill them is
to connect the device to a PC with a USB cable (file transfer).

Connect a DGT SmartBoard (USB) with a USB-OTG adapter. When it is plugged in, Android asks
whether mbChess may use the device; after "OK" mbChess connects by itself. DGT boards over
Bluetooth are not supported on Android yet.

## Test versions for beta testers

While mbChess is still being developed, the builds handed out are test versions. At the first
start a notice says that this is a developer version and until when it runs: each version runs
for **six weeks** from its first start. In the last week mbChess reminds you at every start to
install the current version soon; after that it only shows where to get the new one and quits.

A new version runs for another full six weeks. Settings, games, ratings and engines are kept
when you change versions. **Help → About mbChess** shows until when your version runs.

Release candidates (for example 1.0.0-rc1) and the final release have no expiry date. They
show no notice at the start; **Help → Check for updates** still finds newer versions.

### Check for updates

If your version knows the address of the download page, mbChess looks once a day, a few
seconds after the start, whether there is a newer version for your system, and reports each
new version once, with a button to the download page. **Help → Check for updates…** asks at
once; **Help → Check for updates at start** switches the daily check off. Only the request for
the newest version number is sent.

## The start screen

At start mbChess shows a start screen with the version number, the part being loaded
(settings, boards and pieces, engines and books, looking for a DGT board) and a progress bar.
Switch it off and on with **View → Show the start screen**.

## Command line

| Call | Effect |
| --- | --- |
| `mbchess game.pgn` | opens the PGN file |
| `mbchess --fen "<FEN>"` | puts the position from the FEN on the board |

# The main window

The main window has the board in the middle and several windows around it. Each of these
windows can be moved, docked at another edge, left floating or closed. Switch them on again in
the **View** menu; **View → Reset window layout** restores the original layout. mbChess saves
size, position and layout by itself.

**View → Keep the device awake during a game** (on unless you switch it off): while mbChess
plays, against the computer, over the network or in a benchmark, the screen stays on and the
device does not go to sleep. So a tablet no longer falls asleep in the middle of a game. After
the game the normal power saving applies again.

| Window | Contents |
| --- | --- |
| **Board** | the position; below it the state of the game and the FEN of the position |
| **Clock** | the players' names and their time; the side to move is highlighted |
| **Engine** | what the engine is calculating: depth, evaluation, main line, speed |
| **Training** | task, hints and buttons of a training task (as a tab next to "Engine") |
| **Online** | connection, seeks, messages and buttons of an online game (as a tab next to "Engine") |
| **Camera** | in a game against another mbChess the picture of your opponent and your own (floating; **Online → Show the camera window**) |
| **Notation** | the moves of the game with variations and comments, below it the move input |
| **Evaluation** | the evaluation graph of the game |
| **Games** | the game list of an open database |

## The menus

| Menu | Contents |
| --- | --- |
| **File** | players and business card, ranking list of the players, open and save games, step through a database, FEN, benchmarks, quit |
| **Play** | New game, ready-made opponents, blitz, engine against engine, game with tutor, rated game, challenge a player, matches and tournaments, ranking list of the players |
| **Training** | Chess school, Find the mate, Tactics, Openings, Master games, Hold out, Endgames, Board and memory, Reading notation, Mate search |
| **Online** | games on FICS, Lichess and against another mbChess (own server, WLAN or internet), invitation by email, online panel, camera window, disconnect |
| **Game** | take back, move now, resign, step through the game, set up a position |
| **Engines** | engine analysis, analysis engine and lines, manage engines, endgame tablebases |
| **Board** | flip board, coordinates, board style, pieces, sounds, voice, DGT board |
| **View** | show and hide windows, window layout, window theme, start screen |
| **Language** | Deutsch or English |
| **Help** | this manual (F1), About mbChess, About Qt |

## The status bar

The status bar at the bottom is divided into sections:

- **Status:** general messages, for example "Game saved", "Book move" or "The tutor looks at
  your move ...". Without a message it shows "Ready".
- **Chessbook:** progress while a chessbook is read (only while reading).
- **Opening:** the ECO code and the name of the opening.
- **Benchmark:** progress of a running engine benchmark with a button to cancel it.
- **Player:** the name of the active player. A click on it opens "Players and business card".
- **DGT:** the state of the DGT board, for example "✓ matches the game" or "please play Nf6 on
  the board".

Text that is too long is shortened with "…"; the tooltip shows it in full.

## The toolbar

From left to right the toolbar holds: New game, Open game, Save game, Take back move, Move
now, Resign, go to the start, move back, move forward, go to the end, Flip board, Engine
analysis, Set up position, Mate search, Move sounds, Announce moves and DGT board. The icons
for move sounds, announcements and the DGT board show whether the function is on or off.

# Playing a game

## New game

**Play → New game** (Ctrl+N) opens the dialog for a new game. The ready-made opponents in the
same menu are quicker (chapter "The Play menu").

![The "New game" dialog](images/newgame.png)

| Setting | Meaning |
| --- | --- |
| **Opponent** | Engine (computer), Human (both sides on this board) or Engine against engine |
| **Your colour** | White, Black or Random |
| **Player** | who plays: one of the players of "Players and business card". The name is shown at the clock and in the saved PGN; the chosen player becomes the active player |
| **Engine** | the opponent. "Other engine…" picks a program file, "Manage…" opens the engine list |
| **Strength** | from "Beginner (about 1350 Elo)" to "Full strength" |
| **CPU cores**, **Hash table** | computing power and memory of the engine |
| **Engine thinks on your time (ponder)** | the engine already searches while you think, on the move it expects from you. If you play it, it answers faster and better. Only at full strength and with engines that can do it (Stockfish, Arasan, Texel, Fruit, Toga II, Glaurung, GNU Chess) |
| **Time control** | "No clock" or a time with increment, for example 5 min + 3 s |
| **Always promote to queen** | a pawn on the last rank becomes a queen without asking |
| **Play from the position on the board** | the game starts from the position set up instead of the initial position |
| **Opening book and chessbooks** | see the chapter "Opening books and chessbooks" |

With "Engine against engine" you choose one engine for White and one for Black, and watch.

## Making moves

You have several ways:

- **Click**: click the piece, then the target square.
- **Drag**: drag the piece onto the target square.
- **Type**: type the move into the field below the notation and press Enter, in algebraic
  notation (`e4`, `Nf3`, `O-O`, `exd5`, `e8=Q`) or in UCI notation (`g1f3`).
- **DGT board**: make the move on the electronic board (chapter "DGT board").

On a promotion mbChess asks for the piece, unless "Always promote to queen" is on.

## During the game

| Command | Key | Effect |
| --- | --- | --- |
| Game → Take back move | Ctrl+Z | takes back your last move (and the engine's reply) |
| Game → Move now! | Space | the engine has to move at once |
| Game → Resign | – | gives up the game |
| Board → Flip board | Ctrl+R | turns the board round |

During the game you can step back with the arrow keys. Moves are made only at the end of the
game, though; the End key takes you back there.

The game ends with checkmate, stalemate, threefold repetition, the fifty-move rule,
insufficient material, loss on time or resignation. Then the board becomes an analysis board:
you can try moves and switch on the engine analysis.

Commands that would end a running game (a new position, the board editor, the mate search, a
training task, a benchmark on the board, quitting the program) ask first.

# The Play menu

Besides "New game" the **Play** menu offers ready-made opponents: one click and the game
starts. Colour, time control, cores, hash and books are taken from the last settings
of "New game". The tooltip of each opponent describes its style and names the engine that plays
it. If that engine is missing, mbChess takes a suitable other one; if there is none at all, the
opponent is greyed out.

![The Play menu with the beginner opponents](images/play.png)

## Beginners

For everyone who is just learning chess or starting again. Beginner opponents play without a
clock and without an opening book, so you have all the time in the world.

| Opponent | Strength | Style |
| --- | --- | --- |
| Random mover | – | plays any legal move; for learning how the pieces move and capture |
| Piece hunter | about 200 Elo | captures whenever it can, the most valuable piece first, even when the piece is defended; for learning to set traps |
| Novice | about 400 Elo | often misses threats of a single move |
| Beginner | about 600 Elo | usually protects its pieces, but misses forks and skewers |
| Leisure player | about 850 Elo | likes to attack and makes human mistakes |
| Advanced beginner | about 950 Elo | plays actively, loses a piece now and then |
| Hobby player | about 1200 Elo | solid; mistakes only in longer variations |

The random mover and the piece hunter are played by mbChess itself, without an engine. The
others are Texel or Patricia at reduced strength. The Elo figures were measured in test
tournaments against Texel and are a guide.

## Against the computer

| Opponent | Strength |
| --- | --- |
| Casual player | about 1600 Elo: knows the basic rules of strategy, still overlooks tactics |
| Club player | about 1900 Elo: a solid club player |
| Expert | about 2200 Elo: a strong club player |
| Master | about 2500 Elo: plays like a master |
| Full strength | the engine at full strength: far stronger than any human |

These opponents are Stockfish (or else Arasan or Texel) at limited strength, with the time
control and books of "New game".

## Opponents with character

| Opponent | Strength | Style |
| --- | --- | --- |
| Attacker | about 1800 Elo | plays for the attack on the king and sacrifices material for it (Patricia) |
| Positional player | about 1800 Elo | plays calmly, improves its pieces and waits for your mistakes (Arasan) |
| Materialist | about 1800 Elo | grabs every pawn it can get and defends it (Texel) |
| Classic | about 2600 Elo | a classic engine of the 2000s without a neural network, at full strength: clear, principled chess (Fruit, Toga II or Glaurung) |
| Like Tal | about 2000 Elo | sacrifices for the attack and loves wild complications (Rodent IV) |
| Like Morphy | about 2000 Elo | quick development, open lines, attack (Rodent IV) |
| Like Kasparov | about 2000 Elo | dynamic, always looking for the initiative (Rodent IV) |
| Like Fischer | about 2000 Elo | clear, active, classical chess (Rodent IV) |
| Like Karpov | about 2000 Elo | small advantages, slowly squeezed (Rodent IV) |
| Like Petrosian | about 2000 Elo | prevents every counterplay and defends tenaciously (Rodent IV) |

The six "Like ..." opponents are played by the engine Rodent IV with one of its personalities.
Rodent comes with 38 of them (files in the folder `engines/rodent/personalities`); in "Manage
engines" you can set any of them with the option "Personality".

## Blitz

**Play → Blitz** starts a blitz game at once with 3+0, 3+2, 5+0 or 5+3 (minutes per player +
seconds added per move), either **against the computer** or for **two players at one board**.
Against the computer mbChess takes engine, strength, colour and books from the last settings
of "New game". **Other time control…** opens the "New game" dialog for a time control of your
own.

## Engine against engine

**Play → Engine against engine…** opens "New game" with the opponent "Engine against engine".
Choose the two engines and the time control and watch. For many games under equal conditions
there is the engine benchmark (chapter "Engine benchmark").

The **strength** applies to both engines, but only if both can be set to a lower strength
(Stockfish, Texel, Patricia, Arasan, Rodent IV and others). Glaurung, Fruit, Toga, Phalanx and Sjeng have no such setting;
if one of them plays, both engines play at full strength and the status bar says so. So a
held-down engine never plays against one at full strength. To compare the real playing
strength, choose "Full strength".

## Engine tournament

**Play → Engine tournament…** lets several engines play a round-robin tournament: every engine
against every other one, with the same openings for both colours. Give the tournament a
**name**, choose the participants and the time control as for the engine benchmark (chapter
"Engine benchmark"). With **Chess960** the engines play random Chess960 start positions, each
with both colours; only engines that know Chess960 can take part (Stockfish, Viridithas,
Patricia).

mbChess saves every finished game at once in the file `Tournaments/<name>.pgn` next to the
program; the dialog shows the exact path. The **tournament table** shows the standings with
points, Sonneborn-Berger score and a rough Elo estimate (**Elo +/-**, the difference to the
average of the participants), below it the **crosstable** (row against column: 1 won, ½ draw,
0 lost) and all games.

## Chess960

**Play → Chess960 (Fischer random)…** opens "New game" with **Chess960** switched on. The
pieces of the back rank then stand in one of 960 shuffled orders, the same for both sides; the
king always stands between the rooks and the bishops on squares of different colours. Choose a
**start position no.** from 0 to 959 or leave it at "random" (no. 518 is the normal initial
position). The number is shown in the status bar under "Opening" during the game.

Castling works as in normal chess: the king lands on g1 or c1 (g8/c8), the rook right next to
it on f1 or d1. Drag the king onto the target square or onto its own rook. All squares between
king, rook and their target squares must be empty, and the king must not pass an attacked
square.

Stockfish, Viridithas and Patricia can be your opponents; Fruit, Texel, Toga, Arasan and
Glaurung cannot play Chess960 (mbChess says so at the start). Opening books are off in
Chess960. The game is saved with `[Variant "Chess960"]` and the start position as FEN, so that
other programs read it correctly.

## Game with tutor

The tutor is a friendly but honest chess teacher. In games against the computer it looks at
each of your moves **before** it is played. If the move is bad, the tutor speaks up with a
picture, an explanation and a better suggestion.

![The tutor speaks up after a mistake](images/tutor.png)

- **Play → Game with tutor…** switches the tutor on and opens "New game".
- **Play → Tutor helps** switches it on and off for all games against the computer, the
  ready-made opponents included.
- **Play → Tutor speaks up at** sets how strict it is: at **Inaccuracies**, at **Mistakes**
  (default) or at **Blunders only**.

The tutor calculates with the analysis engine (**Engines → Analysis engine**). While it thinks,
your move is already shown on the board and the status bar says "The tutor looks at your move
...". It judges a move by how much your winning chances drop:

| Rating | Winning chance drops by |
| --- | --- |
| Inaccuracy | at least 5 percentage points |
| Mistake | at least 10 percentage points |
| Blunder | at least 15 percentage points |
| Terrible blunder | at least 35 percentage points |

Any mistake that costs 6 pawn units or more (the queen, for example) or allows the opponent a mate
also counts as a terrible blunder, even if the position was already lost or still clearly won.

The tutor's window names the move and its rating, what follows (for example "Then your opponent
mates you" or which piece is lost), how the evaluation drops, and a better move with an example
line. If a tactical motif is behind it, the tutor names it with the term from the chess school:
**fork**, **double attack**, **pin**, **skewer**, **discovered check**, **double check**,
**discovered attack**, **smothered mate** or **back rank mate**, for example "That is a fork:
the knight attacks king and rook at the same time." After a terrible blunder it shows a different picture and asks: "Are you stoned?!" You
have three choices:

- **Take back and think again**: your move is not played; you move again.
- **Play the tutor's move**: the tutor's suggestion is played.
- **Play my move anyway**: your move stands and the game goes on.

A move the tutor has nothing against is played without asking. In training tasks and rated
games the tutor is off.

## Rated game

In rated games you earn an **mbChess Elo rating** of your own. **Play → Rated game…** shows
your rating, your record (won, drawn, lost) and the last rated games. Choose colour and time
control and click **Start the game**.

![The "Rated game" dialog](images/rated.png)

- Each player has a rating of their own (chapter "Players and business card"). Depending on
  the playing strength on the business card you start at **800** (beginner), **1200** (casual
  player) or **1600 Elo** (club player). Your opponent is an engine (Texel preferred) set exactly to your
  current rating.
- After the game the rating changes by the Elo formula: by up to 40 points in the first 20
  games, then by up to 20.
- Below 1600 Elo the engine plays without an opening book.
- Taking back moves and the tutor are off.
- A game left unfinished (for example by a new game or by quitting the program) counts as
  lost.

**Reset rating…** starts again at the start rating and forgets all rated games of the active
player.

Rated games between two players at one board are described under "Challenge a player".

## Challenge a player

**Play → Challenge a player…** starts a game between two players of this computer. Both play on
the screen board or on a DGT board; no engine is involved.

![Challenge a player](images/challenge.png)

- **Challenger** and **Opponent**: two players of "Players and business card" (File menu). If
  there is only one, mbChess offers to add more.
- **Colour of the challenger**: White, Black or random (in a match for the first game, then the
  colours alternate).
- **Time control**: from 5 min + 3 s to 60 min + 30 s, or no clock.
- **A game (not rated)**: counts only in the players' statistics.
- **A rated game**: the mbChess ratings of **both** players change by the Elo formula (as in
  the rated game against the computer). The dialog shows the expected score first.
- **A match over** 2 to 40 games, rated or not.

After each game mbChess shows the result, in rated games the new ratings and in a match the
score; **Next game** continues the match, **Table…** opens "Matches and tournaments". The PGN
names the players as "Last name, First name" and has the event name, the round and the town of
the player with White (Site). A game that is broken off (for example by a new game) does not
count; it can be played later.

## Matches and tournaments

**Play → Matches and tournaments…** shows all challenges, matches and tournaments: the list on
the left, the chosen entry on the right with the pages **Standings**, **Crosstable** (Swiss
system: **Progress table**), **Chart** and **Games**. This is enough to run a club tournament
with guests from other clubs.

![A Swiss system tournament](images/swiss.png)

- **Challenge…** creates a game, a rated game or a match (as above).
- **New tournament…** creates a tournament (see below).
- **Play** starts the next open game (or the one chosen on the page "Games") on this computer,
  on the screen board or on a DGT board.
- **Enter result…** enters the result of a game played on a wooden board, also forfeits
  (+:-, -:+, -:-).
- **Round sheet…** shows all games of a round to enter the results.
- **Participants…** and **Settings…** change a running tournament.
- **Export** saves the report, pairing list, standings, games or chart (see below).
- **Open games** opens the played games as a game database.
- **Delete** removes the entry with its games; ratings and statistics stay.
- **Player management…** opens "Players and business card".

### Creating a tournament

**New tournament…** has three pages:

- **Tournament:** name, town, arbiter, system (round robin single or double, Swiss system with
  the number of rounds), time control, the **rating** for the start list and the evaluation
  (Elo, DWZ or mbChess rating; if a participant has none, mbChess takes one of the others),
  the points for a **bye** in a Swiss tournament (1 or ½) and whether the tournament is
  **rated** (then games between players of the player management change their mbChess
  ratings; guests have none).
- **Participants:** all players with title, name, club, Elo, DWZ and country.
- **Tie-breaks:** which tie-breaks decide equal points, and in which order.

![Participants of a new tournament](images/tournament-new.png)

Participants join in three ways:

- **Guest…** – somebody who is not in the player management, e.g. from another club: name,
  title (GM, IM, FM, CM, WGM …), club, Elo, DWZ, country (FIDE code such as GER), FIDE ID and
  year of birth. Guests exist in this tournament only.
- **From player management…** – players with a business card on this computer (or from the
  club server). Club and Elo come from the business card and can be changed for the tournament.
- **Import list…** – a CSV file, e.g. saved from a spreadsheet: one participant per line,
  columns separated by semicolons, commas or tabs. A header line may name the columns (name or
  first name/last name, club, Elo, DWZ, title, FIDE ID, country, year of birth); without one
  the order is name, club, Elo, DWZ, title. Names already in the list are skipped.

### Tournament systems

**Round robin:** everyone plays everyone, once or twice (second cycle with colours swapped).
The pairings are fixed from the start (Berger tables); with an odd number of players one is
free in each round. The **crosstable** shows each result (1, ½, 0, + and - for forfeits, · for
open) and the points.

![A round robin with crosstable](images/roundrobin.png)

**Swiss system:** a fixed number of rounds (at most as many as possible without anyone meeting
the same opponent twice). The start list is sorted by the chosen rating. Round one pairs the
top half against the bottom half (1–6, 2–7, … with ten players), each further round is paired
as soon as the one before is complete: by points, top half against bottom half in each score
group, without repeats. Nobody gets the same colour three times in a row or two more games
with one colour than with the other if it can be avoided. With an odd number the lowest player
without a bye gets the **bye**. The **progress table** shows the opponent (start number), the
colour (w/b), the result and in brackets the points after each round; F means bye, P pause.

![Progress table](images/tournament-progress.png)

### Results and the round sheet

A game played with **Play** on the board (also on a DGT board) enters its result itself and
goes into the game database of the tournament with the tournament name, round, board, Elo,
title and club of the players. For games on wooden boards there is the **round sheet**: all
boards of a round with the points before the round and a result choice for each board (1-0,
½-½, 0-1, +:-, -:+, -:-). **Save** takes all results at once; if the round is complete then,
mbChess pairs the next one of a Swiss tournament and shows it right away.

![The round sheet](images/roundsheet.png)

- A wrong result can be changed on the round sheet as long as the next round is not paired
  (round robin: at any time). Ratings and statistics stay as they are.
- **Swap colours** and **Swap opponents** (select two boards) change the pairings as long as
  the round has no result; **Pair again** pairs it again in a Swiss tournament.
- **Pairing list…** saves the pairings of the round as PDF or HTML to hang up, with fields for
  the results.
- **Play here** plays the selected game on this computer.

### Participants in a running tournament

**Participants…** shows the list of the chosen tournament.

![Participants of a running tournament](images/tournament-participants.png)

- **Edit…** changes title, club, Elo, DWZ and the other data.
- **Late entries:** in a Swiss tournament somebody can join at any time and plays from the
  next round on (from the current one if it has no result yet). In a round robin this is only
  possible before the first result; then all pairings are made again. The same applies to
  **Remove**.
- **Withdraw…** – a player leaves the tournament: open games are lost by forfeit (round robin:
  all remaining ones, Swiss system: the one of the current round), and a Swiss player is not
  paired any more. The results so far stay.
- **Pause…** (Swiss system) – a player sits out a round that has not started yet and gets the
  points for an announced pause (settings: 0, ½ or 1).

### Standings and tie-breaks

The **standings** are ordered by points, then by the tie-breaks of the tournament. You choose
their order when creating the tournament or under **Settings…**; the tooltip of a column header
explains the tie-break.

| Short | Tie-break | Meaning |
|---|---|---|
| BH | Buchholz | sum of the points of all opponents; a round without a game (bye, forfeit, pause) counts with the player's own points |
| BH-1 | Buchholz cut 1 | Buchholz without the weakest opponent |
| BH-M | Median Buchholz | without the strongest and the weakest opponent |
| SB | Sonneborn-Berger | points of the beaten opponents plus half the points of the opponents with a draw |
| DE | Direct encounter | points among the players with equal points (only if they all played each other) |
| Wins | Number of wins | games won over the board |
| Black | Games with Black | games played with Black |
| Prog | Progressive score | sum of the points after each round |
| ARO | Average rating of opponents | average rating of the opponents |
| Perf | Tournament performance | average rating of the opponents plus the FIDE difference for the score in percent |

Default for the Swiss system: BH-1, BH, SB, DE; for a round robin: DE, SB, Wins. The **chart**
shows the standings as bars like the ranking list of the players: medals for the first three,
green for won points, grey for drawn ones.

![Tournament standings as a chart](images/tournament-chart.png)

### Export

- **Report as PDF** – standings with tie-breaks, crosstable or progress table and all rounds
  with results, to print or send.
- **Pairing list of the current round as PDF** – to hang up.
- **Report as HTML** – the same report for the club website.
- **Standings as CSV** – for Excel or LibreOffice (semicolons).
- **FIDE tournament report (TRF)** – the FIDE format (TRF-16) with the start list and all
  results, e.g. for a rating evaluation.
- **Games as PGN** and **Chart as PNG**.

### Several boards in a club

With the **club server** (see below) all club computers know the same tournament. So each board
can have a computer, also with a DGT board: there you choose your own game and **Play**. The
other computers show in "Games" and on the round sheet where a game is being played ("being
played on …"). Results entered on different computers are merged; when the round is complete,
all computers pair the same next round. The tournament director enters games on wooden boards
on the round sheet.

Matches and tournaments are saved all the time and can be played over several evenings.

# Players and business card

Several people can play mbChess on one computer. Each gets a **business card** with a rating,
statistics and settings of their own. **File → Players and business card…** (Ctrl+Shift+P) or a
click on "Player" in the status bar opens it; it also appears at the start of the program and
greets the active player.

![Players and business card](images/players.png)

- **Player**: the list of all players. **New player** adds one, **Delete** removes the one shown
  with rating and statistics (the last one stays). **OK** makes the player shown the active
  player.
- **Business card**: salutation, first name, last name, town, club, e-mail (for invitations to
  online games), computer and a rating of the federation (Elo/DWZ). The name is shown at the
  clock and as "Last name, First name" in the PGN, the town as "Site", the federation rating
  as WhiteElo/BlackElo.
- **Photo…** (or a click on the picture) chooses a photo of your own; mbChess cuts it to a
  square and stores a copy. **mbChess picture** goes back to mbChess' picture with the
  initials.
- **Playing strength**: beginner, casual player or club player. With **Apply these presets**
  mbChess sets for this player:

| Playing strength | Tutor | Opponent in "New game" | Start rating |
| --- | --- | --- | --- |
| Beginner | on, already at inaccuracies | about 1000 Elo | 800 |
| Casual player | on, at mistakes | about 1500 Elo | 1200 |
| Club player | off (when switched on, only at blunders) | about 2000 Elo | 1600 |

- **Statistic**: the mbChess rating with the number of rated games and the record against the
  computer and against other players.
- **Don't show at start**: the card no longer appears at the start of the program.
- **About mbChess** shows the about box, **Help** this manual.

mbChess remembers the tutor, its level, the strength and the time control of "New game" for
each player; when the player changes, their settings apply. During a running rated game the
player cannot be changed.

## Ranking list of the players

**File → Ranking list of the players…** (Ctrl+Shift+L, also in the **Play** menu) shows all
players of this computer as a bar chart, for example as the ranking list of a club. The first
three places are marked gold, silver and bronze, the player logged in is shown in bold.

![Ranking list of the players](images/ranking.png)

- **Rank by**: what the players are ranked by.

| Rank by | Meaning |
| --- | --- |
| mbChess rating | the rating of the rated games (against the computer and between players) |
| Progress of the rating | how many points the rating has gained or lost since the first rated game |
| Elo/DWZ | the federation rating from the business card |
| Points against players | points from challenges, matches and tournaments (win 1, draw ½); the bar shows wins green and draws grey |
| Percentage against players | points per game against other players |
| Games against players | number of games, split into won (green), drawn (grey) and lost (red) |
| Percentage against the computer | points per game against the computer |

- **Club**: only the players of one club (as entered on the business card) or "Without a
  club". The choice appears as soon as a club is entered.
- **At least … games**: in the rankings by games, players with fewer games are listed at the
  end without a place. So nobody gets to the top with 100 % from a single won game.
- A click on a bar (or the arrow keys) shows the **Player** below: picture, place, rating,
  results against players and the computer and the **History of the mbChess rating** as a line
  chart. With the mouse on a bar, a tooltip shows the numbers.
- **Save as picture or PDF…** saves the ranking list with title, club and date as a PNG
  picture or a PDF page (A4), for example for the notice board of the club.
- **Players…** opens "Players and business card" to add players or to enter club and Elo/DWZ.

If a club runs mbChess on several computers, the club server (next section) keeps the players
the same: then every ranking list shows all members of the club.

## Club server and sync

When a club runs mbChess on several computers, each with its own player signed in, all members
with their ratings, statistics, matches and tournaments (league games too) should be the same on
all computers. The **club server** does this: one computer in the club network (WLAN or cable)
is the server, all others sync with it by themselves. **File → Club server and sync…** or a
click on "Club" in the status bar opens the settings.

![Club server and sync](images/club.png)

- **Club name** and **Password** must be the same on all computers of the club. Computers with
  another name or password do not see each other (a second club in the same network, for
  example). The password is optional.
- **This computer**:
  - **No sync**: mbChess only works with its own players (the default).
  - **Sync with the club server (client)**: mbChess looks for the server in the network and
    syncs automatically: at the start, after every change and as soon as another computer
    changed something. If mbChess does not find the server by itself (some networks block the
    search), enter its **Server address**, e.g. `192.168.178.20`.
  - **This computer is the club server**: the club's server. It only has to run while the
    computers are to sync; no extra hardware is needed.
- **State**: what the computer is connected to, when it synced last and how many members and
  tournaments the club data hold. **Sync now** syncs at once. The status bar shows "Club:
  synced", "offline" or, on the server, the number of connected computers.

**Only one server.** A club has exactly one club server. Switching on the server on a computer
while it already runs on another one asks first: **Become a client** (recommended) or **Take
over**. On a takeover the old server becomes a client by itself and passes all its data on. A
computer that was the server before and finds that another computer has become the server in
the meantime also becomes a client by itself and says so.

**Fail-safe.** Every computer has the complete club data and keeps a backup for each of the
last 14 days as well. If the server breaks down, switch on **This computer is the club server**
on any other computer: the others find it by themselves and send it everything they have.
Without a network every computer works on as usual and catches up as soon as the server can be
reached again.

**How it syncs.** Every change (a new member, an edited business card, a rated game, a
tournament result) carries the time it was made. If the same member was changed on two
computers, the later change wins. A member deleted on one computer disappears on all of them.
Players that a computer had before its first sync are joined with club members of the same name
(the data with more rated games stay). The settings of each player on one computer (tutor,
strength of the opponent, time control) are not synced.

**Sync file and backups.** Without a network it works by hand too: **Export…** writes the club
data into a sync file (`.mbclub`) that you take to another computer on a USB stick or by e-mail
and read there with **Import…**. Importing only takes over what is new or newer and makes a
backup first. **Restore backup…** reads one of the daily backups the same way.

The club server uses the ports 16018 (TCP, sync) and 16019 (UDP, search in the network). If the
firewall asks when it is switched on the first time, allow mbChess in the private network.

# The Training menu

The **Training** menu holds tasks that make you better step by step. Most of them run on the
main board, so a training task ends a running game (mbChess asks first). "Master games",
"Board and memory" and "Reading notation" open a window of their own and leave the game on the main board alone.

During a task no engine helps: the engine analysis is switched off. mbChess does not accept
wrong moves at all; it says why the move does not fit, and you simply try again.

## The chess school

**Training → Chess school…** (Ctrl+Shift+S) opens a beginners' course for everyone who wants to
learn chess or brush it up. It has 47 chapters in four parts:

| Part | Chapters |
| --- | --- |
| 1. The pieces and the rules | King, rook, bishop, queen, knight, pawn, board and starting position, notation, piece values, capturing, check, castling, mate, stalemate, draw rules, the opening, scholar's and fool's mate, rules at the board, reading notation |
| 2. Attack, defence and mating patterns | Attacking and defending (with exercises), mating patterns with queen, rook, bishop, knight and pawn, mate with king and queen, mate with two rooks |
| 3. Tactics and endgames | Double attack, pin, skewer, discovered and double check, discovered attack, overloading, deflection, smothered mate, opposition, mate with the rook, winning and drawing pawn endgames, rule of the square, in-between move |
| 4. Practice games | Games at odds against the computer, pawn chess, gladiator fight (queen against pawns) |

![The chess school: a lesson with animation](images/chess-school.png)

On the left is the table of contents with your progress ("3/8" exercises solved, a tick behind
each solved exercise). A click jumps to any chapter and page. Each chapter starts with a start
page and ends with a summary ("Remember"). In between:

- **Lessons** explain something with a little animation on the board: moves, arrows, framed
  squares and speech bubbles. The buttons below the board play it, pause it or go step by step
  forward and back. An info card next to the board holds the key points.
- **Exercises** let you move yourself: reach targets, capture pieces, give check, mate, find a
  solution, hold a draw, click squares or answer a question. Where it fits, the computer
  defends. **Help** first gives a tip, then shows the piece and finally the move; **Show
  solution** plays the solution, **Take back** and **Start again** help with the next try.

**Next** and **Back** page through the whole course, across chapters too. mbChess remembers
where you stopped and opens the chess school there next time. **Start the chapter again** jumps
to the beginning of the chapter, **Reset the course…** forgets all solved exercises. On narrow
screens (phone, tablet in portrait) the info card is below the board and the button
**Chapters** opens the table of contents.

Many exercises in parts 2 and 3 come from the free puzzle database of lichess.org (CC0); they
have "(lichess)" in their title.

### The book as PDF

The whole course is also available as a book for reading and printing: **Help → Book "Learn chess
with mbChess" (PDF)** opens it in the PDF viewer (German: "Lerne Schach mit mbChess"). It contains
all lessons as diagrams, all exercises with solutions and at the end a **glossary** with short
explanations of more than 110 terms from the chess world: technical terms such as zugzwang or
pin, file formats and program terms such as FEN, PGN, UCI or Elo, and the best-known openings from
the Ruy Lopez to the Queen's Gambit. The table of contents, the solutions and the references in
the glossary are clickable. The script `tools/school-book/run.sh` rebuilds both books; the terms
are in `tools/school-book/glossary.txt`.

### Your own chapters

Every chapter is a text file. Put your own chapters into the folder `Training/School` next to
the program; a chapter with the same `id` as a built-in one replaces it. The format is described
in `src/app/schoollesson.h`, the files in `src/app/resources/school` are examples. The script
`tools/check-school.py` checks your own chapters (positions, moves, solutions, mate in n, both
languages): `python3 tools/check-school.py my-chapter.txt`.

## The training window

Each task on the main board comes with the window **Training** (as a tab next to "Engine"). It
shows the title of the task (for example "Mate in 2 - puzzle 15 of 719"), the task itself, its
source (for example a Lichess puzzle with a link), messages about your moves in green (solved)
or red (failed) and your progress.

![The training window with a tactics puzzle](images/training.png)

| Button | Effect |
| --- | --- |
| **Hint** | a hint, for example "Move the knight. The first move gives check." |
| **Show solution** | shows the solution (mate and tactics puzzles only) |
| **Try again** | starts the same task again |
| **Next puzzle** / **New position** / **New game** | the next task of the same kind |
| **End training** | ends the task; the board becomes an analysis board |

If you need a hint or make a mistake, you still solve the task, but it does not count as solved
and comes back later. mbChess remembers your progress (solved puzzles, best times, records);
the menus show it after each entry, for example "Fork (3 of 378 solved)". Each kind of training
has an entry **Reset progress…** (or "Reset results…", "Reset records…").

## Find the mate

**Training → Find the mate** offers **Mate in 1**, **Mate in 2** and **Mate in 3**, with about
700 puzzles each from the free puzzle database of lichess.org (CC0) and puzzles of mbChess's
own. They go from easy to hard.

In the Lichess puzzles your opponent makes a move first; watch it, then you find the mate. After
that the opponent always defends with the move that delays the mate longest. mbChess solves
every position exactly by itself: any move that mates in the moves left counts, even if it is
not the one in the solution. A move that does not mate in time is refused ("Nf7 does not mate
in time").

## Tactics

**Training → Tactics** holds more than 2,300 puzzles from lichess.org (CC0), sorted by theme:

| Group | Themes |
| --- | --- |
| Basic motifs | Hanging piece, Fork, Pin, Skewer, Discovered attack, Double check, Trapped piece |
| Combinations | Deflection, Attraction, Sacrifice, Capture the defender, Clearance, Interference, Intermediate move, X-ray attack |
| Special moves | Quiet move, Defensive move, Zugzwang, Promotion |
| Attack and endgame | Attack on the king, Pawn endgame, Rook endgame |

**Mixed** takes puzzles of all themes. As in "Find the mate" the opponent moves first. Then you
find the best move and play the whole combination; the opponent answers with the moves of the
solution. Only the move of the solution counts (or a move that mates at once). A puzzle you did
not solve comes back after three others. The hint names the piece and the puzzle's other
themes.

## Puzzle rating and repeating mistakes

In **Find the mate** and **Tactics** every Lichess puzzle has a rating, and you get a
**puzzle rating** of your own. It starts at 1500 and changes by the Elo formula: a solved
puzzle earns points, the more the harder it was; a wrong move, a hint or the shown solution
costs points. Only the first try at a puzzle counts. In the first 30 puzzles the rating moves
faster (up to 40 points), after that by up to 20. The training window shows the rating with
the last change, for example "Your puzzle rating: 1479 (−21)".

- **Puzzles matching my rating** (in the menus Find the mate and Tactics, on by default): the
  next puzzle is about as hard as your rating. Off: the puzzles come from easy to hard.
- **Reset puzzle rating…** starts again at 1500; solved puzzles stay solved.
- **Tactics → Repeat mistakes** collects all puzzles where you made a mistake or looked at the
  solution, even if you went on to the next puzzle right away. A puzzle solved without mistakes
  leaves the list. In Find the mate such puzzles come back by themselves after three others.

## Openings

**Training → Openings** trains openings move by move. The opponent picks a different
continuation each time, the more common ones more often.

- **Repertoire**: built in are, for White, the Italian Game, London System, Queen's Gambit,
  Ruy Lopez and Vienna Game, and for Black the Caro-Kann, Fort Knox Variation, French Defence,
  Nimzowitsch Sicilian, Sicilian Najdorf and Slav Defence. Each repertoire has a submenu
  of its own:
  - **Explain and play through** puts the opening on the board. The window **Explanation**
    shows the idea of the opening and, for the important moves, why they are played. Step
    through the main line with **Forward** and **Back** (or the arrow keys); where the
    repertoire covers other replies of the opponent, the explanation names them, and a click on
    the move in the notation follows that variation. **Practise this opening now** starts the
    training.
  - **Practise as White** or **Practise as Black** starts the training at once. During the
    training, too, the button **Explain the opening** in the window Training shows the
    explanations.

  When practising you play the moves of your repertoire until the line ends. A move that is not in the repertoire is
  refused. The menu shows how many lines you have already played without a mistake.
  - **Repeat my mistakes (… due, … in all)** appears as soon as you have made a mistake in this
    repertoire (see below).
- **Repertoire from your own mistakes**: mbChess remembers every position in which you played
  a wrong move while practising. The same after a game against the computer: if you left one of
  your repertoires there from the third move on, the position is noted and the status bar says
  so. **Repeat my mistakes** starts the training right in the position that is due. The
  positions come back like a flash-card box (Leitner system): answered correctly after 3, then 7,
  then 21 days; after the fourth correct answer the position counts as learnt. A mistake puts it
  back into the first box (again tomorrow). When nothing is due, the menu entry names the next
  date. **Forget my mistakes** clears the list of the repertoire.
- **Own repertoires (folder)…** opens the folder `Training/Repertoire` next to the program.
  Put PGN files with your repertoire there, variations welcome. The tag `[Repertoire "White"]`
  or `[Repertoire "Black"]` in the PGN says which side it is for; without it the menu offers
  both colours. The PGN files of opening courses (from ChessBase or Chessable, say) work too:
  all games and variations of a file are joined into one repertoire. If needed, write
  `[Repertoire "White"]` or `"Black"` into the first game so that only the right colour is
  offered.
- **Opening book**: **Book moves as White** and **Book moves as Black** train the moves of the
  opening book chosen in "New game", up to the move number set there.

## Master games

**Training → Master games…** opens a window of its own where you guess the moves of a master.
Five famous games are built in: Anderssen – Kieseritzky ("The Immortal Game", 1851),
Anderssen – Dufresne ("The Evergreen Game", 1852), Morphy – Duke Karl and Count Isouard ("The
Opera Game", Paris 1858), Réti – Tartakower (Vienna 1910) and Ed. Lasker – Thomas (London
1912). **File…** loads any other PGN file.

![Master games](images/masters.png)

Choose the game, your colour, from which move you guess, and how long the engine may check each
move, and click **Start**. Then:

- The master's move gives **10 points**.
- Another move gives up to 8 points, as the analysis engine rates it against the master's move.
- **Hint** shows the piece the master moves; the move then gives only half the points.
- **Show the move** shows the master's move, without points.

At the end you see your points, the percentage and how many master moves you found; mbChess
remembers your best result for each game.

## Hold out

In **Training → Hold out** you play against the strongest engine there is (Stockfish, or else
Arasan or Texel) at full strength. The aim is not to win but to hold out as long as possible:
the game ends as soon as the engine's evaluation for you falls below a limit.

- **Play as White** / **Play as Black** starts the game; your record is shown after it.
- **The game ends below** −1, −2 (default), −3 or −5 pawns.
- **Engine time per move**: 1, 2, 5 or 10 seconds.

The moves you held out are counted. Each colour and limit has a record of its own. Taking back
moves sets no record. There are no hints here.

## Endgames

**Training → Endgames** trains the most important basic endgames against an engine that defends
as well as it can (Texel preferred, 1 second per move). The positions are different every time.

| Endgame | Task | Move limit |
| --- | --- | --- |
| King and queen against king (KQK) | mate | 15 moves |
| King and rook against king (KRK) | mate | 25 moves |
| Two bishops (KBBK) | mate | 30 moves |
| Bishop and knight (KBNK) | mate | 40 moves |
| King and pawn: win | promote the pawn without throwing the win away | 20 moves |
| King against king and pawn: hold the draw | hold the draw or take the pawn | 20 moves |

mbChess knows the pawn endgames completely and checks each of your moves: a move that throws
the win away or loses ends the task with an explanation. For the mating endgames this needs the
Gaviota tablebases (chapter "Endgame tablebases"); without them mbChess checks only the number
of moves and the result. With tablebases the hint names the good moves; the training window
also gives a tip on the method (for example the bishops' wall in KBBK).

## Board and memory

**Training → Board and memory** opens a window of its own with exercises for board vision. At
the bottom of the window you choose whether the board is seen from Black and whether the
coordinates are shown.

![Board and memory: Find the square](images/boardtraining.png)

| Exercise | Task |
| --- | --- |
| **Find the square** | a square is named: click it on the board |
| **Name the square** | a square is marked: type its name (for example e4) |
| **Light or dark?** | without looking at the board: is the named square light or dark? |
| **Remember the position** | look at a position, then set it up again from memory |
| **All checks and captures** | find every check and every capture of the side to move |
| **All moves** | find every legal move of the side to move |

The three square exercises run against the clock: 20 squares, each mistake costs 5 seconds.
mbChess remembers your best time.

In **Remember the position** you choose one of six levels (from a few pieces up to the full
position with 32 pieces) and the time to look. Then the position disappears and you set it up
again: choose a piece below or above the board and click the squares, or drag the pieces; a
right click removes a piece. **Check** shows pieces on wrong squares in red and missing ones
with a red frame; you can switch between your position and the original.

In the two move exercises you make the moves on the board; they are not played, only counted.
**Give up and show the rest** shows the missing moves in red.

## Reading notation

**Training → Reading notation** shows how to read the shorthand of chess books and of the
analysis, for example **16.Bd3?! (16.dxc5 Nxc5 17.Nf1 Bg6 =)**. All exercises open a window of
their own; the game on the main board stays as it is. What the signs mean is explained in the
chapter "Reading chess notation".

![Reading notation: explained examples](images/notation.png)

| Item | What happens |
| --- | --- |
| **Explained examples …** | short annotated games (Italian, Légal's mate, scholar's mate with a variation, the Elephant Trap, special moves in an endgame) |
| **The chapter in the chess school …** | opens the chess school at the chapter "Reading notation" |
| **Play the move …** | a move is given in notation, you play it on the board |
| **Write the move …** | a move is played on the board, you write it down |
| **Read the signs …** | what do ?!, ∓, #3 or 16… mean? Four answers to choose from |
| **Reset results …** | forgets the best times |

In the **explained examples** you pick an example at the top. With the arrow buttons (or the
arrow keys) you go through the notation move by move, in the order a book prints it: after a
move comes the variation in brackets, then the game goes on. Every move is shown on the board;
for a variation the board first goes back to the position before it. Below, mbChess takes the
move apart: move number, piece, extra sign (which knight?), capture, target square, promotion,
check or mate, then the assessment signs, the engine's number and the comment. **Play** (space
bar) goes on by itself. With **figurines** you see ♘f3 instead of Nf3.

The three drills run against the clock: ten questions, every mistake costs 5 seconds, mbChess
keeps the best time. The positions come from real games. In **Write the move** you type the
move with your piece letters (Nf3, Rxe4+, O-O, e8=Q) and press Enter; you do not need to write
the move number. A missing x, + or # counts as a mistake, and mbChess says what is missing.
After every mistake the right move is explained part by part.

Put examples of your own as PGN files into the folder `Training/Notation` next to the program.
Comments may hold both languages: `{[%de] deutscher Text [%en] English text}`; the tags
`Name_de`, `Name_en`, `Intro_de` and `Intro_en` give the title and the introduction.

## Mate search

**Training → Mate search…** (Ctrl+M) lets an engine look for a mate in any position, for
example a puzzle from a book. It is described in the chapter "Mate search".

## Puzzles of your own

Put more puzzles into the folder `Training` next to the program:

- `mate1*.txt`, `mate2*.txt`, `mate3*.txt` for mate in 1, 2 and 3 and `tactics*.txt` for
  tactics, one puzzle per line in the format `Name;FEN;opponent's move;solution;rating` (moves
  in UCI notation, several solution moves separated by spaces; "-" if the opponent does not
  move first; for tactics the themes as a sixth column, for example `fork pin`).
- Or a CSV file from the lichess.org puzzle database (`lichess_db_puzzle.csv` or a part of it);
  mbChess sorts the puzzles in by itself.

# The Online menu

In the **Online** menu you play games against people at other computers: on FICS, on Lichess
or directly against another mbChess. The board, the DGT
board, the notation and the clock work as in any other game: you move on the board (with the
mouse, by typing or on the DGT board), mbChess sends the move to the server and shows your
opponent's move as soon as it arrives. mbChess sets the clock whenever the server reports it;
what the server says counts.

So that nobody gets outside help, mbChess switches the engine analysis and the tutor off in
online games, and moves cannot be taken back. After the game the analysis works again, and the
game can be saved as PGN like any other (with the names, ratings and the server in the
headers).

## The Online panel

When you connect, the **Online** panel opens (as a tab next to "Engine"; open it again with
**Online → Show the online panel**). It shows:

- at the top the state of the connection, e.g. "FICS: connected as GuestABCD", and during a
  game the players, the time control and your colour,
- the buttons **Offer draw**, **Resign**, **Abort** (ends the game without a result, only in the
  first moves), **Rematch**, **Invite by email...** and **Disconnect**. When your opponent
  offers a draw, a line with **Accept** and **Decline** appears above them,
- **Look for a game**: minutes and seconds per move, colour, rated or not and, if you like, a
  particular opponent. Without an opponent an open seek goes to everybody, with one a challenge
  to that player. **Stop looking** withdraws both,
- the **open seeks and challenges** of other players. A double-click (or **Play**) accepts a
  seek; a challenge to you is shown in bold and can also be declined,
- below, the messages of the server and your opponents. In the line beneath you write to your
  opponent (on FICS: any FICS command).

**Game → Resign** and the resign button of the toolbar send the resignation to the server. If
you start another game, open a file or quit mbChess during an online game, mbChess asks first;
the online game is then aborted (before the second move) or resigned.

![A game on FICS](images/online.png)

## FICS

**Online → FICS (Free Internet Chess Server)...** connects to FICS (`freechess.org`, port
5000), a free chess server with players from all over the world. As a **guest** you can play at
once, but only unrated games; with a free account from www.freechess.org your games are rated.
mbChess remembers name, server and port, but not the password.

After logging in, the Online panel lists the open seeks for normal chess (blitz, lightning,
standard; variants such as crazyhouse or suicide are left out). Accept one, or look for a game
yourself. If your time runs out, FICS decides that itself; if your opponent's does, mbChess
claims the win ("flag").

You can type any FICS command into the input line, e.g. `say Good luck!` (to your opponent),
`tell name text`, `finger name` (about a player) or `who` (who is there). `help` shows the FICS
help.

## Lichess

**Online → Lichess (lichess.org)...** connects to Lichess, the large free chess server. mbChess
plays there through the Lichess **Board API**: you make the moves yourself, on the board in
mbChess or on the DGT board. Engines must not help you on Lichess; that is why mbChess offers no
engine games (bot accounts) there.

Lichess needs an account (free) and a **personal access token**. This is how you get it:

1. In the login window click **Create a token on lichess.org...**. The Lichess page opens with the
   rights mbChess needs ("Play games with the board API", "Create, accept, decline challenges",
   "Create, update, and join tournaments" and "Read followed players") already ticked. A token
   from mbChess 0.1.38 or older lacks the last two; for tournaments and friends create a new one
   once.
2. Log in to Lichess, click **Create** at the bottom and copy the token (it starts with `lip_`).
3. Paste the token into the **Token** field and click **Connect**.

With **Remember the token on this computer** mbChess keeps the token in its settings; otherwise it
asks again next time. You delete a token you no longer need on lichess.org under Preferences →
API access tokens.

After logging in, look for a game in the Online panel: without an opponent an open seek to
everybody (it stays until an opponent is found or you click **Stop looking**), with the name of a
Lichess player a challenge to that player. Challenges to you appear in bold in the list; a
double-click accepts them. If a game of your account is already running when you connect (started
in the browser, for example), mbChess takes it over with all its moves. Lichess decides about the
clock, draws, resignations and time forfeits. In the input line you write to your opponent (the
game's chat). **Rematch** challenges the last opponent again with colours reversed.

Lichess does not give programs a list of the players who are waiting for a game right now; it
chooses the opponent for a seek itself. So the Online panel shows two other lists below:

- **Tournaments**: Lichess' running and upcoming arena tournaments (standard chess) with time
  control, number of players and time left or start. **Take part** (or a double-click) joins;
  Lichess then pairs you again right after each game, and the games run on the board like any
  other, also on the DGT board. **Leave** withdraws you; mbChess does that itself when you
  disconnect. **Refresh** reloads the list.
- **Friends**: the players you follow on Lichess, with "online", "playing" or "offline" (updated
  every minute). **Challenge** (or a double-click) challenges the selected player with the time,
  colour and rating setting of "Look for a game". Whom you follow you set on lichess.org in the
  player's profile.

![Tournaments in the Online panel](images/lichess-tournaments.png)

![A game on Lichess](images/lichess.png)

## Against another mbChess (own server)

Two mbChess can also play each other directly, without a chess server: in the same **WLAN**
(or network) or over the **internet**. One mbChess offers the game, the other joins. On each
side a human (on the board or the DGT board) or an engine plays; so two engines on two computers
can play each other too.

**Offer a game.** **Online → Offer a game (own server)...** asks for your name (from the active
player, see the player management), who plays here (you or an engine with strength and threads),
your colour (White, Black or random), the time control (minutes and seconds per move; 0 + 0
plays without a clock) and the port (default 16016). Then mbChess waits for an opponent. The
Online panel shows this computer's address, the port and a five-character **join code**; only
someone who knows the code can join. After a game mbChess waits for the next opponent until you
click **Disconnect**.

![Offer a game](images/lan-host.png)

**Join a game.** **Online → Join a game of another mbChess...** lists the games offered in the
WLAN. Click one (address and port are filled in), enter the join code and choose who plays
here. Over the internet you type address and port from the invitation yourself. As soon as the
connection stands, the game begins.

![Join a game](images/lan-join.png)

**Over the internet.** The router of the one who offers the game must forward the port (TCP,
default 16016) to that computer ("port forwarding" in the router's settings); the opponent then
enters the public address of this router (shown in the router's settings or on pages like "what
is my IP"). A firewall on the computer must allow incoming connections for mbChess; Windows asks
the first time you offer a game. To find games in the WLAN mbChess also uses UDP port 16017.

**mbChess AMIGA in WinUAE.** If the opponent is mbChess AMIGA in the WinUAE emulator, the connection
depends on the emulator's network (in WinUAE under **Hardware → Expansions**):

- **bsdsocket.library** (WinUAE provides the TCP/IP stack): the Amiga uses the address and the
  network of the PC. Use mbChess AMIGA 1.0.5 or later for this.
- **uaenet.device with SLIRP** (no extra program): the Amiga sits as if behind a router, usually
  with the address 10.0.2.15, and cannot be reached from outside.
    - *The Amiga offers the game:* the WinUAE configuration file (.uae) needs the line
      `slirp_ports=16016` (quit WinUAE first, start it again afterwards). Without it the game appears in the
      list, but the connection is refused. The address is that of the PC that runs WinUAE, 127.0.0.1 on
      the same PC.
    - *This mbChess offers the game:* the Amiga does not find it by itself. Type address, port and join
      code there; if WinUAE runs on the same PC, the address is 10.0.2.2. With `slirp_ports=16016` in the
      configuration WinUAE occupies port 16016 of its PC. mbChess then takes the next free port, mostly
      16018; the Online window shows it.
- **uaenet.device with the PC's network card** (needs the program Npcap): the Amiga gets an address
  of its own in the home network, and games are found in both directions. In a WLAN some cards
  and routers do not allow this.

If the PC has several network connections (for example LAN and VPN), its game may appear in the
Amiga's list several times with different addresses. It is the same game; the address from the
home network is the best choice.

During the game moves, clock times, draw offers, resignation, rematch (with colours swapped) and
messages go directly between the two mbChess. If an engine plays for you, you can still accept a
draw offer some moves later; a move of your own refuses it. If your opponent would like a rematch, mbChess asks
you; **Accept** starts the new game. Mate, stalemate and draws by rule are detected by
both sides; if the connection breaks, the game ends without a result.
If an engine plays on one side, mbChess sends its evaluation with every move: the **evaluation
graph** on both computers shows the evaluations of both engines (also against mbChess AMIGA, once
it sends its evaluation too). Moves of a human and book moves have no evaluation.

![A game against another mbChess](images/lan-game.png)

### Camera: seeing each other while playing

In a game against another mbChess both players can see each other through their webcams.
**Online → Show the camera window** opens the window **Camera**: at the top, large, the picture
of your opponent, at the bottom left, small, your own (mirrored, as in a mirror). Choose the
camera from the list and click **Switch the camera on**. The camera is off every time mbChess
starts and only goes on when you switch it on; **Switch the camera off** stops sending at once.
Your opponent sees your picture only while your camera is on; when they switch theirs on,
mbChess says so in the status bar.

There are pictures only, no sound. The pictures (about ten per second, 320 × 240 pixels) go over
the same connection as the moves, so over the same port; no second port forwarding is needed. On
a slow connection mbChess leaves pictures out; moves never wait for a picture. The camera window
works only in games against another mbChess (version 0.1.40 or newer), not on FICS or Lichess.
macOS asks the first time whether mbChess may use the camera.

![The window Camera during a game](images/lan-camera.png)

## Invite by email

**Online → Invite by email...** (also in the Online panel) invites one person to a game against
you. mbChess asks for the email address and opens your mail program with a ready invitation that
you only have to send. For FICS it says under which name you are logged in and with which
command (`match your-name minutes seconds`) your guest challenges you, for Lichess a link that opens "Play with a friend" against you on
lichess.org, for a game you offer yourself (own server) address, port and join code. mbChess
asks for the address first: in the WLAN this computer's, over the internet the public one of
your router. It also says where to get mbChess. For FICS and Lichess the time control comes
from "Look for a game". mbChess itself sends nothing; without a mail program it puts the
invitation into the clipboard and shows it.

# Opening and saving games

## PGN files

**File → Open game (PGN, ChessBase)** (Ctrl+O) reads a PGN file with variations, comments,
symbols ($1, $2 …) and evaluations (`[%eval]`). **File → Save game as PGN** (Ctrl+S) writes the game with
its variations, comments and the engine's evaluations.

If the game holds moves, variations or comments that are not saved yet, mbChess asks before
they are lost (on quitting, a new game, opening another game, a new position) and offers
**Save game…**.

### Arrows, squares and evaluations in comments

PGN files from ChessBase, Lichess and many chess courses hold commands for coloured squares
(`[%csl Gd4,Re5]`) and arrows (`[%cal Gg1f3]`) in their comments. mbChess draws them on the
board when you go to the move (green, yellow, red, blue); the notation shows only the text.

You can draw such marks yourself, as on Lichess: a click with the **right mouse button** on a
square colours it, dragging with the right button held to another square draws an arrow.
Without a key it is green, with **Shift** (or Ctrl) red, with **Alt** blue, with **Alt+Shift**
yellow. The same mark again removes it, another colour replaces it. While replaying and
analysing, the marks go into the comment of the current move and are saved with the game; in a
running game and in training they are only notes for the current position. A
ChessBase evaluation profile (`[%evp …]`) becomes the evaluations of the main line and so the
evaluation graph. Accented letters also come out right in older files that are saved in the
Windows code page instead of UTF-8.

## Game databases

If the file holds several games, the window **Games** shows a list: number, White, Elo, Black,
Elo, result, moves, ECO, date, event, site and round. Click a column header to sort; the search
field filters by player, event, site, ECO or year. Double click or Enter loads a game.
**File → Previous game** (Ctrl+PgUp) and **Next game** (Ctrl+PgDown) step through the
(filtered) list.

mbChess reads large files (60,000 games and more) in the background; you can go on working
meanwhile.

### Editing databases

The menu **File → Database** (and the context menu of the list, right mouse button):

- **Save the game into a database…** appends the game on the board to a PGN file. Choose an
  existing file or type a new name; the open database is suggested, else the one used last.
- **Write the changes of the game back into the database** replaces the game loaded from the
  list with the game on the board, for example after you added comments, variations or
  arrows. mbChess asks first and names both games.
- **Delete the selected games** (Del key in the list) deletes the selected games. Select
  several with Ctrl and Shift clicks.
- **Find duplicate games** finds games with the same players, date, result and moves. Show
  them, or delete the surplus copies at once; the first game of each group is kept.
- **Find games with the board position** shows all games whose main line reaches the position
  on the board, transpositions included. Set the position up or play the moves first.
- **Show all games** shows the whole list again (as does the button above the list).

Before each change the old file is kept as `<name>.pgn.bak`. The PGN copies of ChessBase
databases are not changed (they would be made again); save games from them into a PGN
database of your own.

## ChessBase databases

mbChess also opens ChessBase databases in the `.cbh` format (with the companion files `.cbg`,
`.cba`, `.cbp`, `.cbt` … in the same folder). Simply choose the `.cbh` file in **File → Open
game**. The first time, mbChess converts the database once into a PGN copy (with a progress
dialog); after that it opens at once. If the database changes in ChessBase, the copy is made
again. Players, Elo, event, site, date, round, ECO, variations, text comments (the program's
language preferred, else English or German), symbols and coloured squares and arrows are taken
over.

**File → ChessBase → Convert a ChessBase database (.cbh) to PGN…** writes the games to a PGN
file you can keep and pass on; the folder `Chessbooks` is suggested. Deleted games, plain text
entries and Chess960 games are skipped; a damaged game, or one with a null move, is taken over up to that spot.
mbChess does not read the newer ChessBase formats `.cbv` (archive) and `.cbone`; save such
databases as `.cbh` in ChessBase.

## FEN

**File → Set position from FEN** puts a position from a FEN line on the board, **File → Copy
FEN** copies the FEN of the current position to the clipboard. The FEN is also always shown
below the board.

## Diagrams and PDF

In **File → Diagram and PDF**:

- **Copy diagram as picture** (Ctrl+Shift+C) puts the position on the clipboard as a picture,
  to paste it into a word processor, an e-mail or a forum.
- **Save diagram as picture…** writes it as a PNG file (800 × 800 pixels).
- **Export the game as PDF…** writes the game as a PDF document (A4) with players, event and
  result, the moves with comments and variations, and diagrams. First choose after how many
  moves a diagram comes, whether comments with arrows or coloured squares get a diagram,
  whether the final position is shown and whether the variations go in. The PDF then opens in
  the PDF viewer.

The diagrams use the board style and pieces you have set and show arrows and coloured squares
from the comment of the move.

# Notation, variations and comments

The notation shows one move per line (number, White, Black). Comments are in italics on their
own lines, variations indented in brackets.

| Action | Effect |
| --- | --- |
| Click a move | goes to this position |
| ← / → | one move back / forward |
| Home / End | to the start / to the end |
| Click into the evaluation graph | goes to this move |

Outside a running game, a move in the middle of the game becomes a new variation. The context
menu (right mouse button) of a move offers:

- **Promote variation**: the variation becomes the main line.
- **Delete from here**: removes the move and everything after it.
- **Edit comment…**: write or change the comment after the move.

## Reading chess notation

A move in shorthand consists of the **piece** and the **target square**: **Nf3** means a knight
moves to f3. Pawns have no letter: **e4**. Where the piece comes from is only written when two
pieces of the same kind could go to the square.

| Sign | Meaning |
| --- | --- |
| **K Q R B N** | king, queen, rook, bishop, knight (German **K D T L S**, as figurines **♔ ♕ ♖ ♗ ♘**) |
| **e4** | a pawn moves to e4 (pawns have no letter) |
| **16.** / **16…** | White's / Black's 16th move; **16.Bd3 Bg6** is the whole 16th move |
| **x** | captures: **Bxf7**; a pawn names its file: **exd5** |
| **Nbd7**, **R1e2** | extra sign: the knight from the b-file, the rook from the 1st rank |
| **+** / **#** | check / mate |
| **O-O** / **O-O-O** | short / long castling (also 0-0, 0-0-0) |
| **e8=Q** | promotion: the pawn becomes a queen on e8 |
| **e.p.** | en passant, capturing in passing (often left out) |

Signs after a move judge the move, at the end of a line of moves the position:

| Move | Meaning | Position | Meaning |
| --- | --- | --- | --- |
| **!!** | brilliant move | **=** | equal |
| **!** | good move | **⩲** / **⩱** | White / Black is slightly better |
| **!?** | interesting move | **±** / **∓** | White / Black is clearly better |
| **?!** | dubious move, inaccuracy | **+−** / **−+** | White / Black is winning |
| **?** | mistake | **∞** | unclear |
| **??** | blunder | **□** | the only good move |

Whatever stands in **round brackets** is a **variation**: a move that was not played and how the
game would have gone on. An example from the game analysis:

> **16.Bd3?!** Inaccuracy: position afterwards: slight advantage for Black (−0.70). Better was
> 16.dxc5 (+0.00). **(16.dxc5 Nxc5 17.Nf1 Bg6 18.Be3 a6 19.Nh4 Be4 =)**

Read: on move 16 White played the bishop to d3, a dubious move. Afterwards the engine sees Black
about 0.7 pawns ahead. 16.dxc5 would have been better (the d-pawn captures on c5), after which
the position is equal; the bracket shows how the game could go on and ends with **=**. How to
read the engine's numbers is explained under "Reading evaluations". For practice there is
**Training → Reading notation** and the chapter "Reading notation" in the chess school.

# Analysis

## Engine analysis

**Engines → Engine analysis** (Alt+F2) lets an engine search the position on the board without
a time limit. The engine window shows the evaluation, depth and main line of every line. The
analysis follows every move and every step through the game.

![Engine analysis with three lines](images/analysis.png)

- **Engines → Analysis engine** chooses the engine.
- **Engines → Analysis lines** sets 1 to 5 lines (MultiPV). Some engines show only one line.

The evaluation of the best line is stored at the move; it appears in the evaluation graph and
in the saved PGN. During a running game against an engine or with a clock and during a
training task the analysis is locked.

## Analysing a game

**Engines → Analyse game…** (Ctrl+Shift+A) lets an engine check every position of the main
line for a fixed time. In the dialog you choose the engine, the **time per move** (1 to 60
seconds), the number of cores and whether the moves of both sides or only of White or Black
are marked; mbChess shows the expected duration. During the analysis the board follows the
position being checked; **Cancel** stops it.

mbChess then compares every move played with the engine's best move and measures how much the
winning chances drop (as on lichess.org):

| Mark | Meaning | Loss of winning chances |
| --- | --- | --- |
| ?! | inaccuracy | 10 % or more |
| ? | mistake | 20 % or more |
| ?? | blunder | 30 % or more |

The winning chances are not everything: a move that allows a forced mate gets at least a
"?", a mate in up to three moves a "??", even if the position was lost before.

### Explanations as in Fritz

With every marked move mbChess writes a **coloured explanation** into the game, for example:

> **Blunder:** White loses a knight: 4…Qg5 5.Bxf7+ Kd8 6.O-O Qxe5. Better was 4.Nxd4 (+1.15).

The explanation says what the move does:

- **mate allowed** or **mate missed**, with the mating line,
- **loss of material** (pawn, piece, exchange, rook, queen) with the engine's refutation, or
  the material the better move **would have won**,
- otherwise the **position afterwards** ("clear advantage for Black (−1.45)"),
- and the **better move** with its evaluation.

On the board two **arrows** show the better move (green) and the reply the mistake allows
(red). The better move is added with the engine's continuation as a **variation** (can be
switched off); the end of the variation carries the assessment (=, ⩲, ±, +−).
**Mark strong only-moves with "!"** marks moves that alone keep the advantage or the balance
("Strong move: the only move that keeps the advantage. Second best was …"). For this the
engine calculates two lines; engines without MultiPV (Fruit, Toga …) give no "!". Without
**Explain the mistakes** mbChess only writes "Better was …".

In the move list the marks and explanations are coloured: **??** red, **?** orange, **?!**
ochre, **!** green, the summary at the start of the game blue ("Analysis by Stockfish,
2 seconds per move. White: 2 ?!, 1 ?, 0 ??, accuracy 84.3 %. …"). The colours follow the dark
design. The explanations are kept as PGN comments when you save, readable in other programs
too; mbChess recognises them when the file is loaded again.

Positions in the Syzygy tablebases are judged exactly, for example "Win thrown away
(tablebase)." **Remove earlier marks** first deletes the marks and explanations of an older
analysis; your own comments stay. A new analysis always replaces the explanations of the old
one.

### Analysis report

After the analysis the **analysis report** opens: at the top for each side the number of
inaccuracies, mistakes and blunders, the average loss in centipawns and the **accuracy** in
percent, below all marked moves with their explanation in colour. **Show** filters by "Only
mistakes and blunders", "Only White" or "Only Black". A click on a move shows it on the main
board, **Replay** opens the alternative on a board of its own. The report may stay open while
you go through the game.

### Replaying alternatives on a separate board

**Engines → Replay alternative on a separate board…** (Ctrl+Shift+R), **Replay** in the
analysis report or **Replay on a separate board…** in the context menu of the move list opens
a window with a **virtual board** of its own. It starts in the position before the move and
shows the alternative, e.g. "Alternative to 4.Nxe5??: 4.Nxd4", with the move played next to
it for comparison. Step through the alternative with the arrow buttons or the arrow keys
(Home, End); a click on a move goes there. You can also try **moves of your own** on the
board; they are entered as variations on this board only. **Engine judges the position** lets
the analysis engine judge every position and shows its best line. **Start again** takes your
own moves back. The game in the main window stays as it is. During a running game no engine
helps on this board.

Save the game (File → Save) to keep the analysis. The analysis is locked during a running
game.

## Opening tree

**View → Opening tree** shows next to the engine panel which moves were played in the position
on the board in your game databases: how often, with which result (a bar White / draw /
Black), with which average rating and when last. A click on a move plays it on the board.
Choose the source at the top:

- **Open game database**: the PGN file open in the game list,
- **All databases in the folder Chessbooks**,
- **Choose a PGN file…**: a file of your own.

The tree is built in the background (with a progress display for large files) and holds the
first 40 moves of every game. In positions of the Syzygy tablebases it shows the exact result
of every move instead (wins, draw, loses, with DTZ). During a game and in Chess960 the tree
stays empty.

## Reading evaluations

Evaluations are from White's point of view, in pawn units: +1.00 means White is about a pawn
better; −0.50 means Black is slightly better. "#3" means mate in three moves for White, "#−3"
for Black.

| Number | Meaning |
| --- | --- |
| 0.00 to ±0.30 | equal (=) |
| ±0.30 to ±0.70 | slight advantage (⩲ / ⩱) |
| ±0.70 to ±2.00 | clear advantage (± / ∓) |
| over ±2.00 | usually winning (+− / −+) |

# Setting up a position

**Game → Set up position** (Ctrl+E) opens the board editor with an empty board.

![The board editor](images/editor.png)

- **Place pieces**: drag a piece from the bar at the top (Black) or bottom (White) onto the
  board, or click the piece and then click as many squares as you like.
- **Move**: drag pieces on the board; hold Ctrl to copy.
- **Remove**: drag the piece off the board or right-click it.
- **Clear board** and **Initial position** reset the board, **Current position** brings the
  position of the running game into the editor.

On the right you set who is to move (White, Black or "Decided by the program": the side in
check, otherwise White), the castling rights, the en passant square and the move number. In
the FEN line at the bottom you can also type or paste a FEN and apply it with Enter. **Load
position…** and **Save position…** read and write `.fen` files.

mbChess checks the position all the time (kings, pawns on the back ranks, check of the side not
to move) and shows the result below the FEN. **Apply** puts the position into the main window
as an analysis board; "New game" then offers **Play from the position on the board**.

# Mate search

**Training → Mate search…** (Ctrl+M, toolbar) looks for a mate in the position on the board.
Unlike the puzzles in "Find the mate" it works with any position, for example one you set up
with the board editor.

![The mate search found a mate in 2](images/mate.png)

| Setting | Meaning |
| --- | --- |
| **Engine** | Stockfish by default, which has its own mate search |
| **Mate in at most** | the number of moves |
| **Time limit** | how long the search may take at most |
| **Look for other solutions too (duals)** | checks whether other moves mate as well (slower, only engines with MultiPV) |

**Start search** begins the search. mbChess shows the solution, whether there is a shorter
mate and whether other solutions exist. **Insert as variation** adds the solution to the game;
step through it with the right arrow key.

# Engines

## Included engines

| Engine | Strength | Notes |
| --- | --- | --- |
| Stockfish | one of the strongest engines | neural network, mate search, Syzygy |
| Stockfish (dev) | usually a little stronger than Stockfish 19 | the current development version of Stockfish (source date see "Manage engines", e.g. "Stockfish dev-20261130-96b1f64"), less tested than the release |
| Arasan | very strong | Syzygy, own book |
| Viridithas | very strong | neural network, Syzygy |
| Texel | very strong | neural network, Syzygy and Gaviota, adjustable strength |
| Patricia | strong, very aggressive | neural network, Syzygy, adjustable strength |
| Toga II, Fruit | medium to strong | classic, PolyGlot book |
| Glaurung | medium to strong | classic |
| Rodent IV | strong | classic, 38 personalities (Tal, Petrosian, Morphy ...), adjustable strength |
| GNU Chess | medium | version 6.3.0, own book |
| Phalanx | medium | classic, XBoard protocol, own book |
| Sjeng | medium | classic, XBoard protocol, also plays chess variants |
| Tarrasch Toy Engine | weak | small and simple, good for beginners |

Crafty is not included because its licence forbids redistribution. If you build mbChess
yourself, Crafty is in the build folder under `bin/engines/crafty` (the program `crafty` or
`crafty.exe`, the build without AVX2 `crafty-compat` and the opening book `book.bin`). Copy this whole `crafty` folder into the `engines`
folder next to the program (on Windows e.g. to `C:\mbChess\engines\crafty`) and restart mbChess.
Crafty then appears in the engine list. It does not speak UCI but the older XBoard protocol;
mbChess recognises it by its file name, which therefore has to start with "crafty". The installer
leaves this folder alone when it updates mbChess.

**Older processors:** On Windows and Linux (x86-64) the included engines come in two builds:
a fast one for processors with AVX2 (Intel and AMD since about 2015) and one for older
processors without AVX2 (file name with "-compat", e.g. `stockfish-compat.exe`). mbChess checks
the processor when it starts an engine and takes the right one; the engine list shows each
engine only once. On old processors the build without AVX2 is somewhat slower, on newer ones
nothing changes. The exception is Viridithas: it only exists with AVX2, so mbChess hides it on
older processors.

**If an engine crashes:** mbChess names the reason (error code) and the last lines the engine
wrote in the message. "The processor does not know an instruction of the engine" (Windows:
code 0xC000001D) means that the engine was built for a newer processor, e.g. an engine with AVX2
you added yourself on an older computer.

## Managing engines

**Engines → Manage engines** shows all engines. Engines in the folder `engines` next to the
program are always in the list.

![Managing engines](images/engines.png)

- **Add…** adds another UCI engine (choose the program file).
- **Remove** takes it off the list; the file stays where it is.
- **Name** changes the name shown.
- **Engine options** shows all options the engine reports. Changed options are shown in bold
  and are sent to the engine at every start. **Restore defaults** resets them.

Strength, cores, hash and opening books are set in the "New game" dialog.

# Opening books and chessbooks

In the "New game" dialog you decide where the engine takes its opening moves from.

- **Engine plays from the opening book**: a book in PolyGlot format (`.bin`), up to a move
  number you choose. A book of about 79,000 positions is built in: the named openings of
  Lichess, about 167,000 tournament games of players rated 2300 and more (Lichess broadcasts
  2022 to 2026) and the repertoires "Modern Vienna Game", "Nimzowitsch Sicilian" and "Fort Knox
  Variation" by Michael Bergmann. Put more books into the folder `Openings` next to the program.
- **Engine also plays from game databases (chessbooks)**: mbChess reads a PGN database (or all
  of them in the folder `Chessbooks`) and plays moves that scored well in these games, much like
  Crafty does with its books.
- **Let the engine use its own book**: Fruit, Toga, GNU Chess and Arasan have their own books.

When the engine plays a book move, "Book move: …" is shown in the engine window.

## ChessBase books

mbChess reads opening books from ChessBase and Fritz (`.ctg` with `.ctb` and `.cto` next to it)
directly: put all three files into the folder `Openings` or choose the `.ctg` in the "New game"
dialog; the list then says "Name (ChessBase)". The engine picks moves by their results in the
book and by their marks: main moves and moves marked ! or !! come more often, moves marked red
("don't play") or ?, ?? or ?! never. The engine window shows how many games the book knows for
the move and how many percent it scored. **Training → Openings → Opening book** also trains with
a ChessBase book, there with the main moves only.

**File → ChessBase → Convert a ChessBase book (.ctg) to PolyGlot…** writes the book as a
PolyGlot book (`.bin`) up to the 40th half move, for example for engines that use their own
PolyGlot book. Big books take about a minute and give files of around 50 MB.

ChessBase databases (`.cbh`) in the folder `Chessbooks` or in the "New game" dialog serve as a
chessbook just like PGN files; they are converted into a PGN copy the first time.

# Endgame tablebases

Syzygy endgame tablebases hold the perfect result of every position with few pieces. Engines
that can read them (Stockfish, Arasan, Viridithas, Texel, Patricia, Crafty) play such endgames
without a flaw.

![Downloading endgame tablebases](images/tablebases.png)

**Engines → Endgame tablebases** shows how many tables are there and downloads the
tables with 3, 4 and 5 pieces: results only (WDL, about 378 MB) or also the distance to the next
pawn move or capture (WDL + DTZ, about 939 MB, recommended). A cancelled download can be
continued later. The folder is `Syzygy` next to the program and can be changed.

**Gaviota tables** (files `*.gtb.cp4`) also hold the number of moves to mate. Put them into the
folder `Gaviota` next to the program or choose another folder in the same dialog; mbChess does
not download them itself (3–5 pieces, about 6.5 GB). Texel uses them when playing, and in the
analysis (no engine opponent, no clock) mbChess shows the result of positions with up to 5
pieces in the status line, for example "Tablebase: White mates in 9 moves." During a game this
hint is not shown.

**Syzygy tables in mbChess itself:** when the Syzygy files are in the chosen folder, mbChess
uses them without an engine too. In the analysis the status line shows the exact result of
positions with few pieces, for example "White wins (DTZ 12)"; the opening tree shows every move
with its result, and **Analyse game** judges such positions exactly.

# Engine benchmark

**File → Benchmarks → Engine benchmark** lets the selected engines play a round-robin
tournament: every engine against every other one, with the same openings for both colours and
equal conditions.

![Setting up the benchmark](images/benchmark.png)

| Setting | Meaning |
| --- | --- |
| **Participants** | the engines (at least two) |
| **Time per game** | for example 5 min + 3 s per move |
| **Games per pairing** | with an even number every opening is played with both colours |
| **Threads**, **Hash** | the same for all; one thread is the fairest comparison |
| **Limit playing strength** | all engines at the same Elo |
| **Endgame tablebases** | off by default, because they help only some engines |
| **Follow the games on the board** | the board shows the running game with clocks and evaluation |

Before the start mbChess shows the expected duration. The progress is in the status bar;
cancel with the button next to it or with **File → Benchmarks → Cancel benchmark**. If a game
is running and you want to follow the benchmark on the board, mbChess asks first, because the
game is ended then.

While the benchmark runs, the board and the engines belong to it: New game, opening games,
Set up position, Paste FEN, Mate search, taking the position from the DGT board and Manage
engines are greyed out until it is finished or cancelled.

**File → Benchmarks → Show results** shows the table (the winner is highlighted) and all games
with their duration; the games can be saved as PGN. A tournament with a name, crosstable,
its own PGN file and Chess960 is offered by **Play → Engine tournament** (chapter "The Play
menu").

# DGT board

mbChess plays with electronic boards from DGT connected via USB or Bluetooth Classic. The
boards appear in the system as a serial port (Windows "COMx", Linux `ttyACM0` or `rfcomm0`).
Bluetooth boards have to be paired in the system first. The DGT Pegasus (Bluetooth LE only) is
not supported.

## Setting up

**Board → DGT board settings…** looks for a board at once when it opens and shows on which port
it answers, with name, version and the position on the board.

![DGT board settings](images/dgt.png)

- **Port**: "Automatic (the first board found)" or a particular port. **Re-scan** looks again.
- **Look for it on the other ports**: if the board is not on the chosen port, the others are
  checked.
- **Find and use the board by itself**: at program start and whenever the board is plugged in
  or switched on.
- **Orientation**: "Detect from the initial position" (set up the initial position, mbChess
  sees which way round the board lies) or fixed.

## Playing

**Board → Use the DGT board** (Ctrl+D, toolbar) switches the board on and off. The check mark and
the icon show a connected board; if none was found, a click searches again, and mbChess connects
anyway as soon as the board is plugged in or switched on. Make your moves
on the board: as soon as the board is still for a moment and exactly one legal move fits, it
is played. The status bar shows the engine's move ("DGT: please play Nf6 on the board"); make
it on the board. "✓ matches the game" confirms that board and game agree; otherwise it says on
how many squares they differ.

**Board → Take the position from the DGT board…** opens the board editor with the pieces
standing on the board.

If the board is switched off or unplugged, mbChess says so and connects again as soon as it
answers.

In online games (menu **Online**) you play your moves on the DGT board too; the status bar shows
your opponent's move as it shows an engine's.

During an engine benchmark and an engine-against-engine game the board pauses: moves on it are
ignored and the status bar shows "DGT: paused …". Afterwards it works again by itself.

# Boards, pieces, sounds and language

## Board and pieces

In the **Board** menu, **Board style** and **Pieces** offer many themes: the grey mbChess
board with pieces on wooden discs, the wooden board "mbChess (classic)", the boards and pieces
of AmiChess and more than 170 boards and about 50 piece sets from Lucas Chess. **Show
coordinates** shows the letters and numbers at the edge. Put your own themes into the folder
`themes` next to the program.

## Blindfold chess

**Board → Blindfold chess (hide the pieces)** (Ctrl+B) shows only the empty board, without
target dots or check marking. The moves are announced (announcements switch on), and you type
your moves into the input field below the notation, such as `Nf3`, `e4` or `g1f3`; clicking
the squares works too. The notation stays visible; to play fully blind, close the window
Notation in the **View** menu. There is no voice input. At the next start the pieces are shown
again.

## Sounds and announcements

**Board → Move sounds** and **Board → Announce moves** switch sounds and announcements on and
off, as do the two icons in the toolbar. **Board → Voice** chooses the voice: automatic by
program language, German (Thorsten), English (LibriTTS), English (AmiChess original) or a voice
you recorded yourself. Record your own voice word by word with the program **mbChess voice
recorder**.

## Window theme and language

**View → Window theme** chooses between "System" and "Dark design". In the dark design
check boxes and radio buttons have a light border, and the bars between the window panes carry a
dotted grip that turns blue under the mouse. The **Language** menu
switches between English and German, including the piece letters in the notation (K Q R B N or
K D T L S).

# Keyboard shortcuts

| Key | Command |
| --- | --- |
| Ctrl+N | Play → New game |
| Ctrl+Shift+P | File → Players and business card |
| Ctrl+Shift+L | File → Ranking list of the players |
| Ctrl+Shift+S | Training → Chess school |
| Ctrl+O | Open game (PGN, ChessBase) |
| Ctrl+S | Save game as PGN |
| Ctrl+Q | Quit |
| Ctrl+PgUp / Ctrl+PgDn | Previous / next game of the database |
| Ctrl+Z | Take back move |
| Space | Move now! |
| Ctrl+E | Set up position |
| Ctrl+M | Training → Mate search |
| Alt+F2 | Engine analysis on/off |
| Ctrl+Shift+A | Engines → Analyse game |
| Ctrl+Shift+R | Replay alternative on a separate board |
| Ctrl+R | Flip board |
| Ctrl+B | Blindfold chess on/off |
| Ctrl+Shift+C | Copy diagram as picture |
| Del (in the game list) | Delete the selected games |
| Ctrl+D | Use the DGT board on/off |
| Home / ← / → / End | go to the start / back / forward / to the end |
| F1 | this manual |

In the menus one letter of each entry is underlined; Alt and that letter opens the menu (for
example Alt+P for "Play", Alt+T for "Training").

# Files and folders

Next to the program (on Windows usually `C:\mbChess`) are these folders:

| Folder | Contents |
| --- | --- |
| `engines` | the engines, one per subfolder; put new engines here |
| `Openings` | opening books in PolyGlot format (`*.bin`) and from ChessBase (`*.ctg`) |
| `Chessbooks` | game databases (`*.pgn`, ChessBase `*.cbh`) for the chessbooks |
| `Syzygy` | endgame tablebases (Syzygy) |
| `Gaviota` | endgame tablebases (Gaviota) |
| `Training` | your own mate and tactics puzzles, Lichess CSV files |
| `Training/Repertoire` | your own opening repertoires (`*.pgn`) |
| `Tournaments` | the games of the engine tournaments (`*.pgn`) |
| `themes` | your own boards and piece sets |
| `Handbuch` / `Manual` | this manual (CHM on Windows, PDF) |

mbChess stores its settings in the registry on Windows
(`HKEY_CURRENT_USER\Software\mbChess`), in `~/.config/mbChess/mbChess.conf` on Linux and in
`~/Library/Preferences/com.mbchess.mbChess.plist` on macOS. Your rating, training progress,
best times and records are kept there too.

The players' photos and the matches and tournaments (one `.json` file with the pairings and one
`.pgn` file with the games each) are kept in the program data: `%APPDATA%\mbChess\mbChess` on
Windows, `~/.local/share/mbChess/mbChess` on Linux, `~/Library/Application Support/mbChess/mbChess`
on macOS (subfolders `players` and `events`). The subfolder `club` holds the data of the club
server (`store.json`) and the daily backups (`backups`).

# Troubleshooting

**The club server is not found.** All computers have to be in the same network and use the same
club name and password. Some routers (guest WLAN) and firewalls block the search in the network:
allow mbChess the ports 16018 and 16019, or enter the server's address on the clients (**File →
Club server and sync**).

**The engine does not start.** Check in **Engines → Manage engines** whether the engine
answers. An engine has to speak the UCI protocol; engines that only speak XBoard are not
supported.

**No connection to FICS.** mbChess needs an outgoing connection to `freechess.org`, port 5000.
Some company and school networks block this port; then only another network helps. A firewall
on the computer must let mbChess into the internet.

**Lichess does not accept the token** (or says it "lacks a right" for tournaments and friends).
The token needs the rights "Play games with the board API", "Create, accept, decline challenges",
"Create, update, and join tournaments" and "Read followed players". Create a new one with **Create a token on lichess.org...**
in the login window.

**The other mbChess does not find my game.** In the WLAN both computers must be in the same
network; some guest WLANs keep the devices apart. Then type address and port by hand. Over the
internet the router of the one who offers the game needs port forwarding (TCP 16016), and the
firewall must allow incoming connections for mbChess. "The join code is wrong": take the code
from the Online panel of the one who offers the game; it changes each time a game is offered.

**The camera window stays black.** Your opponent has to switch their camera on themselves, and
needs mbChess 0.1.40 or newer. "No camera found": is the webcam connected and not used by another
program (video conference)? On Windows **Settings → Privacy → Camera** must allow desktop apps to
use the camera, on macOS **System Settings → Privacy → Camera** must allow mbChess. On Linux your user must be
allowed to use the webcam (usually group `video`); under WSL Linux usually sees no webcam at
all.

**I cannot move.** During a game moves are made only at the end (End key). If the engine is
to move, wait or press Space. While you follow a benchmark your own moves are locked. While the
tutor checks your move, wait a moment for its verdict.

**My move is not accepted in a training task.** That is on purpose: mbChess refuses wrong
moves and says why in the training window. Try another move or click **Hint**.

**An opponent in the Play menu is greyed out.** The engine that plays it is missing (the
tooltip names it). Install the included engines or add the engine in the engine list.

**The tutor never speaks up.** Is **Play → Tutor helps** checked? It only helps in games
against the computer, not with human against human, in training tasks or in rated games. Set
**Tutor speaks up at** to "Inaccuracies" if it should help more often.

**mbChess says the test version has expired.** Test versions run for six weeks. Install the
current version from the download page; your settings are kept.

**The DGT board is not found.** Is it connected and switched on? A Bluetooth board must be
paired. mbChess cannot check a port that another program (for example DGT LiveChess) uses;
close the other program.

**There are no sounds.** Check **Board → Move sounds**. Builds without Qt Multimedia are
silent.

**The window is in a mess.** **View → Reset window layout**. If the training window has gone,
bring it back from the **View** menu.

# Licence and thanks

mbChess © Michael Bergmann 2026, free software under the GNU General Public License, version 3
or later. The licence text is in the file `LICENSE.txt` in the program folder.

mbChess uses Qt (The Qt Company, LGPL) and material of many free projects: the "cburnett"
pieces by Colin M.L. Burnett, boards and pieces from AmiChess and Lucas Chess, the voice
"Thorsten" by Thorsten Müller, the voice "LibriTTS", the opening names and the mate and tactics
puzzles of lichess.org (puzzle database under CC0) and the engines Stockfish, Arasan, Fruit,
Toga II, Glaurung, GNU Chess, Viridithas, Texel, Patricia, Rodent IV, Phalanx, Sjeng and the Tarrasch Toy Engine with their
authors, as well as the Gaviota probing code by Miguel A. Ballicora. Many ideas for the Play and
Training menus come from Lucas Chess by Lucas Monge. The full list is in the file `CREDITS.md`
of the source code.

Many thanks to DGT for the description of the board protocol, and to all beta testers.
