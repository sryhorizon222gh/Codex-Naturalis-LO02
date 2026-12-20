# Codex Naturalis v3.5+ — Same-IP / LAN Multiplayer Design

Date: 2026-12-20
Status: Draft (awaiting user approval)

## 1. Intent & Why

Add **same-IP / local area network (LAN) multiplayer** to Codex Naturalis v3.5.0 so 2–4 players on the same LAN (or multiple terminals on `127.0.0.1`) can play together from separate consoles without sharing a keyboard or seeing each other's private hands and secret objectives.

The primary engineering constraint is **preserving the integrity of v3.5.0**:
- Core game rules, catalogs, catalog fingerprints, v2 save compatibility, deterministic shuffling, AI controllers, achievements, and all 14 existing CTest groups must remain untouched and regression-free.
- The codebase must stay **zero third-party dependencies** (C++17 standard library plus OS-native sockets only) and compile cleanly with warnings enabled on **macOS, Linux (POSIX), and Windows (Winsock / MSVC & MinGW)**.

## 2. Goals, Non-Goals & Anti-Goals

### Goals
1. **Single-room direct Host / Join (Approach A)**:
   - One player hosts a match (`host [port]` from main menu, or one-shot `--host [port]` CLI mode), automatically occupying Seat 0, and sees a best-effort local IPv4 hint + bound port (default `5555`).
   - Remote players connect via `join <ip> [port]` from main menu, or one-shot `--join <ip>[:port]` CLI mode.
2. **2–4 players with optional AI seats**:
   - Host can configure rules (`target`, `final-draw`, `expansion standard|chronicles`) before starting, add/remove AI seats (`random`, `greedy`, `heuristic`), kick waiting remote seats, inspect lobby status, and start once 2–4 seats are filled.
3. **Host-authoritative state & strict information hiding**:
   - Host exclusively owns `MatchSession` and the RNG seed.
   - The RNG seed is **never sent to clients** (preventing deck reconstruction from raw packets).
   - Each client receives only a per-seat `SeatSnapshot` containing public table state plus **that seat's** private starter/offered objectives/secret objective/hand.
4. **Full console parity for LAN players**:
   - Both Host (Seat 0) and remote clients use the same LAN console UI supporting `l ID f|b`, `p #N`, `p ID f|b X Y`, `1–6` draw, `rest`, `boards`, `hand`, `goals`/`progress`, `hint` (computed on Host via `PlayerView`), `show`/`redraw`, `howto`, `help`, `style color|unicode|ascii`, and `q`/`quit`.
   - At match end, full final scores and all boards are shown to every player; Host additionally keeps the authoritative `MatchSession` and can `save [name]` or `replay` post-game.
5. **Cross-platform native TCP + deterministic offline testability**:
   - Native POSIX (`<sys/socket.h>`) and Winsock2 (`<winsock2.h>`, `ws2_32`) implementation behind an abstract `ITransport` interface.
   - An `InMemoryTransport` allows full 2–4 player protocol, authority, privacy, AI, and disconnect tests to run deterministically under CTest and ASan/UBSan without touching OS sockets, supplemented by `127.0.0.1` loopback TCP tests.
6. **Optional CMake build toggle**:
   - `option(CODEX_ENABLE_LAN "Build LAN multiplayer support" ON)` so disabling LAN produces a 100% socket-free, thread-free pure-stdlib build.

### Non-Goals
- Multi-room Hub server, room browser, lobby chat, or mid-match reconnect tokens (Approach B; explicitly not chosen).
- Internet / WAN play, NAT traversal, UPnP, TLS encryption, or user accounts.
- Distributed `undo`/`redo` voting across LAN seats (LAN matches always set `MatchConfig::undoAllowed = false`).
- Cross-machine achievement attribution (LAN matches do not mutate the local achievement profile; viewing `ach` remains available).
- Any Qt GUI or third-party library (`nlohmann/json`, Boost.Asio, etc.).

### Anti-Goals (Failure Conditions)
- Modifying any file in `src/core/`, `src/expansions/`, `src/session/`, `src/ai/`, or `src/achievements/`.
- Breaking any of the 14 existing CTest groups, v2 save compatibility, catalog fingerprints (`77a6167250ad6746` / `701d55c59c7273f2`), or `tools/export_course_zip.py --dry-run`.
- Leaking another player's hand, offered objectives, secret objective, or deck order in any wire message.
- Leaving `SIGPIPE` unhandled on macOS/Linux or leaking sockets/threads on disconnect or exception.

