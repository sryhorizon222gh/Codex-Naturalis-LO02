"""Integration test for the V2.0 cross-platform multi-room hub server."""
import contextlib
import json
import re
import socket
import subprocess
import sys

EXE = sys.argv[1]


@contextlib.contextmanager
def hub_server():
    with subprocess.Popen(
        [EXE, "--hub", "0"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8"
    ) as proc:
        try:
            line = proc.stdout.readline()
            m = re.match(r"Hub listening on 0\.0\.0\.0:(\d+)", line)
            assert m, f"Hub failed to start: {line!r}"
            yield int(m.group(1))
        finally:
            if proc.poll() is None:
                proc.kill()


class Peer:
    def __init__(self, port, stack):
        self.sock = stack.enter_context(socket.create_connection(("127.0.0.1", port), timeout=5))
        self.reader = stack.enter_context(self.sock.makefile("rb"))

    def send(self, kind, **fields):
        self.sock.sendall(json.dumps({"type": kind, **fields}).encode("utf-8") + b"\n")

    def read_until(self, kind, pred=None):
        for _ in range(60):
            line = self.reader.readline()
            assert line, f"Closed while waiting for {kind}"
            msg = json.loads(line)
            if msg["type"] == kind and (pred is None or pred(msg)):
                return msg
        raise AssertionError(f"Did not receive {kind}")

    def close(self):
        try:
            self.sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.sock.close()


def test_hub():
    with hub_server() as port, contextlib.ExitStack() as stack:
        a = Peer(port, stack)
        b = Peer(port, stack)
        dup = Peer(port, stack)
        c = Peer(port, stack)
        d = Peer(port, stack)

        # Heartbeat + global unique nickname
        a.send("ping")
        assert a.read_until("pong")["type"] == "pong"
        a.send("hello", name="Alice")
        assert a.read_until("welcome")["name"] == "Alice"
        dup.send("hello", name="Alice")
        assert dup.read_until("error")["code"] == "name_taken"
        b.send("hello", name="Bob")
        assert b.read_until("welcome")["name"] == "Bob"
        c.send("hello", name="Cara")
        assert c.read_until("welcome")["name"] == "Cara"
        d.send("hello", name="Dan")
        assert d.read_until("welcome")["name"] == "Dan"

        # Lobby chat
        a.send("chat", text="Hello lobby!")
        b.read_until("chat", lambda m: m.get("text") == "Hello lobby!")

        # Two concurrent rooms
        a.send("create_room", title="Base Table", target=2, deck="base", mode="classic")
        r1 = a.read_until("room")
        assert r1["deck"] == "base" and r1["host"]
        c.send("create_room", title="Second Table", target=2)
        r2 = c.read_until("room")
        assert r2["roomId"] != r1["roomId"]

        b.send("join_room", roomId=r1["roomId"])
        rb = b.read_until("room")
        assert rb["seat"] == 1 and not rb["host"]

        # Color selection conflict + valid switch
        b.send("set_color", color=0)
        assert b.read_until("error")["code"] == "color_taken"
        b.send("set_color", color=2)
        rb = b.read_until("room")
        assert rb["players"][1]["color"] == 2

        # Room chat (system join messages may precede it)
        b.send("chat", text="Ready!")
        a.read_until("chat", lambda m: not m.get("system") and m.get("text") == "Ready!")

        # Start Base 102 match
        a.send("start")
        sa = a.read_until("state")
        sb = b.read_until("state")
        assert sa["base"] is True and sa["phase"] == "setup"
        assert "firstPlayer" in sa and sa["firstPlayer"] in (0, 1)
        # Base 102 decks expose topKingdom but never cardId
        for slot in sa["market"]:
            if slot["source"].endswith("Deck"):
                assert "topKingdom" in slot and "cardId" not in slot
        # Strict privacy: hands & offered goals are disjoint
        assert set(sa["you"]["hand"]).isdisjoint(sb["you"]["hand"])
        assert set(sa["you"]["offeredGoals"]).isdisjoint(sb["you"]["offeredGoals"])

        # Setup both seats
        a.send("setup", revision=sa["revision"], side="back", goal=1)
        sa = a.read_until("state")
        sb = b.read_until("state")
        # Unauthorized off-turn check
        a.send("setup", revision=sa["revision"], side="back", goal=1)
        assert a.read_until("error")["code"] == "unauthorized"
        b.send("setup", revision=sb["revision"], side="front", goal=2)
        sa = a.read_until("state")
        sb = b.read_until("state")
        assert sa["phase"] == "place"
        assert len(sa["publicBoards"][0]) == 1 and len(sa["publicBoards"][1]) == 1

        # Play one turn and verify publicBoards sync to opponent
        actor = sa["actor"]
        active_peer, active_state = (a, sa) if actor == 0 else (b, sb)
        card = active_state["you"]["hand"][0]
        active_peer.send("legal", revision=active_state["revision"], cardId=card, side="back")
        legal = active_peer.read_until("legal")
        x, y = legal["positions"][0]
        active_peer.send("place", revision=active_state["revision"], cardId=card, side="back", x=x, y=y)
        sa = a.read_until("state")
        sb = b.read_until("state")
        assert len(sa["publicBoards"][actor]) == 2 and len(sb["publicBoards"][actor]) == 2
        active_peer.send("draw", revision=sa["revision"], source="FieldDeck")
        sa = a.read_until("state")
        sb = b.read_until("state")

        # Disconnect Bob, verify online=False, skip turn if Bob's, and reconnect with same nickname!
        b.close()
        sa = a.read_until("state", lambda m: m["players"][1]["online"] is False)
        if sa["actor"] == 1:
            a.send("skip_offline")
            sa = a.read_until("state", lambda m: m["actor"] == 0)

        b2 = Peer(port, stack)
        b2.send("hello", name="Bob")
        welcome = b2.read_until("welcome")
        room_entry = next(r for r in welcome["rooms"] if r["id"] == r1["roomId"])
        assert room_entry["canRejoin"] is True
        b2.send("rejoin_room", roomId=r1["roomId"])
        sb2 = b2.read_until("state", lambda m: m["players"][1]["online"] is True)
        sa = a.read_until("state", lambda m: m["players"][1]["online"] is True)
        assert sb2["seat"] == 1 and sb2["players"][1]["online"] is True
        assert len(sb2["publicBoards"][actor]) == 2
        assert len(sb2["you"]["hand"]) == 3

        # Ensure second room is completely independent
        d.send("join_room", roomId=r2["roomId"])
        d.read_until("room")
        c.send("start")
        sc = c.read_until("state")
        assert sc["base"] is True and sc["mode"] == "classic"

        print("lan_hub: all multi-room, Base 102, privacy, chat, skip-offline, and reconnect checks passed!")


if __name__ == "__main__":
    test_hub()
