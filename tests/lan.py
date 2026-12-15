"""Play real games over the Windows server's TCP interface."""

import contextlib
import json
import os
import re
import socket
import subprocess
import sys
import threading


EXE = sys.argv[1]
ADDRESS = os.environ.get("CANOPY_TEST_ADDRESS", "127.0.0.1")


@contextlib.contextmanager
def server(players, quick=False, atlas=False):
    with subprocess.Popen(
        [EXE, "--server", str(players), "0"] + (["--quick"] if quick else []) + (["--atlas"] if atlas else []), stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, text=True,
    ) as process:
        try:
            line = process.stdout.readline()
            match = re.fullmatch(r"Listening on 0\.0\.0\.0:(\d+) for \d+ players\.\n", line)
            assert match, f"No LAN server started: {line!r}"
            yield int(match[1]), process
        finally:
            if process.poll() is None:
                process.kill()


class Wire:
    def __init__(self, port, stack):
        self.socket = stack.enter_context(socket.create_connection((ADDRESS, port), timeout=4))
        self.reader = stack.enter_context(self.socket.makefile("rb"))

    def send(self, kind, **fields):
        self.socket.sendall(json.dumps(dict(type=kind, **fields)).encode("utf-8") + b"\n")

    def read(self, kind):
        line = self.reader.readline()
        assert line, f"Server closed before sending {kind}"
        message = json.loads(line)
        assert message["type"] == kind, message
        return message


def setup_match(port, count, stack):
    peers = []
    for seat in range(count):
        peers.append(Wire(port, stack))
        peers[-1].send("join", name=f"Player {seat + 1}")
        for index, peer in enumerate(peers):
            lobby = peer.read("lobby")
            assert lobby["seat"] == index and lobby["host"] == (index == 0)
            assert len(lobby["players"]) == seat + 1 and lobby["target"] == count
    return peers


def snapshots(peers):
    states = [peer.read("state") for peer in peers]
    private_fields = {"you", "seat"}
    public = {k: v for k, v in states[0].items() if k not in private_fields}
    seen_cards = set()
    for index, state in enumerate(states):
        assert {k: v for k, v in state.items() if k not in private_fields} == public
        assert state["seat"] == index
        assert len(state["you"]["hand"]) == state["players"][index]["handSize"]
        assert seen_cards.isdisjoint(state["you"]["hand"])
        seen_cards.update(state["you"]["hand"])
        assert all(set(player) == {"name", "immediate", "handSize"} for player in state["players"])
        for slot in state["market"]:
            if slot["source"].endswith("Deck"):
                assert set(slot) == {"source", "count"}
    return states