## 3. Approaches Considered

| Approach | Summary | Trade-offs | Decision |
| --- | --- | --- | --- |
| **A. Single-room direct Host / Join** | Host opens one TCP listener, plays as Seat 0 via a unified local client channel, manages 2–4 seats (human + optional AI), starts and finishes one match per room. | Minimal complexity, zero separate daemon process, natural fit for console workflow; no multi-room browser or mid-game reconnect token. | **Chosen by user** |
| **B. Multi-room Hub server (`v2.0`-style)** | Standalone multi-room lobby daemon with room list, chat, and reconnect tokens. | Richer platform features, but ~3× state-machine/concurrency complexity and heavier maintenance burden for LO02 scope. | Rejected |
| **C. Peer-to-peer lockstep (shared seed)** | All peers run `MatchSession` with shared RNG seed and exchange commands only. | Tiny wire messages, **but violates information hiding**: every peer has full deck order and opponent hands in memory. | Rejected |

## 4. Architecture & Module Boundaries

### 4.1 Zero-Touch Core + New `codex_net` Static Library

```text
codex_core ──► codex_expansions ──► codex_session ──► codex_ai
                                          │               │
                                          ▼               ▼
                                      codex_net  (NEW, gated by CODEX_ENABLE_LAN)
                                          │
                                          ▼
                                    codex_console ──► codex_naturalis
```

