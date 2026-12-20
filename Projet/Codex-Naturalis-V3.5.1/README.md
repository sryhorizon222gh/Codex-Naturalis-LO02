**English** · [简体中文](README.zh-CN.md) · [Français](README.fr.md)

# Codex Naturalis

`LO02` · `C++17` · `CMake 3.20+` · `v3.5.1`

A strategy card game for the LO02 course. Play solo against Tybor or share a keyboard with 2–4 human or AI players. The console uses English.

[Download v3.5.1](https://github.com/sryhorizon222gh/Codex-Naturalis-LO02/releases/tag/v3.5.1) · [Algorithms](ALGORITHMS.md) · [Development history](progress.md)

## Quick start

Use a C++17 compiler and CMake 3.20+. Run the following commands from the project root. Ninja is optional.

```sh
cmake -S . -B build
cmake --build build --config Release
./build/codex_naturalis --style ascii --seed 1 --no-save
```

On Windows, run `build\codex_naturalis.exe` or `build\Release\codex_naturalis.exe` with Visual Studio. With `--no-save`, saves and achievements stay in memory until exit.

> **First game?** Type `howto` for the rules, `help` for commands or `rules` at the main menu for settings.

### Your first turn · seed 1

1. Enter `easy`, then `A` as your name. Press Enter for the default pawn color.
2. Choose `b` for the starter and `1` for your secret objective.
3. Type `hint`. The first suggestion earns 1 point. Its rating of 5.2 ranks the move.
4. Try `l 74 f`. You need two more Insect symbols. Use `l 74 b` to see four legal spots for the back.
5. Spot 2 shows `-1 Fungi +1 Insect`. Enter `p #2` to play there.
6. Draw with `3`. Watch Tybor take one card per column, then type `progress`.

## How to play

- **Setup.** Choose a starter side before seeing your hand. The front has permanent center symbols and the back has four kingdom corners. Pick one of two secret objectives.
- **Turn.** Place a card diagonally over at least one corner, then draw if prompted. Every corner you cover must be open (`.` or a symbol). Avoid `x`. Covered symbols disappear. Resource and gold backs give four open corners and one permanent resource for free.
- **Gold.** Check `needs` before placing. Resources are never spent. Score once after placement. `[X]` marks color only. `2C` gives 2 points per corner covered, `1Q/K/M` gives 1 per visible matching object and `1S/2S/3S` gives the indicated points per complete set in Forest Chronicles.
- **Endgame.** At 20 immediate points by default or when both decks run out, finish the round and play one more. Add two public objectives and one secret objective. Highest total wins. Break multiplayer ties by objective points, then share victory if still tied.
- **Tybor.** He checks A then B, taking up to one card per column. He scores the printed value of eligible gold. Otherwise he keeps a 5-point or public-objective gold as a resource, then prefers a resource card over other gold. He has no board or objective points and wins ties.

## Commands

Enter `1` or `tybor` to choose difficulty, or enter `easy`, `standard` or `hard` directly. For 2–4 players, enter the count, then a name and color per player. Use `ai random|greedy|heuristic [name]` for an AI seat. During name entry, `q` is valid and `/cancel` or `/quit` returns to the menu.

`rules target N` · `rules final-draw on|off` · `rules expansion standard|chronicles`

These menu settings apply to future games. Use a positive target. Saves retain their rules and undo permissions.

| Input | Action |
| --- | --- |
| `howto` / `help` / `?` | Rules or command list. |
| `l ID f` / `l ID b` | Preview legal spots, points and net changes in visible symbols by card number (lowercase L). |
| `p #1` / `p 1` | Use spot 1 from the latest preview this turn. |
| `p ID f X Y` | Place directly. Use `b` for the back. X increases rightward, Y downward. |
| `1–6` / `rest` | Choose a draw source, or rest if no placement is legal. |
| `boards` / `hand` / `goals` / `progress` | Public boards, your hand or objective diagrams with projected totals. Also available when drawing. |
| `hint` | Suggest a starter or objective, or rank up to three placements or draws. |
| `undo` / `redo` | Undo or replay a decision and its automatic responses. |
| `save [name]` / `load [name]` / `saves` / `delete <name>` | Save, load, list or delete. Default slot: `quicksave`. |
| `replay [name]` | Inspect a save or current game, even after play. Navigate with `n`, `p`, `g N`, `log`. Exit with `q`. |
| `ach` / `achievements` | View 37 achievements. Hidden entries appear when unlocked. |
| `show` / `redraw` | Refresh the turn, including during the draw. |
| `style color` / `style unicode` / `style ascii` | Change rendering. |
| `menu` / `q` / `quit` | Return to the menu or quit. |

<details>
<summary>Launch options and files</summary>

- `--help` / `-h` lists options in any order. `--seed` accepts 0–4294967295 and increments each game.
- `--target-score N`, `--no-final-draw`, `--expansion standard|chronicles` set initial rules.
- `--style color|unicode|ascii` overrides detection. Otherwise `TERM=dumb` selects ASCII, nonempty `NO_COLOR` selects plain Unicode and compatible interactive terminals use color.
- `--benchmark N` rotates Heuristic, Greedy and Random over N matches. Use a multiple of three and an explicit seed. Each rotation trio shares a seed.
- `--profile PATH` selects the shared human profile. `--no-save` takes precedence. `--saves-dir DIR` replaces the default `saves` folder beside `achievements.txt`.
  - Windows · `%APPDATA%\CodexNaturalis`
  - macOS · `~/Library/Application Support/CodexNaturalis`
  - Linux · `$XDG_DATA_HOME/codex-naturalis` / `~/.local/share/codex-naturalis`

</details>

## LO02 · Architecture

- **Core** · `src/core/` uses `GameBuilder` for setup and `GameStateValidator` to check inventory, phases, overlap order, connectivity and results. `Game` controls turns. `Board` provides previews and const iteration. Catalogs own polymorphic cards via `std::unique_ptr`. The compiled base set contains 40 resource, 40 gold, 6 starter and 16 objective cards.
- **AI** · In `src/ai/`, `PlayerController` strategies RandomAI, GreedyAI and HeuristicAI receive a restricted `PlayerView` with a public market snapshot and return built-in commands. `MoveAnalyzer` ranks moves using market demand, permanent resources and legal sites. The last placement optimizes exact points. The final solo draw estimates Tybor’s score range from public information.
- **History** · `src/session/` stores commands and a cursor in v2 saves, checks the catalog version and 64-bit FNV-1a fingerprint and synchronizes via `SessionObserver`. Solo undo includes Tybor. Multiplayer undo requires unanimous consent before play. Rejected moves preserve redo. Intermediate AI stops last only within a session. Loading resumes recorded actions.
- **Console** · `src/console/` reads `GameEvent` records to reconstruct boards and explain Tybor’s moves. Confirm the next human before revealing private information. Replay shows public actions and boards. Scrollback and saves may expose private data.
- **Achievements** · `src/achievements/` polls `Game::events()`. Factory Method builds the catalog, Template Method combines Strategy and Composite rules, and Memento isolates profile snapshots from storage. Only humans earn achievements. All seats count in the standings.
- **Extensions** · `src/expansions/` uses `ExpansionRegistry` to chain factory decorators. Forest Chronicles adds set bonuses and diamond objectives. For Ludikbazar, supply custom `CardFactory` and `ObjectiveFactory` implementations. Spirit cards could use `BonusStrategy` for scoring. Turn order changes also require `Game` transitions. Inject a solo opponent via `RivalStrategy` and test with a fixed `DeckOrder`.

## Tests and course export

```sh
ctest --test-dir build -C Release --output-on-failure
cmake -S . -B build -DCODEX_EXTENDED_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

With `BUILD_TESTING` enabled, `codex_tests` runs all 14 groups or one named group. Extended tests include 1,000 matches.

On Intel macOS with AppleClang 16, linking can corrupt UBSan function type markers. Use full LTO in a separate Debug build to retain indirect-call checks.

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-flto -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build build-san
ctest --test-dir build-san --output-on-failure
```

### Projet.zip

```sh
python3 tools/export_course_zip.py --dry-run
python3 tools/export_course_zip.py
python3 tools/export_course_zip.py --output /tmp/codex-course
```

The first command validates the files. Choose either export command to copy sources and all three READMEs into a new or empty directory (default `Projet/Codex-Naturalis-V3.5.1`). Create the ZIP separately.

---

The Qt interface, LAN code and assets are archived under tag `v2.0`.
