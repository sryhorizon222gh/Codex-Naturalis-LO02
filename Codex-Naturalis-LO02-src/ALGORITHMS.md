# Codex Naturalis v3.4.0 algorithm notes

## Decisions

The controller Strategy and the hint view call the same analyzer through PlayerView.
In Final, all later placement rewards vanish. The score before the move is constant,
so maximizing immediate points plus the change in objective points maximizes the
player's final total. Multiplayer ties prefer objective points. Card ID, side, x
and y settle remaining ties. This does not predict another player's actions.

In Regular and Closing, one immediate or objective point is worth four evaluation
units by default. Visible symbol changes earn 1.2 per symbol, permanent centers an
extra 0.6 for durability, distinct sites 0.6 each, and newly affordable remaining
gold cards 1.5 each (losses subtract). Development weights halve in Closing or
when a public score is within a five-point play of the trigger. These are tunable
priors, not probabilities. Starter evaluation uses only the starter and public
slots. Each symbol is worth one plus displayed gold demand divided by one plus
displayed resource cards of that kingdom. Centers retain full value. Assuming
half the ports will be used, corner symbols retain half, and each usable port
adds a quarter unit. No hand or objectives are consulted at this stage.

## Exact algorithms and bounds

Let n be board size, m legal moves, and p candidate pattern matches. The hand,
catalog and symbol universe are bounded. Space includes output but excludes the
input board.

| Operation | Previous worst-case time | Current worst-case time | Space before / after |
|---|---|---|---|
| One face, all previews | O(n²) | O(n log n) | O(n) / O(n) |
| Rest check | O(n²) | O(n log n) | O(n) / O(1) |
| Standard pattern | O(n log n + 2^p log(n+1)) | O(n log n) | O(n) / O(1) |
| Ordering m evaluations | O(m log m) | O(m) best or top three, O(m log m) full | O(m) / O(m) including evaluations |

PlacementBatch owns a board snapshot and borrows the catalog for one decision.
The ordered site map deduplicates neighbors in the original y,x order. Geometry
checks every touching old port. Costs use the starting bag once per face.
Projection removes at most four symbols, adds the face and then evaluates bonuses.
Only the occupied site and four adjacent sites can change connectivity. An old
blocked site stays blocked. A hidden new port removes an existing legal site only
if the adjacent coordinate was free and legal. Simulation reuses one scratch
board per playable face and restores exactly the ports that geometry found clear.
Seven sorted inline symbol entries preserve nonzero iteration and avoid heap nodes.
Symbol objectives consume projected counts. Standard patterns still scan the
simulated position per move, so a full analysis with patterns can cost
O((m+1)n log n), even though preview generation alone is O(n log n).

The Board iterator visits all tiles. Only a run head starts a scan. A diagonal of
length L admits at most floor(L/3) disjoint triples, attained by consecutive groups.
For an L, the tip is an injective translation of an endpoint and has a different
kingdom. Thus only consecutive edges of the same column path can conflict.
Missing tips delete edges. Replacing the first edge of an optimum by the earliest
eligible edge cannot block a later chosen edge. Induction proves greedy optimality.
Each tile participates in a constant number of ordered lookups. Objective virtual
dispatch leaves other patterns (including Diamond) and unsupported L variants
on exact backtracking. Different objectives may reuse a tile.

Factories, the session Command history and saved snapshots are unchanged.
Random AI still indexes committed decisions. A history scan took about 0.14 µs
in the baseline fixture, so no extra state needs to be restored on a branch.

## Reproduction

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCODEX_EXTENDED_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --build build --target codex_bench
./build/codex_bench
./build/codex_naturalis --seed 1 --benchmark 300
```

Extended tests include 1,000 matches (seeds 34000–34999) with validation at
each step, Standard and Forest Chronicles, 1–4 seats, three strategies and all Tybor
difficulties. The final-turn oracle for seeds 0–499 plays Random versus Greedy,
enumerates individual placements on copies and rescores the board. The baseline
lost one point on seeds 157 and 469 and missed the objective tie-break on 255.
The new analyzer matched all 500. The regular suite compares eight standard
patterns on 1,250 generated boards against qualified base-class search.

For the baseline, build 46fd383 in Release and compile the same driver against
its headers and libraries from the baseline root (set DRIVER to v3.4's
tools/benchmark.cpp).

```sh
c++ -std=c++17 -O3 -DNDEBUG -Isrc "$DRIVER" -Lbuild -lcodex_ai -lcodex_session -lcodex_expansions -lcodex_core -o compare
./compare
```

## Measurements

Apple Clang 16.0.0, macOS x86-64, C++17, -O3 -DNDEBUG. Medians of five
interleaved runs. The fixed position uses seed 157, three Random players,
round 12 before placement. The preview uses card 1 back. Analysis includes
full ordering. Both versions produced 14 preview positions and 70 evaluations.
Synthetic runs use 18 diagonal cards or 12 column vertices with tips.
Times are local observations, never pass/fail thresholds.

| Workload | 3.3.1 | 3.4.0 |
|---|---:|---:|
| Preview (µs) | 24.52 | 14.80 |
| Diagonal (µs) | 83.55 | 0.79 |
| L (µs) | 20.43 | 0.71 |
| Analyze (µs) | 687.41 | 84.10 |
| History index (µs) | 0.134 | 0.228 |
| Match (ms) | 9.358 | 2.391 |
| Commands per match | 93.1 | 91.8 |

A control using the previous map bag with the new algorithms took 26.42 µs
for preview and 150.81 µs for analysis with identical match outcomes. The
fixed array trades larger empty bags for fewer allocations. The unchanged
history routine was slightly slower in this build. Match time also reflects
different game lengths and decisions.

Default rules, seeds 1–100, three cyclic seat rotations per seed. A tie counts
for each tied winner. Repeated timing runs do not increase the 300-game sample.

| Strategy | Win % old → new | Tie % old → new | Total old → new | Objectives old → new |
|---|---:|---:|---:|---:|
| Heuristic | 87.33 → 91.33 | 1 → 0 | 27.85 → 28.26 | 5.01 → 5.20 |
| Greedy | 11.67 → 8.67 | 1 → 0 | 21.09 → 20.44 | 2.38 → 2.33 |
| Random | 0 → 0 | 0 → 0 | 6.05 → 5.78 | 1.67 → 1.62 |

## Toolchain note

Apple Clang 16 Debug with ASan and UBSan reported indirect call type mismatches
at the test dispatcher in 10 groups. For bag_operations the object file had
the expected type word 0x35f23ebc before the entry point, while the linked
binary had 0x2c21599c. The classic linker and disabling deduplication did not
resolve the board case. Full LTO passed all groups without disabling checks.
The underlying linker behavior remains unresolved. Reproduce with a separate
Debug build using the following CMake argument (omit -flto=full for the affected
configuration).

```sh
-DCMAKE_CXX_FLAGS="-flto=full -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
```