def play_game(count, quick=False, atlas=False):
    with server(count, quick, atlas) as (port, process), contextlib.ExitStack() as stack:
        peers = setup_match(port, count, stack)
        peers[1].send("start")
        assert peers[1].read("error")["code"] == "unauthorized"
        extra = Wire(port, stack)
        extra.send("join", name="Extra")
        assert extra.read("error")["code"] == "room_full"
        peers[0].send("start")
        states = snapshots(peers)
        assert states[0]["phase"] == "setup"
        assert all(len(state["you"]["offeredGoals"]) == 2 for state in states)
        assert len({goal for state in states for goal in state["you"]["offeredGoals"]}) == 2 * count

        off_turn = peers[1]
        off_turn.send("setup", revision=states[0]["revision"], seat=0, side="back", goal=1)
        assert off_turn.read("error")["code"] == "unauthorized"
        last_revision = states[0]["revision"]
        blind_draw = False
        saw_final_round = False
        final_draws = 0
        for _ in range(180):
            public = states[0]
            assert public["scoreTarget"] == (12 if quick and atlas else 20)
            assert public["atlas"] == atlas
            assert public["mode"] == ("quick" if quick else "classic")
            assert public["drawOnFinalRound"] == (not quick)
            phase = public["phase"]
            if phase == "finished":
                assert public["actor"] is None
                assert len(public["result"]["rows"]) == count
                assert public["result"]["winners"]
                assert blind_draw and saw_final_round
                # After the last hidden card, the remaining seats draw from four face-up slots.
                hidden = (80 if atlas else 72) - 3 * count - 4
                closing_draws = (-hidden) % count
                expected = 0 if quick else min(count, 4 - closing_draws)
                assert final_draws == expected, (count, atlas, final_draws, expected)
                assert public["result"]["endReason"] == ("round limit reached" if quick else "both decks emptied")
                assert (public["round"] == 9 if quick else public["round"] > 9)
                assert process.wait(timeout=4) == 0
                return

            actor = public["actor"]
            peer = peers[actor]
            view = states[actor]["you"]
            revision = public["revision"]
            if phase == "setup":
                if actor == 0:
                    peer.send("setup", revision=revision, side="back", goal=2**32 + 1)
                    assert peer.read("error")["code"] == "invalid_request"
                peer.send("setup", revision=revision, side="back", goal=1)
            elif phase == "place":
                if public["stage"] == "final":
                    saw_final_round = True
                for card in view["hand"]:
                    peer.send("legal", revision=revision, cardId=card, side="back")
                    legal = peer.read("legal")
                    positions = legal["positions"]
                    assert len(positions) == len(legal["previews"])
                    if positions:
                        x, y = positions[0]
                        preview = legal["previews"][0]
                        assert preview["points"] == 0 and preview["covers"] >= 1
                        if not blind_draw:
                            other = (actor + 1) % count
                            wrong_card = states[other]["you"]["hand"][0]
                            peer.send("place", revision=revision, cardId=wrong_card, side="back", x=x, y=y)
                            assert peer.read("error")["code"] == "invalid_move"
                            peer.send("place", revision=revision, cardId=card, side="back", x=2**31-1, y=y)
                            assert peer.read("error")["code"] == "invalid_request"
                        peer.send("place", revision=revision, cardId=card, side="back", x=x, y=y)
                        break
                else:
                    peer.send("rest", revision=revision)
            else:
                assert phase == "draw"
                if public["stage"] == "final":
                    final_draws += 1
                deck = next((slot for slot in public["market"]
                             if slot.get("count", 0) > 0), None)
                if deck:
                    source = deck["source"]
                else:
                    source = next(slot["source"] for slot in public["market"]
                                  if slot.get("cardId") is not None)
                if not blind_draw:
                    assert deck
                    peer.send("draw", revision=revision-1, source=source)
                    assert peer.read("error")["code"] == "stale"
                peer.send("draw", revision=revision, source=source)

            updated = snapshots(peers)
            if phase == "place" and public["stage"] == "final":
                available = any(slot.get("count", 0) or slot.get("cardId") is not None
                                for slot in public["market"])
                assert (updated[0]["phase"] == "draw") == (available and not quick)
            if phase == "place" and positions:
                assert updated[actor]["you"]["visible"] == preview["after"]
            assert updated[0]["revision"] == last_revision + 1
            last_revision += 1
            if phase == "draw" and not blind_draw:
                gained, = set(updated[actor]["you"]["hand"]) - set(view["hand"])
                for index, state in enumerate(updated):
                    if index != actor:
                        assert gained not in state["you"]["hand"]
                        assert all(slot.get("cardId") != gained for slot in state["market"])
                blind_draw = True
            states = updated
        raise AssertionError("Game did not reach a final result")


def stream_and_disconnect():
    with server(2, quick=True) as (port, process), contextlib.ExitStack() as stack:
        slow = Wire(port, stack)
        slow.socket.sendall(b'{"type":"jo')
        host = Wire(port, stack)
        host.send("join", name="主机")
        assert host.read("lobby")["players"] == ["主机"]
        host.send("start")
        assert host.read("error")["code"] == "not_ready"
        slow.socket.sendall(b'in","name":"Guest"}\r\n{"type": false}\n')
        assert slow.read("lobby")["seat"] == 1
        assert host.read("lobby")["players"] == ["主机", "Guest"]
        assert slow.read("error")["code"] == "invalid_request"
        host.socket.shutdown(socket.SHUT_RDWR)
        lobby = slow.read("lobby")
        assert lobby["host"] and lobby["seat"] == 0 and lobby["players"] == ["Guest"]
        replacement = Wire(port, stack)
        replacement.send("join", name="Guest")
        assert replacement.read("error")["code"] == "name_taken"
        replacement.send("join", name="Replacement")
        replacement.read("lobby")
        slow.read("lobby")
        slow.send("start")
        snapshots([slow, replacement])
        replacement.socket.shutdown(socket.SHUT_RDWR)
        assert slow.read("aborted")["player"] == "Replacement"
        assert process.wait(timeout=4) == 0


