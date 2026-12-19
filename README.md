# Codex Naturalis v3.2.1

An LO02 console project for one player against Tybor or 2–4 players sharing a keyboard.
The game uses C++17 and the standard library with no third-party dependencies.
Only the executable probes the terminal for optional UTF-8 and color support.
The Qt GUI, LAN implementation and assets are archived under Git tag `v2.0`.

## Build and run

Use CMake 3.20 or newer and a C++17 compiler. These examples use Ninja.

```sh
cmake -S . -B /tmp/codex-build -G Ninja
cmake --build /tmp/codex-build
/tmp/codex-build/codex_naturalis --style ascii --seed 1
ctest --test-dir /tmp/codex-build --output-on-failure
```

With `BUILD_TESTING` enabled, CTest runs 11 groups (`cards`, `board`, `objectives`, `market`,
`game_flow`, `tybor_ai`, `console`, `achievements`, `expansions`, `session`, `saves`). Run `codex_tests` with one group name or no arguments for all 11.

- `--help` or `-h` prints usage. Options can appear in any order.
- `--profile PATH` selects an achievement file. `--no-save` takes precedence and keeps
  achievements and match saves in memory for this session. All human seats share one profile.
  The default file is `achievements.txt` in the following directory.
  - Windows uses `%APPDATA%\CodexNaturalis`.
  - macOS uses `~/Library/Application Support/CodexNaturalis`.
  - Other systems use `$XDG_DATA_HOME/codex-naturalis` or `~/.local/share/codex-naturalis`.
- `--saves-dir DIR` selects the match directory (default `saves` beside the profile).
- `--target-score N`, `--no-final-draw` and `--expansion standard|chronicles` set initial rules.
- `--seed` accepts 0 through 4294967295. Each new game increments the seed.
- `--style color|unicode|ascii` overrides terminal detection. Otherwise `TERM=dumb` selects ASCII,
  a nonempty `NO_COLOR` selects plain Unicode, and supported interactive terminals use color.

## Play

Enter `1` or `tybor` to choose difficulty, use `easy`, `standard` or `hard` directly,
or enter `2`–`4` for local multiplayer. Choose a name and a pawn color.
During name entry, `q` is a valid name and `/cancel` or `/quit` returns to the menu.
Press Enter at a handoff only when the next player is ready. Terminal scrollback can retain private information.

At the menu, use `rules` to inspect defaults. Set them for subsequent games with
`rules target N` (positive integer), `rules final-draw on|off` or `rules expansion standard|chronicles`.
Solo undo automatically rolls back Tybor's response without a vote. Local multiplayer
requires unanimous consent before setup. Saved matches retain that decision and their rules.

Choose a Starter side before seeing your hand and choosing a secret objective.
Following the reference `data.json`, the Starter Front has permanent center symbols
and the Back has four kingdom corners. The compiled card table needs no external data file.

| Command | Action |
| --- | --- |
| `l ID f` or `l ID b` | Preview a hand card by numeric ID and side. |
| `p #1` or `p 1` | Use spot 1 from the latest preview this turn. |
| `p ID f X Y` | Place directly. Use `b` for the back. Positive x goes right and positive y goes down. |
| `undo` / `redo` | Step backward or forward through play. |
| `save [name]` / `load [name]` / `saves` / `delete <name>` | Save, resume, list or delete matches. The default slot is `quicksave`. |
| `replay [name]` | Inspect a save or the current match (also available after a match ends). Use `n`, `p`, `g N`, `log` and `q` to return. |
| `rest` | End the turn when no placement is legal. |
| `1`–`6` at the draw prompt | Take a visible card or draw from a deck (`boards`, `hand`, `goals`, `show` also work here). |
| `ach` or `achievements` | Show progress toward 37 achievements. Hidden entries appear after unlocking. |
| `boards` / `hand` / `goals` | Show public boards, your hand, or objectives with mini ASCII pattern diagrams. |
| `show` or `redraw` | Refresh your turn. |
| `style color`, `style unicode`, `style ascii` | Change rendering. |
| `help` or `?`, `menu`, `q` or `quit` | Show commands, return to the menu or quit. |

## LO02 design and extensions

- **Expansions** — `src/expansions/` decorates the standard factories for *Forest Chronicles*,
  adding symbol-set bonuses and diamond objectives.
- **Sessions** — `src/session/` records commands and a cursor for undo, redo, saves and read-only replay.
- **Achievements** — `src/achievements/` observes `Game::events()` by polling. A Factory Method
  builds the iterable catalog. Each achievement uses a Template Method with Strategy and
  Composite rules. Profile snapshots (Memento) keep serialization independent of the
  console's file and memory repositories.
- **Encapsulation and iteration** — `Game` enforces setup, turn and end phases.
  `Board` provides a const iterator and previews. The console reads typed `GameEvent`
  records to reconstruct overlap order and explain rival moves.
- **Inheritance and ownership** — catalogs own polymorphic cards and objectives with
  `std::unique_ptr`. The standard factories build 40 Resource, 40 Gold, 6 Starter and 16 Objective cards.
- **Factory and Strategy** — for Ludikbazar, extend the standard catalogs in custom
  `CardFactory` and `ObjectiveFactory` implementations and pass them to the configurable
  `Game` constructor. For *cartes esprits*, implement scoring effects as `BonusStrategy`
  subclasses. Effects that change turn order also need explicit transitions in `Game`.
  For a new AI, implement `RivalStrategy` and inject it with a single human player.
  Add deterministic tests with a fixed `DeckOrder` for each extension.

## Course export

```sh
python3 tools/export_course_zip.py --dry-run
python3 tools/export_course_zip.py
python3 tools/export_course_zip.py --output /tmp/codex-course
```

The Python helper validates the source tree and stages files in a new or empty directory
(default `Projet/Codex-Naturalis-V3.2.1`). It does not create the ZIP archive.
