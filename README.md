# Codex Naturalis v3.5.0

An LO02 console project for one player against Tybor or 2–4 local/AI players sharing a keyboard.
The game uses C++17 and the standard library with no third-party dependencies.
Only the executable probes the terminal for optional UTF-8 and color support.
The Qt GUI, LAN implementation and assets are archived under Git tag `v2.0`.

## First minute in v3.5.0

Type `howto` for the rules and an example turn, `help` for commands or
`rules` at the main menu for settings. To try a repeatable solo opening,
run `codex_naturalis --style ascii --seed 1 --no-save` from your build
directory (prefix the executable with `./` on macOS or Linux).

1. Enter `easy`, then `A` for your name. Press Enter for the default color.
2. Choose `b` for the starter and `1` for your secret goal.
3. Type `hint`. The first move earns 1 point. Its rating of 5.2 ranks the move.
4. Try `l 74 f`. You need two more Insect symbols. Try `l 74 b` for four legal spots.
5. Enter `p #2`. The back covers a Fungi symbol and adds a permanent Insect.
6. Draw with `3`. Watch Tybor take one card from each column, then type `progress`.

On the board, brackets mark card color. Only actual symbols count as resources.
Conditional bonuses score once on placement. In Forest Chronicles, `1S`, `2S`
and `3S` give the indicated points per complete set shown on the card.

## Changes in v3.4.1

Use `hint` during setup, placement or drawing. On the final draw against Tybor,
the hint shows a conservative opponent score range based on public information.
Restoring a draw shows the full turn after handoff. The board uses C for covered
corners and Q, K, M for visible objects. Badges show scoring rules at placement,
not a running total. Finished replay frames show every board.

See [development history](progress.md) for benchmark results and compatibility.
Use `--no-save` for practice with in-memory saves and achievements.

## Changes in v3.4.0

Hint and Heuristic AI now optimize the exact final score on the last placement.
Earlier choices use public market demand, durable resources and distinct legal sites.
The save format remains v2. See [Algorithm notes](ALGORITHMS.md) for proofs,
complexity, benchmark methodology and results.

## Changes in v3.3.1

- Undo at a human prompt includes the following AI and Tybor responses. Redo replays
  those recorded commands. A rejected action leaves the redo history intact.
  Within a session, undo and redo also preserve intermediate stops inside an AI
  response. These navigation stops are transient. Loading resumes recorded AI
  responses from the saved cursor. Use replay to inspect individual commands.
- Saves still use v2. The catalog, fingerprint and shuffle are unchanged. Random AI
  indexes its seeded stream by the seat's choices in the current history. Old commands
  remain authoritative, including in saves made partway through an AI response.
- With multiple humans, confirm the active player before viewing private information
  after a load or a change of player. Replay shows public actions and boards.
  The handoff prompt cannot protect terminal scrollback or the save file.
- Player controllers receive a public market snapshot. Return a built-in starter,
  objective, placement, draw or rest command. Custom commands cannot run as AI actions.
- Only human seats contribute to the shared achievement profile. All seats still
  count toward standings. Existing cumulative profile data is preserved.
- Validation tracks the actual starting inventory, including partial fixed decks,
  and checks setup, overlap order, board connectivity and final standings.

## Build and run

Use CMake 3.20 or newer and a C++17 compiler. These examples use Ninja.

```sh
cmake -S . -B /tmp/codex-build -G Ninja
cmake --build /tmp/codex-build
/tmp/codex-build/codex_naturalis --style ascii --seed 1
ctest --test-dir /tmp/codex-build --output-on-failure
```

With `BUILD_TESTING` enabled, CTest runs 14 groups (`cards`, `board`, `objectives`, `market`,
`game_flow`, `tybor_ai`, `console`, `achievements`, `expansions`, `session`, `saves`,
`builder_validator`, `ai_controllers`, `stress_fuzz`). Run `codex_tests` with one group name or no arguments for all 14.

On Intel macOS with AppleClang 16, an ordinary multi-file sanitizer link can
attach the wrong UBSan function type marker to a test callback. For example,
`bag_operations` has the expected marker in its object file but inherits the
marker of `test::cases` in the executable. Full LTO preserves the marker and
keeps the indirect-call check enabled. To reproduce the sanitizer build, use
a separate Debug directory and pass
`-DCMAKE_CXX_FLAGS="-flto -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"`
to CMake.

- `--help` or `-h` prints usage. Options can appear in any order.
- `--profile PATH` selects an achievement file. `--no-save` takes precedence and keeps
  achievements and match saves in memory for this session. All human seats share one profile.
  The default file is `achievements.txt` in the following directory.
  - Windows uses `%APPDATA%\CodexNaturalis`.
  - macOS uses `~/Library/Application Support/CodexNaturalis`.
  - Other systems use `$XDG_DATA_HOME/codex-naturalis` or `~/.local/share/codex-naturalis`.
- `--saves-dir DIR` selects the match directory (default `saves` beside the profile).
- `--target-score N`, `--no-final-draw` and `--expansion standard|chronicles` set initial rules.
- `--benchmark N` runs `N` deterministic rotated-seat 3-player AI matches (`Heuristic`, `Greedy`, `Random`) and prints a summary table. Use a multiple of three and an explicit `--seed` for balanced comparisons. All three rotations now share one seed.
- `--seed` accepts 0 through 4294967295. Each new game increments the seed.
- `--style color|unicode|ascii` overrides terminal detection. Otherwise `TERM=dumb` selects ASCII,
  a nonempty `NO_COLOR` selects plain Unicode, and supported interactive terminals use color.

## Play

Enter `1` or `tybor` to choose difficulty, use `easy`, `standard` or `hard` directly,
or enter `2`–`4` for local or mixed human/AI multiplayer. Choose a name and a pawn color
(in 2–4 player setup, enter `ai random|greedy|heuristic [name]` to assign a standard-rules AI seat).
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
| `boards` / `hand` / `goals` or `progress` | Show public boards, your hand, or live objective progress and projected total with mini ASCII diagrams. |
| `hint` | Recommend a starter face or objective, or rank the top three placements or draws. |
| `show` or `redraw` | Refresh your turn. |
| `style color`, `style unicode`, `style ascii` | Change rendering. |
| `help` or `?`, `menu`, `q` or `quit` | Show commands, return to the menu or quit. |

## LO02 design and extensions

- **Expansions** — `src/expansions/` registers and chains factory decorators via `ExpansionRegistry`
  for *Forest Chronicles*, adding symbol-set bonuses and diamond objectives.
- **Sessions** — `src/session/` records commands and a cursor for undo, redo, v2 saves (with catalog
  version and 64-bit FNV-1a catalog fingerprint validation), optional AI seats, read-only replay,
  and `SessionObserver` synchronization hooks.
- **Standard-rules AI** — `src/ai/` separates seat control (`PlayerController`: `RandomAI`, `GreedyAI`,
  `HeuristicAI`) behind an information-hiding `PlayerView` and shared `MoveAnalyzer`, alongside
  `GameBuilder` and `GameStateValidator` in `src/core/`.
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
(default `Projet/Codex-Naturalis-V3.5.0`). It does not create the ZIP archive.