def console_client(quick, atlas=False):
    with server(2, quick=quick, atlas=atlas) as (port, process), contextlib.ExitStack() as stack:
        client = stack.enter_context(subprocess.Popen(
            [EXE, "--join", ADDRESS, str(port)], stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        ))
        stack.callback(lambda: client.kill() if client.poll() is None else None)
        output = []
        waiting_for_guest = threading.Event()

        def drain_output():
            for line in client.stdout:
                output.append(line)
                if "Room 1/2" in line:
                    waiting_for_guest.set()

        reader = threading.Thread(target=drain_output, daemon=True)
        reader.start()
        client.stdin.write("Console\nstart\nb 1\n")
        client.stdin.flush()
        assert waiting_for_guest.wait(timeout=4), "".join(output)
        guest = Wire(port, stack)
        guest.send("join", name="Guest")
        assert guest.read("lobby")["players"] == ["Console", "Guest"]
        state = guest.read("state")
        assert state["actor"] == 0 and state["phase"] == "setup"
        state = guest.read("state")
        assert state["actor"] == 1 and state["phase"] == "setup"
        guest.send("setup", revision=state["revision"], side="back", goal=1)
        state = guest.read("state")
        placed = [0, 0]
        for _ in range(160):
            phase, actor = state["phase"], state["actor"]
            if phase == "finished":
                break
            if phase == "place":
                placed[actor] += 1
                diagonal = placed[actor]
                if actor == 0:
                    if diagonal == 1:
                        client.stdin.write("l 1 b\n")
                    client.stdin.write(f"p 1 b {diagonal} {diagonal}\n")
                else:
                    # With every card played back up along this diagonal, the next corner stays open.
                    guest.send("place", revision=state["revision"], side="back",
                               cardId=state["you"]["hand"][0], x=diagonal, y=diagonal)
            else:
                assert phase == "draw"
                slots = state["market"]
                choice = next((i for i, slot in enumerate(slots) if slot.get("count", 0)), None)
                if choice is None:
                    choice = next(i for i, slot in enumerate(slots) if slot.get("cardId") is not None)
                if actor == 0:
                    client.stdin.write(f"{choice + 1}\n")
                else:
                    guest.send("draw", revision=state["revision"], source=slots[choice]["source"])
            client.stdin.flush()
            state = guest.read("state")
        assert state["phase"] == "finished"
        assert client.wait(timeout=4) == 0, "".join(output)
        reader.join(timeout=4)
        transcript = "".join(output)
        assert "Legal coordinates" in transcript and "pts, covers" in transcript and "Final scores" in transcript, transcript
        assert ("Deck: Atlas 102" if atlas else "Deck: Original 86") in transcript
        assert ("Mode: quick" if quick else "Mode: classic") in transcript
        assert ("do not draw" if quick else "Draw if available") in transcript
        for row in state["result"]["rows"]:
            assert f'{row["name"]} | total {row["total"]}' in transcript, transcript
        assert process.wait(timeout=4) == 0


if __name__ == "__main__":
    for players in (2, 3, 4):
        play_game(players)
        play_game(players, quick=True)
        play_game(players, atlas=True)
        play_game(players, quick=True, atlas=True)
        print(f"{players}-player LAN game passed")
    stream_and_disconnect()
    print("TCP framing and disconnect handling passed")
    console_client(False)
    console_client(True)
    console_client(False, atlas=True)
    print("Packaged console client played through final scores")
