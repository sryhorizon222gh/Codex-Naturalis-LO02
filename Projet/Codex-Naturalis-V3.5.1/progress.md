# Codex Naturalis development history

## v3.5.1

Changes since v3.5.0, including the multilingual README update in `28281e4`.

- Hide the first-player marker in replay until everyone has chosen a secret
  objective. Invalidate the old placement list whenever a new list is requested,
  including incomplete commands. Show the net change in visible symbols at
  each legal position using the same preview as the rules engine.
- Keep achievements in memory if reading the profile fails. Reject symbolic
  links to match files consistently when loading, saving and deleting.
- Make Ninja optional for quick start, avoid shadowed event names, and skip
  automatic color activation if the Windows SDK lacks the terminal flag.
- The three README files bring the course export to 81 files. No changes to
  the catalog, shuffle, scoring or save format. One save per catalog made by
  the original build was byte-identical after loading, undoing, redoing and
  saving with v3.5.1.

### Validation

On macOS with Apple Clang 16 and CMake 4.5.1, all 14 CTest groups passed
in each configuration.

| Build | Result |
| --- | --- |
| Default generator, no Ninja option | 133/133 tests |
| Clean course export, Release, extended tests | 134/134 tests, including 1,000 additional games |
| Debug, full LTO, AddressSanitizer and UndefinedBehaviorSanitizer | 14/14 groups |

The Release build included `codex_bench` and passed with `-Wall -Wextra
-Wpedantic -Wshadow -Werror`. The seed 1 walkthrough and full console
games with 2, 3 and 4 AI seats passed. For both catalogs the 12-game
benchmark output matched v3.5.0 at seed 1. The export matched all 81 tracked
paths and rejected both a nonempty destination and a test object file.
Clang static analysis reported no diagnostics in the ten changed C++
translation units. Ruff passed for the export script. Windows and Linux
builds were not tested.

### Card data references

The mechanical reference in `src/core/base_cards.inc` is the local
`data.json` from the 2023–2024 Politecnico di Milano Codex Naturalis demo.
The corner layouts of cards 38, 47 and 62 follow the illustrations on pages
6, 5 and 7 respectively of the seven-page course rulebook. The course export
does not include the Java application, JSON file or card images.

## v3.5.0

Changes since v3.4.1 (`efe6d69`).

### Console

- Added `howto` at the main menu and during setup, placement and drawing.
  The guide includes a sample turn. Opening it preserves numbered placement
  previews. New solo games also explain how Tybor drafts cards and wins ties.
- When a gold card lacks resources, the preview lists the missing symbols
  and suggests the command to try its back. The README walks through this
  sequence with seed 1.
- Explained visible symbol groups and how cards can count toward different
  pattern goals. The legend distinguishes card color from resources and
  explains when conditional bonuses score. Forest Chronicles cards now show
  `1S`, `2S` or `3S` for points per complete set.
- Ordinary placement and draw hints use `rating` for AI estimates. Final-round
  hints retain the actual placement gain and Tybor's predicted score range.

### Compatibility

Core rules, AI decisions, shuffle order, catalog data and v2 serialization
are unchanged. Regression tests pin both catalog fingerprints to their
v3.4.1 values, `77a6167250ad6746` for Standard and `701d55c59c7273f2` for
Forest Chronicles. One v2 save per catalog from v3.4.1 remained byte-for-byte
identical after loading, undoing, redoing and saving again.

### Validation

All 14 CTest groups passed in each configuration.

| Build | Tests passed |
| --- | ---: |
| Release with extended tests | 130/130 |
| Debug with ASan and UBSan, full LTO | 129/129 |
| Debug from a clean course export | 129/129 |

The extended run validated 1,000 matches, 500 per catalog. The export check
found 79 files and no forbidden binaries. The exported executable displayed
v3.5.0 and opened `howto`. Clang static analysis reported no diagnostics
across seven translation units.

Validation used Apple Clang 16 on macOS. The sanitizer build kept all checks
enabled. The earlier non-LTO linker issue was not retested. Windows and Linux
were not tested for this release.

## v3.4.1

Changes since v3.4.0 (`cc9d3cf`).

### Decisions and compatibility

- Final draws no longer reward cards that cannot be played. Multiplayer draws
  have equal utility and stable ordering. The last placement still maximizes
  total points, with objective points breaking multiplayer ties.
- Against Tybor, Hint and Heuristic AI reuse his two-column strategy on a
  temporary display without decks. Taking a deck card leaves the display intact.
  Removing a slot from an exhausted row leaves a gap. For an unknown refill,
  the analyzer tests catalog faces of the public back kingdom excluding current
  slots. This conservative set may include already used cards. It gives score
  bounds, not probabilities. Tybor never revisits a column during his turn.
