# Codex Naturalis development history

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