Planned new files:
- `src/net/protocol.hpp`, `src/net/protocol.cpp` — Wire message types, `SeatSnapshot`, escaping, line codec, frame size bounds.
- `src/net/transport.hpp`, `src/net/transport.cpp` — Abstract `IConnection` / `IListener` interfaces + thread-safe `InMemoryTransport` (for deterministic tests and Host's local Seat 0 channel).
- `src/net/tcp_transport.hpp`, `src/net/tcp_transport.cpp` — Cross-platform POSIX / Winsock2 RAII wrapper (`NetInit`, `TcpListener`, `TcpConnection`), non-blocking I/O, `LineReader`, `localIpv4Hint()`.
- `src/net/lan_host.hpp`, `src/net/lan_host.cpp` — Authoritative room & match controller owning `MatchSession`, AI controllers, lobby roster, per-seat snapshot builder, heartbeat, and background server loop.
- `src/net/lan_client.hpp`, `src/net/lan_client.cpp` — Client session controller owning connection, local `CardCatalog` / `ObjectiveCatalog`, reconstructed `Board` per seat, latest `SeatSnapshot`, event queue, and action sender.
- `src/console/console_lan.hpp`, `src/console/console_lan.cpp` — Host lobby CLI loop and unified LAN player UI loop (shared by Host Seat 0 and Remote Clients).
- `tests/test_net_protocol.cpp`, `tests/test_net_session.cpp`, `tests/test_net_tcp.cpp` — 3 new CTest groups (`net_protocol`, `net_session`, `net_tcp`).

Minimal glue edits to existing files (strictly outside core libraries):
- `CMakeLists.txt` — Add `CODEX_ENABLE_LAN`, `codex_net`, `Threads::Threads`, `WIN32` `ws2_32` + `NOMINMAX`/`WIN32_LEAN_AND_MEAN`, and the 3 new CTest groups.
- `src/console/console.cpp` & `src/console/console_view.hpp` — Add `host [port]` and `join <ip> [port]` menu commands and help text under `#ifdef CODEX_ENABLE_LAN`.
- `src/console/main.cpp` — Add one-shot `--host [port]` and `--join <ip>[:port]` CLI modes under `#ifdef CODEX_ENABLE_LAN` (dispatched directly from `main()` like `--benchmark`, without altering `ConsoleConfig` or `runConsole` signatures; exits `0` on normal finish/cancel and `1` on bind/connect/rejection/mismatch errors). Menu-invoked `host`/`join` stays inside `Console::menu()` and returns to the main menu on completion, abort, or error.
- `src/console/console_view.hpp` / `console_view.cpp` — No breaking signature changes; `console_lan.cpp` reuses `display::*`, `showObjective`, `showSymbols`, `showBoth`, `showRules`, `separator`, `phaseName`, `kHowTo`, and `kHelp`.

### 4.2 Unified Host + Client Execution Model (No Duplicate Gameplay UI)

To avoid duplicating gameplay UI between Host and Client and to avoid cross-platform `stdin` + `socket` multiplexing (Windows `select()` does not support console `stdin` handles):

1. **`LanHost` runs its network/game loop on a background `std::thread`** (polling connected TCP sockets + an in-memory local channel with `select()` / short timeout ~25 ms).
2. **Host Seat 0 connects to `LanHost` through an `InMemoryConnection`** (same `IConnection` interface and exact same protocol messages as remote TCP clients).
3. **During Lobby**:
   - **Host lobby (interactive)**: Host's main thread runs a `std::getline` lobby command loop (`status`, `ai random|greedy|heuristic [name]`, `remove <seat>`, `rules target|final-draw|expansion ...`, `name <newname>`, `color <color>`, `start`, `q`). Meanwhile `LanHost`'s background thread accepts incoming TCP clients, validates `HELLO` handshakes, tracks disconnects, and prints join/leave notices under an output mutex. When Host enters `start`, `LanHost` locks the lobby, constructs `MatchSession` with `undoAllowed = false`, sends `MATCH_START` + initial per-seat `SNAPSHOT`s, and Host's main thread transitions into the **same `runLanClientUi()` loop** as remote clients.
   - **Remote client lobby (interactive handshake → wait-only lobby)**: Right after TCP connect, the remote client interactively prompts for player name and preferred color (re-prompting cleanly if Host replies `REJECT name|color`). Once `WELCOME` succeeds and catalog fingerprints match, the client enters a **wait-only lobby** blocking on a `std::condition_variable` (no `stdin` multiplexing required), printing live `LOBBY` updates whenever players join/leave or Host updates rules/AI, until `MATCH_START`, `ROOM_CLOSED`, or host disconnect. (Remote clients do not issue lobby commands after `WELCOME`; color is chosen during `HELLO`.)
4. **During Active Match (both Host Seat 0 and Remote Clients)**:
   - `LanClient` runs a background reader thread polling `IConnection::receiveLine(50ms)` (exiting and joining cleanly in `disconnect()` / `~LanClient()` — zero detached threads). It updates the latest `SeatSnapshot`, appends public `EVENT` lines, auto-replies `PING`→`PONG`, and signals a `std::condition_variable`.
   - **Off-turn (waiting for other players)**: main thread blocks on the `condition_variable` (never calling `std::getline`), immediately printing every `EVENT`, `MATCH_END`, or `MATCH_ABORT` line as it arrives.
   - **On-turn (`SetupStarter`, `SetupObjective`, `Place`, `Draw`)**: main thread renders the turn and reads commands via `std::getline`. Local inspection commands (`l`, `boards`, `hand`, `goals`/`progress`, `show`/`redraw`, `howto`, `help`, `style`) execute **100% locally** against `SeatSnapshot` + reconstructed `Board` without any network round trip. `hint` sends `HINT` and waits (5 s timeout) for `HINTS`. Action commands (`f`/`b`, `1`/`2`, `p ...`, `1`–`6`, `rest`) send the protocol command and wait for `SNAPSHOT` (accepted) or `ACTION_ERR` (rejected). Typing `q`/`quit` confirms leaving, sends `LEAVE`, and disconnects cleanly.
   - If `MATCH_ABORT` or host disconnect arrives while a player is sitting at an input prompt, `LanClient`'s reader immediately prints `[LAN] Match aborted: ... (press Enter to return)` under the output mutex, and pressing Enter exits cleanly without blocking or leaking threads.
5. **Post-Game**:
   - Every player sees full `GameResult` and all boards (`boards` command works locally from final `SNAPSHOT`).
   - On Host only, after `runLanClientUi()` finishes cleanly, Host may optionally `save [name]` or `replay` using `LanHost`'s authoritative `MatchSession` before returning to the main menu.

### 4.3 Client-Side Board Reconstruction (Zero Core Changes)

Each `SeatSnapshot` carries `std::vector<display::PlacedTile>` in exact chronological placement order for every seat. On receiving a `SNAPSHOT`, `LanClient` reconstructs each seat's `codex::Board` locally via `Board::placeStarter()` + `Board::place()` against the local `CardCatalog`. This enables:
- Exact 2D board rendering via `display::showBoard2D` (including overlap order).
- Exact local legal placement previews via `Board::previews(catalog, id, side)` (`l ID f|b` + `p #N`, including missing Gold resource messages).
- Exact local live objective progress via `Objective::countMatches(board, catalog)` (`progress` / `goals`).
- Exact `canRest` check via `!board.hasPlacement(catalog, hand)`.

## 5. Wire Protocol Specification (v1)

### 5.1 Framing & Encoding
- **Encoding**: UTF-8, one message per line terminated by `\n` (trailing `\r` stripped on read).
- **Frame limit**: `65536` bytes per line. Exceeding the limit closes the connection with protocol error.
- **Field separator**: ASCII TAB (`\t`) between tokens so spaces in player names, objective descriptions, or event messages do not split fields.
- **Escaping**: Inside any string field, `\` → `\\`, `\t` → `\t`, `\n` → `\n`, `\r` → `\r`. Unknown escape sequences are rejected as malformed frames.

### 5.2 Handshake & Compatibility Guard
1. TCP connection accepted by Host; client must send `HELLO` within `10s` (or lobby idle guard disconnects it).
2. **Client → Host**: `HELLO\t1\t<name>\t<color_or_auto>`
   - `<color_or_auto>` is `auto`, `red`, `blue`, `green`, or `yellow`.
3. Host validates:
   - Protocol version == `1`.
   - Lobby is open (match not started) and total seats < 4.
   - Name is 1–60 printable bytes and case-insensitively unique in the lobby.
   - Requested color (if not `auto`) is valid and untaken; if `auto`, Host picks the first available color.
4. **Host → Client**:
   - On failure: `REJECT\t<code:version|full|started|name|color>\t<human_message>` (connection stays open for `name`/`color` so Client can re-prompt cleanly, or closes for `version`/`full`/`started`).
   - On success: `WELCOME\t<seat>\t<color>\t<expansion>\t<catalog_ver>\t<catalog_fingerprint>\t<target_score>\t<final_draw>`
5. Client constructs local catalogs for `<expansion>`, computes the FNV-1a fingerprint (via `session::MatchRecord` / catalog fingerprint helper — wait: check if fingerprint helper is public in `session.hpp`; if not, `MatchSession::toRecord().catalogFingerprint` on a dummy/helper or replicate the 10-line FNV-1a check in `codex_net`? See Section 7 callout — using `MatchSession::toRecord()` or verifying via a 1-seat dry `MatchSession` requires zero changes to `codex_session`!), and disconnects with an explicit version-mismatch message if mismatched.

### 5.3 Message Catalog

**Client → Host**
| Message | Fields | Allowed State |
| --- | --- | --- |
| `HELLO` | `<proto> <name> <color>` | Unauthenticated |
| `STARTER` | `<f\|b>` | Active actor in `SetupStarter` |
| `OBJECTIVE` | `<1\|2>` | Active actor in `SetupObjective` |
| `PLACE` | `<card_id> <f\|b> <x> <y>` | Active actor in `Place` |
| `DRAW` | `<1..6>` | Active actor in `Draw` |
| `REST` | *(none)* | Active actor in `Place` when `canRest()` |
| `HINT` | *(none)* | Active actor in Setup/Place/Draw |
| `PING` / `PONG` | `<nonce>` | Any |
| `LEAVE` | *(none)* | Active turn prompt or graceful disconnect |

**Host → Client**
| Message | Fields | Audience |
| --- | --- | --- |
| `WELCOME` | `<seat> <color> <expansion> <cat_ver> <fingerprint> <target> <final_draw>` | Unicast |
| `REJECT` | `<code> <message>` | Unicast |
| `LOBBY` | `<expansion> <target> <final_draw> <seat_count> [<seat> <name> <color> <human\|ai_kind> ...]` | Broadcast |
| `MATCH_START` | `<first_seat>` | Broadcast |
| `SNAPSHOT` | `<seq> <round> <stage> <phase> <actor> <first> <draw_allowed> <can_rest> <pub_objs> <market> <players_public> <boards_tiles> <self_private> [<final_result>]` | Unicast (per seat!) |
| `EVENT` | `<text>` | Broadcast |
| `HINTS` | `<line_count> [<hint_line> ...]` | Unicast (requester only) |
| `ACTION_ERR` | `<message>` | Unicast |
| `MATCH_ABORT` | `<reason>` | Broadcast |
| `ROOM_CLOSED` | `<reason>` | Broadcast |
| `PING` / `PONG` | `<nonce>` | Unicast |

### 5.4 Privacy Guarantee Audit
- `SNAPSHOT` for seat `S` includes **only**:
  - Public: `round`, `stage`, `phase`, `actor`, `firstPlayer`, `drawAllowed`, `publicObjectives` (empty during `SetupStarter`), `MarketView` (4 visible slot IDs or `0`, 2 deck counts, 2 top-back kingdoms or `none`), per-player public summary (`name`, `color`, `immediateScore`, `handSize`), per-player placed tiles (`(x, y, cardId, side)` in placement order).
  - Private to `S`: `S`'s `starterCard`, `starterSide`, `offeredObjectives` (only during `SetupObjective`), `secretObjective`, `hand` card IDs, `canRest`.
  - When `phase == Finished`: `endReason` and full `GameResult` (including everyone's revealed objectives and scores, matching official rules).
- `EVENT` lines describe only public actions (`Alice placed #45 (Front) at (1, -1) | +4 pts`, `Alice drew from Gold slot A`, `Alice drew from Resource deck` — **never** the drawn card ID for deck draws!).
- `HINT` evaluates `ai::MoveAnalyzer` exclusively through `ai::PlayerView(game, seat)` (which already hides opponent private state and deck order).

## 6. Cross-Platform TCP & Error Handling Details

### 6.1 POSIX (macOS / Linux) vs Windows (Winsock2)
- **`NetInit` RAII**: Ref-counted static counter guarded by a mutex calling `WSAStartup(MAKEWORD(2, 2), &wsa)` on first construction and `WSACleanup()` on last destruction (no-op on POSIX). Safe across multiple tests or repeated `host`/`join` runs in one process.
- **Socket portability**:
  - `NativeSocket`: `SOCKET` (`INVALID_SOCKET`) on `_WIN32`, `int` (`-1`) on POSIX.
  - Close via `closesocket` (`_WIN32`) vs `::close` (POSIX).
  - Non-blocking via `ioctlsocket(s, FIONBIO, &mode)` (`_WIN32`) vs `fcntl(s, F_SETFL, flags | O_NONBLOCK)` (POSIX).
  - Bind reuse: `SO_EXCLUSIVEADDRUSE` (`_WIN32`) vs `SO_REUSEADDR` (POSIX).
  - `SIGPIPE` prevention: `SO_NOSIGPIPE` on macOS (`#ifdef SO_NOSIGPIPE`), `MSG_NOSIGNAL` flag on `send()` on Linux (`#ifdef MSG_NOSIGNAL`).
  - `TCP_NODELAY` enabled on peer sockets for low-latency turn updates.
  - `send()` / `recv()` buffer lengths clamped/cast cleanly to `int` on `_WIN32` and `size_t` on POSIX for `/W4` and `-Wall -Wextra -Wpedantic` cleanliness.
- **Port 0 support**: Passing port `0` binds an OS-assigned ephemeral port and `listeningPort()` returns the actual bound port (essential for collision-free CTest loopback tests).
- **Local IPv4 hint**: Create a UDP socket, `connect()` to `192.0.2.1:80` (no packets transmitted; queries kernel route table), read `getsockname()` + `inet_ntop()`, fallback to `127.0.0.1` if offline. Works identically on macOS, Linux, and Windows.

### 6.2 Heartbeats, Disconnects & Edge Cases
- **Heartbeat**: Host sends `PING` every `10s` of inactivity (configurable in constructor for fast tests) and drops a silent peer after `30s` without `PONG`/traffic.
- **Lobby disconnect**: Remote client leaving frees its seat and color immediately and broadcasts updated `LOBBY`. Host quitting lobby sends `ROOM_CLOSED` and stops listener.
- **Mid-match disconnect**:
  - Any remote human client disconnecting aborts the match cleanly (`MATCH_ABORT\t<name> disconnected.`), notifies remaining players, stops accepting moves, and lets Host optionally `save`/`replay` the recorded steps before returning to the menu.
  - Host disconnecting causes clients to detect EOF/reset/heartbeat timeout, print `[LAN] Connection to host lost.`, and return cleanly to the main menu.
- **Stale / out-of-turn / invalid commands**: Host rejects with `ACTION_ERR` without mutating `MatchSession`.
- **AI seats in LAN**: Executed synchronously on Host inside the server loop right after any human action when `aiSeats.count(game.actor())`, broadcasting public `EVENT` lines and updated `SNAPSHOT`s to every connected client.

## 7. Key Implementation Calls & Boundaries

### Calls Made in This Design
1. **No changes to core/session/ai/expansions/achievements** — All LAN code lives in `src/net/` + `src/console/console_lan.{hpp,cpp}` + minimal menu/CLI/CMake hooks.
2. **Host Seat 0 uses `InMemoryConnection` + shared `runLanClientUi`** — Eliminates duplicated UI code and cross-platform `stdin`+`socket` multiplexing issues.
3. **Catalog fingerprint check without altering `codex_session`** — Obtain expected fingerprint by calling `MatchSession({{"Probe", PawnColor::Red}, {"Probe2", PawnColor::Blue}}, 0, {RuleConfig{}, expansion, false, {}}).toRecord().catalogFingerprint` once per expansion on startup/handshake (takes < 0.1 ms and guarantees 100% agreement with `codex_session`'s internal FNV-1a logic).
4. **Mid-match disconnect aborts cleanly instead of AI takeover** — Preserves immutability of `MatchSession::config().aiSeats` without modifying `codex_session`.
5. **LAN excludes local achievement mutations & disables undo/redo** — Avoids corrupting single-user achievement stats and avoids distributed undo state complexity.
6. **Default port `5555` + clean CLI vs Menu lifecycle** — `host [port]` / `join <ip> [port]` from the main menu return to the main menu when the match ends or aborts; `--host [port]` / `--join <ip>[:port]` from CLI run as one-shot modes (like `--benchmark`), returning exit code `0` on normal end/cancel and `1` on bind/connect/mismatch failure without changing `ConsoleConfig` or `runConsole`.
7. **Remote client chooses name/color in `HELLO`, then waits cleanly without `stdin` multiplexing** — Eliminates OS-specific console input polling (Win32 Console API vs POSIX `poll(STDIN_FILENO)`), keeps `std::istream&` console tests deterministic, and guarantees zero detached/leaked threads.

### Left to the Implementation Plan / Builder
- Exact sub-field encoding syntax inside `SNAPSHOT` (as long as round-trip encoded/decoded cleanly by `protocol.{hpp,cpp}` with unit test coverage and respects the 64 KB line bound).
- Exact lobby command aliases (e.g., `remove` / `kick`, `ai` syntax matching local setup `ai random|greedy|heuristic [name]`).
- Exact CMake target layout details for Windows MinGW vs MSVC warning flags and CTest timeouts.
- Detailed test cases for `net_protocol`, `net_session`, and `net_tcp` (including partial TCP reads, coalesced frames, oversized frames, catalog mismatch, out-of-turn rejection, privacy assertions, Forest Chronicles + AI seats, and disconnect handling).

## 8. Verification Plan
1. **Build matrix**:
   - `CODEX_ENABLE_LAN=ON` (default): `-Wall -Wextra -Wpedantic`, zero warnings; Debug + ASan/UBSan (full LTO on Intel macOS per README).
   - `CODEX_ENABLE_LAN=OFF`: compiles cleanly without sockets/threads, all 14 original CTest groups pass.
   - Windows compile compatibility verified against MSVC/Winsock headers & macros (`NOMINMAX`, `WIN32_LEAN_AND_MEAN`, `ws2_32`, `SO_EXCLUSIVEADDRUSE`, `ioctlsocket`, `int` send/recv casts).
2. **Automated CTest**:
   - All 14 existing test groups pass unchanged.
   - 3 new groups (`net_protocol`, `net_session`, `net_tcp`) pass deterministically with zero flakiness.
3. **Live terminal playtest**:
   - Launch Host + 1–3 Clients on `127.0.0.1` across separate processes; complete full Standard and Forest Chronicles games (including mixed AI seat, `hint`, `l`/`p #N`, `progress`, disconnect abort, and Host post-game `save`/`replay`).
4. **Course export check**:
   - `python3 tools/export_course_zip.py --dry-run` passes with 0 forbidden binaries.