- Prefer a guaranteed win (strictly above Tybor's upper bound), then an
  uncertain outcome, then a certain loss. Preserve a winning display when
  possible. Only the final solo draw pays the extra forecasting cost.
- Kept the v2 save format, catalog fingerprint, shuffle, default final draw,
  Random AI stream and recorded commands. Replayed 80 saves each from v3.3.1
  and v3.4.0, including midpoint undo/redo and round-trip serialization.

### Console

- Setup hints recommend a starter face and a secret objective. Final hints
  show placement gains or Tybor's predicted final score range.
- Load, undo and redo into Draw restore the full turn after any required
  handoff. Normal placement keeps a compact draw screen.
- Announce a reached score target before drawing and announce deck exhaustion
  when the turn ends. Show automated responses once, including the final turn.
- Added conditional scoring badges (2C, 1Q, 1K, 1M), clearer prompts and
  restoration messages, singular wording and all boards on the final replay frame.

### Validation and performance

Release passed 128 extended tests and a clean Debug export passed 127 regular
tests. All 14 groups passed with ASan and UBSan using full LTO on Apple Clang 16.
No sanitizer checks were disabled. The v3.4.0 non-LTO linker caveat remains.

The extended suite covers 1,000 validated matches, 500 final placement oracles
and 10,000 pattern comparisons. New tests cover final draws, hidden refill
order, empty rows, hint output, privacy, recovery, logs and badge styles.
Four scripted runs of the console with `--no-save` covered Standard Tybor
(seed 34, player wins 26–23), two local players with save/load, Chronicles
with an AI and final draw off, and an all-AI match ending on empty decks.

Apple Clang 16 Release, default rules, Heuristic vs Tybor. Times are median
per-game means over three alternating runs. Repetitions do not add new seeds.

| Difficulty | Seeds | Wins / 500, old → new | ms/game, old → new |
|---|---|---|---|
| Standard | 0–499 | 145 → 164 | 1.065 → 1.102 |
| Easy | 10000–10499 | 208 → 239 | 1.149 → 1.158 |
| Standard | 10000–10499 | 131 → 164 | 1.038 → 1.069 |
| Hard | 10000–10499 | 58 → 66 | 0.918 → 0.941 |

All 12,000 legal draw branches in those 2,000 positions fell within the
predicted bounds. This is a sample, not a guarantee of optimal play under
uncertainty. The three-player rotation retained 274/300 Heuristic wins
(2.454 → 2.430 ms/game). Two experimental changes were left out. Counting
both opening deck backs as supply yielded 273 wins. Discounting development
when remaining cards were at most the player count yielded 274.

Build `codex_bench` in Release and run it with `--tybor` for the four solo
cohorts or without arguments for fixed positions and rotated seats. Use the
same v3.4.1 driver against the v3.4.0 libraries for comparison. The game
executable still accepts `--benchmark N`.

## v3.4.0 — Release candidate

Changes since v3.3.1 (`46fd383`).

### AI decisions

- Hint and Heuristic AI now maximize immediate points plus the change in objective
  points on the last placement. Multiplayer ties favor objective points. Closing
  still rewards preparation for the final turn.
- Starter selection weighs permanent and coverable symbols, usable corners and
  demand in the public market. It does not inspect undealt hands or objectives.
- Earlier moves account for durable resources, gold affordability and public
  scores. Mobility counts distinct legal connection sites, including the effects
  of hidden corners and multiple overlaps.

### Algorithms and performance

- A board snapshot shares ordered candidate sites, neighbors and visible counts
  across a hand. Batch previews take O(n log n) for n placed cards. Rest checks
  stop at the first legal placement. Simulations reuse a scratch board per face.
- Standard diagonals and L shapes use exact run and path algorithms. General
  patterns, including Diamond, retain exact backtracking.
- Heuristic AI selects one move in linear time. Hint partially sorts the top
  three. Both use the same ordering as the full ranking.
- Resource counts use fixed storage. The console computes objective matches once
  per progress entry. Save format v2 and recorded commands remain compatible.

### Verification

- All 109 existing tests were retained. The regular suite passed 120 tests and
  the extended suite passed 121, including a 1,000-match validation run.
- All 10,000 pattern comparisons agreed with backtracking. All 500 final-turn
  recommendations agreed with exhaustive scoring, including seeds 157 and 469.
- Across 300 matches with three seat rotations per seed, Heuristic AI's win rate
  rose from 87.33% to 91.33%. Median full-hand analysis fell from 687.41 to
  84.10 µs on the fixed benchmark position.
- ASan and UBSan passed all 14 groups with full LTO. Apple Clang 16 still reports
  indirect-call type mismatches with default Debug linking. See the
  [algorithm notes](ALGORITHMS.md) for measurements and reproduction steps.

## v3.3.1 — Released

Commit `46fd383`, following v3.3 (`4f8d2ee`).

### History and compatibility

- Undo at a human prompt includes subsequent AI and Tybor responses. Redo and
  load replay recorded commands. Rejected actions preserve the redo branch.
- Random AI derives its next choice from the seat's committed history. The v2
  save format, catalog fingerprint and shuffle order remain unchanged.

### Privacy, achievements and validation

- Multiplayer handoff confirmation protects private information after loading or
  changing players. Replay displays public actions and boards.
- AI controllers receive a public market snapshot and can issue only built-in
  player commands.
- Only human seats contribute to the shared achievement profile. All players
  remain eligible for standings. Existing profile totals are preserved.
- Validation checks the initial card inventory, including partial fixed decks,
  setup state, board connectivity, overlap order and final standings.

The v3.3.1 baseline passed 109 tests across 14 groups.
